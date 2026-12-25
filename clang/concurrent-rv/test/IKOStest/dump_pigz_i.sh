#!/bin/bash
# 对 pigz 全部源文件生成两种插桩 .i dump 供对比：
#   no_ikos  = clang -frv=bound.mop -frv-aspect-dir=crv-aspect -frv-print
#   with_ikos= 同上 + -frv-ikos（逐 TU 分析剪桩）
# 工具一律走 PATH（clang/java），脚本只锚定自身所在目录，可在任何机器跑。
set -u
HERE="$(cd "$(dirname "$0")" && pwd)"            # = test/IKOStest
PIGZ="$HERE/pigz"
MOP="$HERE/bound.mop"
OUT="$HERE/pigz_i_compare"
command -v clang >/dev/null || { echo "clang 不在 PATH"; exit 1; }
cd "$PIGZ" || exit 1
mkdir -p "$OUT/no_ikos" "$OUT/with_ikos"

FILES="pigz.c yarn.c try.c \
  zopfli/src/zopfli/blocksplitter.c zopfli/src/zopfli/cache.c \
  zopfli/src/zopfli/deflate.c zopfli/src/zopfli/hash.c \
  zopfli/src/zopfli/katajainen.c zopfli/src/zopfli/lz77.c \
  zopfli/src/zopfli/squeeze.c zopfli/src/zopfli/symbols.c \
  zopfli/src/zopfli/tree.c zopfli/src/zopfli/util.c"

for F in $FILES; do
  B=$(basename "$F" .c)
  DUMP="$(dirname "$F")/${B}_instrumentation.i"
  for V in no_ikos with_ikos; do
    IKOS=""; [ "$V" = with_ikos ] && IKOS="-frv-ikos"
    rm -f "$DUMP"
    if clang -frv="$MOP" -frv-aspect-dir=crv-aspect $IKOS -frv-print \
         -c "$F" -o "/tmp/cmp_${B}_${V}.o" >/tmp/cmp_${B}_${V}.log 2>&1 \
       && [ -f "$DUMP" ]; then
      cp "$DUMP" "$OUT/$V/"
      rm -f "$DUMP"
    else
      echo "FAIL $V $F  (log: /tmp/cmp_${B}_${V}.log)"
    fi
  done
  echo "done $F"
done

echo; printf '%-16s %10s %10s\n' file array_noikos array_ikos
for F in $FILES; do
  B=$(basename "$F" .c)
  c() { grep '__RVC_Array_'"$1"'(' "$OUT/$2/$B"_instrumentation.i 2>/dev/null | grep -cv '^\s*void __RVC' ; }
  printf '%-16s %10s %10s\n' "$B" "$(c array no_ikos)" "$(c array with_ikos)"
done
