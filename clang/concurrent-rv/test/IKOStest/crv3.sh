#!/bin/bash
# crv3.sh — 三模式（none/rv/ikos）crv-scan 跑批 + 计时，用于 IKOStest 下的项目。
#
# 与 ikos/test-for-TrustC/RealCode/run_all.sh 同一套办法与口径：
#   none  基线（不插桩）      crv-scan --no-instrument make
#   rv    全插桩              crv-scan --mop=... make
#   ikos  整程序 IKOS 剪桩    crv-scan --mop=... --ikos make（链接后的整程序分析）
#
# crv-scan 用透明 CC wrapper，不替换项目 CFLAGS；项目自己的 -O/-I/-D 原样保留。
#
# 计数口径 = 项目 .o/.a 里 __RVC_Array_array 的重定位数（只数越界检查本体，
# 不含 darray/newarray 等注册调用）。这里用**对象**而不是可执行文件计数，
# 以便同时覆盖"只产出库"的项目；crv-aspect/ 下的监控器对象不计。
#
# 用法:
#   ./crv3.sh <项目表> [项目名...]       JOBS=16 ./crv3.sh NewPro/crv_projects.txt
#   IKOS_CAP=420    单个项目 ikos 模式总上限（秒），超时记为 IKOS_TIMEOUT
#   ANALYZE_CAP=300 单个可执行文件的分析上限（秒，传给 crv-scan）
#
# 表格式（每行，`#` 开头为注释；字段用 **Tab** 分隔，别用 `|`——准备命令里
# 常有 `||`，用 `|` 会被拆错）:
#   目录 <TAB> 准备命令 <TAB> make目标 <TAB> EXTRA_CFLAGS <TAB> 备注
#   - 准备命令在每次构建前于项目目录内 eval（如 `./config.status` 补出 .deps/、
#     或 touch 掉会触发 autoreconf 的过期生成物）；空 = 不做
#   - make 目标为空 = 走默认目标；可含 make 变量赋值（如 `MALLOC=libc OPT=-O2`）
#   - EXTRA_CFLAGS 列已弃用：项目 flag 现在由 Makefile 自己提供；非空时只警告一次
set -u

TABLE="${1:?用法: crv3.sh <项目表> [项目名...]}"; shift
DIR="$(cd "$(dirname "$TABLE")" && pwd)"
MOP="${MOP:-$DIR/bound.mop}"
JOBS="${JOBS:-$(nproc)}"
IKOS_CAP="${IKOS_CAP:-420}"          # 单个项目 ikos 模式（两遍构建+分析）上限
ANALYZE_CAP="${ANALYZE_CAP:-300}"    # 单个可执行文件的 ikos 分析上限
OUT="${TSV_PATH:-$DIR/results_crv3.tsv}"
WANT=("$@")

now() { date +%s.%N; }
el()  { awk -v a="$1" -v b="$2" 'BEGIN{printf "%.2f", b-a}'; }

# 计数：$1=项目目录 → 输出 "<array> <total>"
count_sites() {
  local r a t
  r=$(find "$1" \( -name '*.o' -o -name '*.a' \) -not -path '*/crv-aspect/*' \
        -exec objdump -r {} + 2>/dev/null | grep -o '__RVC_Array_[a-z]*' || true)
  if [ -z "$r" ]; then echo "0 0"; return; fi
  a=$(grep -c '^__RVC_Array_array$' <<<"$r" || true)
  t=$(wc -l <<<"$r"); t=${t// /}
  echo "$a $t"
}

clean_dir() {  # $1=目录 $2=准备命令
  ( cd "$1" || exit 1
    [ -n "$2" ] && eval "$2" >/dev/null 2>&1 || true
    make clean >/dev/null 2>&1 || true
    rm -rf crv-aspect crv-ikos crv-print-* )
}

printf 'project\tt_none\tt_rv\tt_ikos\trv_over_none\tikos_over_none\tsites_rv\tsites_ikos\tsites_rv_total\tsites_ikos_total\tremoved\trate\tstatus\n' > "$OUT"

printf '%-26s %7s %7s %7s %9s %9s  %8s %8s %7s %8s\n' \
       "项目" "基线(s)" "插桩(s)" "剪桩(s)" "插桩/基线" "剪桩/基线" "全插桩" "剪后" "消除" "消除率"
printf '%.0s-' {1..104}; echo

while IFS=$'\t' read -r proj prep targets extra note; do
  proj=${proj%%#*}; proj=$(echo "$proj" | tr -d ' ')
  [ -z "$proj" ] && continue
  if [ ${#WANT[@]} -gt 0 ] && ! printf '%s\n' "${WANT[@]}" | grep -qx "$proj"; then continue; fi
  dir="$DIR/$proj"
  if [ ! -d "$dir" ]; then printf '%-26s %s\n' "$proj" "目录不存在"; continue; fi
  if [ ! -f "$dir/Makefile" ] && [ ! -f "$dir/makefile" ]; then
    printf '%-26s %s\n' "$proj" "未配置（缺 Makefile）——需先 configure"; continue
  fi

  read -r -a targs <<<"$targets"
  extra=$(echo "$extra" | sed 's/^ *//;s/ *$//')
  if [ -n "$extra" ]; then
    echo "crv3: note: $proj: EXTRA_CFLAGS column is ignored ('$extra'); project flags are preserved now" >&2
  fi
  logs=""; t_none=""; t_rv=""; t_ik=""; s_rv=""; s_ik=""; to_rv=""; to_ik=""

  # ① 基线
  clean_dir "$dir" "$prep"
  t0=$(now)
  if ( cd "$dir" && crv-scan --no-instrument make -j"$JOBS" ${targs[@]+"${targs[@]}"} </dev/null ) \
       >"$dir/crv3_none.log" 2>&1; then
    t_none=$(el "$t0" "$(now)")
  else
    printf '%-26s %s\n' "$proj" "基线构建失败（$proj/crv3_none.log）"; continue
  fi

  # ② 全插桩
  clean_dir "$dir" "$prep"
  t0=$(now)
  if ( cd "$dir" && crv-scan --mop="$MOP" make -j"$JOBS" ${targs[@]+"${targs[@]}"} </dev/null ) >"$dir/crv3_rv.log" 2>&1; then
    t_rv=$(el "$t0" "$(now)"); s_rv=$(count_sites "$dir" | cut -d' ' -f1)
    s_rv_t=$(count_sites "$dir" | cut -d' ' -f2)
  else
    printf '%-26s %s\n' "$proj" "全插桩构建失败（$proj/crv3_rv.log）"
    printf '%s\t%s\tRV_FAILED\n' "$proj" "$t_none" >> "$OUT"; continue
  fi

  # ③ 预分析 + 剪桩（整程序 IKOS；不输出可执行文件的项目会自动什么都没剪）
  clean_dir "$dir" "$prep"
  t0=$(now)
  if ( cd "$dir" && RV_IKOS_SCAN_TIMEOUT="$ANALYZE_CAP" \
       timeout "$IKOS_CAP" crv-scan --mop="$MOP" --ikos make -j"$JOBS" ${targs[@]+"${targs[@]}"} </dev/null ) \
       >"$dir/crv3_ikos.log" 2>&1; then
    t_ik=$(el "$t0" "$(now)"); s_ik=$(count_sites "$dir" | cut -d' ' -f1)
    s_ik_t=$(count_sites "$dir" | cut -d' ' -f2)
  else
    printf '%-26s %s\n' "$proj" "ikos 模式失败/超时>${IKOS_CAP}s（$proj/crv3_ikos.log）"
    printf '%s\t%s\t%s\t%s\t\t\t%s\t\t%s\t\t\t\tIKOS_FAILED\n' \
      "$proj" "$t_none" "$t_rv" "$(el "$t0" "$(now)")" "$s_rv" "$s_rv_t" >> "$OUT"; continue
  fi

  # 状态标注
  status=ok
  grep -q "no bitcode produced" "$dir/crv3_ikos.log" && status="无 exe，未分析"
  grep -q "ikos failed on" "$dir/crv3_ikos.log" && status="有分析超时/失败"

  removed="-"; rate="-"
  if [ "${s_rv:-0}" -gt 0 ]; then
    removed=$(( s_rv - s_ik ))
    rate=$(awk -v a="$s_rv" -v b="$s_ik" 'BEGIN{printf "%.1f%%", (a-b)*100/a}')
  fi
  ratio() { awk -v a="$1" -v b="$2" 'BEGIN{ if (a+0>0) printf "%.2fx", b/a; else printf "-" }'; }
  r_rv=$(ratio "$t_none" "$t_rv"); r_ik=$(ratio "$t_none" "$t_ik")

  printf '%-26s %7s %7s %7s %9s %9s  %8s %8s %7s %8s  %s\n' \
         "$proj" "$t_none" "$t_rv" "$t_ik" "$r_rv" "$r_ik" "$s_rv" "$s_ik" "$removed" "$rate" "$status"
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
         "$proj" "$t_none" "$t_rv" "$t_ik" "$r_rv" "$r_ik" \
         "$s_rv" "$s_ik" "$s_rv_t" "$s_ik_t" "$removed" "$rate" "$status" >> "$OUT"
done < "$TABLE"

echo
echo "（tsv: $OUT）"
