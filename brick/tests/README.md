# BRICK diagnostic regression checks

Run against a built BRICK executable and an LLVM 15 compatible compiler:

```sh
python3 brick/tests/assertion_diagnostics.py \
  --clang /path/to/clang-15 --brick /path/to/build/bin/brick
```

The checks compile temporary LLVM IR and verify actual BRICK output: the failing
assertion among several assertions, a selected entry function, `#line` source
mapping, retained counterexample inputs, SAFE/UNSAFE outcomes, UNKNOWN for a
missing entry function, and absence
of a fabricated source location when debug information is unavailable. Internal
`__ikos_*` calls here exercise BRICK directly; they are not user-facing ACSL examples.
