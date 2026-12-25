#!/usr/bin/env bash
# TrustC memsafe 测试运行器：用 `clang -fmemsafe` 编译并运行每个用例，
# 按所在目录的期望结果判定 PASS/FAIL。
#
# 期望：
#   oob uaf double_free invalid_free null_deref uninit_ptr leak  -> 应被检出 ([memsafe])
#   safe                                                        -> 不应检出（无误报）
#   known_gaps                                                  -> 已知不检出（盲区）
#
# 用法： ./run_tests.sh [clang路径]
set -u
TESTD="$(cd "$(dirname "$0")" && pwd)"
CLANG="${1:-${CLANG:-/home/yjq/LLVM/TrustC/llvm-project/build/bin/clang}}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

[ -x "$CLANG" ] || { echo "clang 不可执行: $CLANG"; exit 2; }

# 目录 => 期望：detected / clean
declare -A EXPECT=(
  [oob]=detected [uaf]=detected [double_free]=detected [invalid_free]=detected
  [null_deref]=detected [uninit_ptr]=detected [leak]=detected
  [memcpy]=detected [memfn]=detected [str]=detected
  [safe]=clean [known_gaps]=clean
)

pass=0; fail=0; gaps=0
printf "%-34s %-10s %-22s %s\n" "CASE" "EXPECT" "GOT" "DETAIL"
printf "%-34s %-10s %-22s %s\n" "----" "------" "----" "------"

# 源码树根（libtc 所在处），.tc 用例需引入 trustc_safety.th 并链接其实现
TREE="$(cd "$TESTD/../../.." && pwd)"
TC_DIR="$TREE/libtc/src/trustc_safety"

run_one() {
  local c="$1" expect="$2"
  local rel="${c#$TESTD/}"
  local bin="$WORK/$(echo "$rel" | tr '/.' '__').exe"
  # .tc 用例：附加 trustc_safety 头文件搜索路径，并把实现一起编译进来
  local extra=()
  case "$c" in
    *.tc) extra=(-I "$TC_DIR" "$TC_DIR/trustc_safety.tc") ;;
  esac
  local comp; comp=$("$CLANG" -fmemsafe "${extra[@]}" "$c" -o "$bin" 2>&1)
  if [ ! -x "$bin" ]; then
    printf "%-34s %-10s %-22s %s\n" "$rel" "$expect" "COMPILE-FAIL" "$(echo "$comp" | grep -m1 error)"
    fail=$((fail+1)); return
  fi
  local out; out=$(MSAFE_NO_ABORT=1 timeout 10 "$bin" 2>&1)
  local ms; ms=$(echo "$out" | grep -o '\[memsafe\] [a-z-]*' | head -1)
  local got; [ -n "$ms" ] && got="detected" || got="clean"

  if [ "$got" = "$expect" ]; then
    printf "%-34s %-10s %-22s %s\n" "$rel" "$expect" "PASS($got)" "${ms:-}"
    if [ "$expect" = "clean" ] && [ "$(dirname "$rel")" = "known_gaps" ]; then
      gaps=$((gaps+1))   # 已知盲区被确认
    else
      pass=$((pass+1))
    fi
  else
    printf "%-34s %-10s %-22s %s\n" "$rel" "$expect" "FAIL($got)" "${ms:-<no violation>}"
    fail=$((fail+1))
  fi
}

# 按目录稳定顺序遍历
for dir in oob uaf double_free invalid_free null_deref uninit_ptr leak memcpy memfn str safe known_gaps; do
  [ -d "$TESTD/$dir" ] || continue
  while IFS= read -r c; do run_one "$c" "${EXPECT[$dir]}"; done < <(find "$TESTD/$dir" \( -name '*.c' -o -name '*.tc' \) | sort)
done

echo
echo "=========================================="
echo " 通过(符合期望): $pass    失败: $fail    已确认盲区: $gaps"
echo "=========================================="
[ "$fail" -eq 0 ]
