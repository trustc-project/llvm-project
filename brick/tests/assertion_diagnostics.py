#!/usr/bin/env python3
"""Check native BRICK assertion locations and unchanged verification outcomes."""

import argparse
from pathlib import Path
import re
import subprocess
import tempfile


DECLARATIONS = "extern void __ikos_assert(int);\nextern int __ikos_nondet_int(void);\n"
MULTIPLE = """int main(void) {
    __ikos_assert(1);
    int value = 2;
    __ikos_assert(value == 2);
    __ikos_assert(value == 3);
    return 0;
}
"""
GUARDED = """int main(void) {
    int value = __ikos_nondet_int();
    if (value >= 0 && value <= 10) {
        __ikos_assert(value < 10);
    }
    return 0;
}
"""


def run_case(args, work, name, body, expected, *, line=None, entry="main",
             debug=True, logical_file=None, values=False):
    source = work / (name + ".c")
    llvm_ir = source.with_suffix(".ll")
    source.write_text(DECLARATIONS + body, encoding="utf-8")
    compiled = subprocess.run(
        [args.clang, "-g" if debug else "-g0", "-O0", "-S", "-emit-llvm",
         "-Xclang", "-disable-O0-optnone", "-Xclang", "-no-opaque-pointers",
         str(source), "-o", str(llvm_ir)],
        cwd=work, capture_output=True, text=True, timeout=30,
    )
    if compiled.returncode:
        raise AssertionError(name + ": compilation failed\n" + compiled.stderr)
    result = subprocess.run(
        [args.brick, "-l", "llvm", "-f", str(llvm_ir), "-a", "reach",
         "--opts", "entry:" + entry],
        cwd=work, capture_output=True, text=True, timeout=30,
    )
    output = result.stdout
    reports = {
        "unsafe": "The program was UNSAFE.",
        "safe": "The program was deemed SAFE by the embedding bounded model checker.",
        "unknown": "The bounded model checker couldn't determine the safety",
    }
    if result.returncode or reports[expected] not in output:
        raise AssertionError(name + ": unexpected verdict\n" + output + result.stderr)
    locations = re.findall(r"^Assertion violated at (.*):(\d+)\.$", output, re.MULTILINE)
    if line is None:
        if locations:
            raise AssertionError(name + ": unexpected source location\n" + output)
    else:
        expected_file = work / logical_file if logical_file else source
        if (len(locations) != 1 or Path(locations[0][0]) != expected_file
                or int(locations[0][1]) != line):
            raise AssertionError(name + ": incorrect source location\n" + output)
    if values and not re.search(r"'__ikos_nondet_int' at line 4 returns: 0xA\b", output):
        raise AssertionError(name + ": counterexample input was lost\n" + output)
    if "compiled with '-g'" in output:
        raise AssertionError(name + ": misleading debug-info hint\n" + output)
    print("PASS " + name)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clang", required=True, help="LLVM 15 compatible C compiler")
    parser.add_argument("--brick", required=True, help="BRICK executable to test")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="brick-diagnostics-") as directory:
        work = Path(directory).resolve()
        run_case(args, work, "constant-failure",
                 "int main(void) {\n    __ikos_assert(0);\n    return 0;\n}\n",
                 "unsafe", line=4)
        run_case(args, work, "later-assertion", MULTIPLE, "unsafe", line=7)
        run_case(args, work, "selected-entry",
                 "int checked(void) {\n    __ikos_assert(0);\n    return 0;\n}\n"
                 "int main(void) { return 0; }\n",
                 "unsafe", line=4, entry="checked")
        run_case(args, work, "logical-source",
                 '#line 200 "original.tc"\nint main(void) {\n'
                 '    __ikos_assert(0);\n    return 0;\n}\n',
                 "unsafe", line=201, logical_file="original.tc")
        run_case(args, work, "counterexample-input", GUARDED, "unsafe", line=6, values=True)
        run_case(args, work, "safe", GUARDED.replace("value < 10", "value <= 10"), "safe")
        run_case(args, work, "missing-entry", MULTIPLE, "unknown", entry="missing")
        run_case(args, work, "no-debug-info", MULTIPLE, "unsafe", debug=False)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
