#!/usr/bin/env bash

set -u

CLANG="${CLANG:-clang}"

if ! command -v jq >/dev/null 2>&1; then
  echo "verify_all.sh: 'jq' is required to parse cstarc output but was not found." >&2
  exit 1
fi

# Project root = directory of this script.
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Collect the list of TC files to verify.
files=()
if [ "$#" -eq 0 ]; then
  while IFS= read -r f; do
    files+=("$f")
  done < <(find "$ROOT" -name '*.tc' -not -path '*/_verif/*' -not -path '*/.git/*' | sort)
else
  for arg in "$@"; do
    if [ -d "$arg" ]; then
      while IFS= read -r f; do
        files+=("$f")
      done < <(find "$arg" -name '*.tc' -not -path '*/_verif/*' -not -path '*/.git/*' | sort)
    else
      files+=("$arg")
    fi
  done
fi

if [ "${#files[@]}" -eq 0 ]; then
  echo "No TC files found to verify." >&2
  exit 1
fi

pass=0
fail=0
failed_files=()

for f in "${files[@]}"; do
  rel="${f#"$ROOT"/}"
  printf '=== %s ===\n' "$rel"

  expect_error_pat="$(sed -n 's/.*verify_all: expect-error=\(.*\)$/\1/p' "$f" | head -n 1)"
  if ! out="$("$CLANG" -Wno-invalid-pp-token -cstar-verify "$f" 2>&1)"; then
    if [ -n "$expect_error_pat" ]; then
      if printf '%s' "$out" | grep -qF -- "$expect_error_pat"; then
        printf 'PASS  %s (rejected by cstarc, as expected)\n' "$rel"
        pass=$((pass + 1))
      else
        printf '%s\n' "$out"
        printf 'FAIL  %s (rejected, but without the expected message)\n' "$rel"
        fail=$((fail + 1))
        failed_files+=("$rel")
      fi
      continue
    fi
    # Non-zero exit: read/parse error, missing file, etc.
    printf '%s\n' "$out"
    printf 'FAIL  %s (cstarc exited non-zero)\n' "$rel"
    fail=$((fail + 1))
    failed_files+=("$rel")
    continue
  fi

  # Some examples print proof results before cstarc's final report. Keep the
  # last top-level JSON object instead of requiring stdout to contain only JSON.
  report="$(printf '%s\n' "$out" | awk '
    /^\{$/ { collecting = 1; report = "" }
    collecting { report = report $0 ORS }
    END { printf "%s", report }
  ')"
  if ! vc_count="$(printf '%s' "$report" | jq '.verification_conditions | length' 2>/dev/null)"; then
    printf '%s\n' "$out"
    printf 'FAIL  %s (no valid JSON report)\n' "$rel"
    fail=$((fail + 1))
    failed_files+=("$rel")
    continue
  fi

  if [ -n "$expect_error_pat" ]; then
    printf 'FAIL  %s (expected cstarc rejection, but it produced a report)\n' "$rel"
    fail=$((fail + 1))
    failed_files+=("$rel")
    continue
  fi

  axiom_count="$(printf '%s' "$report" | jq '.axioms | length' 2>/dev/null || echo 0)"
  expected_vcs="$(sed -n 's/.*verify_all: expect-vcs=\([0-9][0-9]*\).*/\1/p' "$f" | head -n 1)"
  expected_vcs="${expected_vcs:-0}"

  if [ "$vc_count" -eq "$expected_vcs" ]; then
    if [ "$expected_vcs" -gt 0 ]; then
      printf 'PASS  %s (%d expected undischarged VC(s))\n' "$rel" "$vc_count"
    elif [ "${axiom_count:-0}" -gt 0 ]; then
      printf 'PASS  %s (all VCs discharged; %d axiom(s) assumed)\n' "$rel" "$axiom_count"
    else
      printf 'PASS  %s (all VCs discharged)\n' "$rel"
    fi
    pass=$((pass + 1))
  else
    # Outstanding VCs remain — show a one-line summary of each.
    printf '%s' "$report" | jq -r \
      '.verification_conditions[] | "  VC #\(.index) at line \(.line)"'
    printf 'FAIL  %s (%d VC(s), expected %d)\n' "$rel" "$vc_count" "$expected_vcs"
    fail=$((fail + 1))
    failed_files+=("$rel")
  fi
done

echo
echo "========================================"
printf 'Verified %d file(s): %d passed, %d failed.\n' "$((pass + fail))" "$pass" "$fail"
if [ "$fail" -gt 0 ]; then
  echo "Failed:"
  for f in "${failed_files[@]}"; do
    printf '  - %s\n' "$f"
  done
  exit 1
fi
