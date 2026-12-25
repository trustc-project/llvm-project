#!/usr/bin/env python3
"""Run the TrustC/IKOS regression suites.

Every ``.tc`` file in ``regression/<suite>/`` is compiled and verified with::

    clang -fverify=interval <file> -o /dev/null

The IKOS report is written to stdout, clang's own diagnostics to stderr.  The
runner compares the output against the literal lines declared in the leading
comment block of the test file::

    /*
     * Run:    clang -fverify=interval foo.tc -o /dev/null
     * Expect:
     *   foo.tc:12:10: error: buffer overflow, accessing index 10 ...
     *   foo.tc:15: safe: assertion holds
     * Reject:
     *   foo.tc:7:14: error: an ACSL annotation must not have side effects
     */

Each ``Expect:`` line must occur exactly once in the IKOS report (stdout).
Each ``Reject:`` line must occur exactly once in clang's diagnostics (stderr),
and the compilation must fail.  Diagnostics that are not listed are ignored.

The test invokes clang from the test source directory with the bare file name,
so the file prefix in the declared lines is simply ``<file>.tc``.

``safe`` results are hidden by the IKOS text report by default.  The test
``ikos`` wrapper (see ``ikos-wrapper.py.in``) forwards
``TRUSTC_IKOS_STATUS_FILTER=*``, so safe lines can be declared here.  A normal
``-fverify`` run is unaffected.

The clang driver looks for the ``ikos`` tool next to the compiler first, so the
build tree works without an install: the build system configures the ``ikos``
wrapper next to ``clang`` and copies ``intrinsic.h`` into the matching include
directory.  The ``IKOS_PP``/``IKOS_ANALYZER`` environment variables (set by
CTest) point the wrapper at the build-tree binaries.
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

HERE = Path(__file__).resolve().parent
SUITES = ("smoke", "acsl")

# IKOS report line:
#   file.tc:12: error: assertion never holds
#   file.tc:9:13: warning: divisor might be zero (d2 >= 0)
# clang compile error line:
#   file.tc:8:14: error: an ACSL annotation must not have side effects
DIAGNOSTIC = re.compile(
    r"^.+?:\d+(?::\d+)?: "
    r"(?:safe|warning|error|unreachable|fatal error): ")


class CaseError(Exception):
    """An invalid test file (bad header, missing tool, ...)."""


def read_header(source):
    """Return the lines of the first C comment block, without markers."""
    lines = source.read_text(encoding="utf-8", errors="replace").splitlines()
    header = []
    inside = False

    for raw in lines:
        text = raw.strip()

        if not inside:
            if not text.startswith("/*"):
                # The declarations must be in the leading comment block.
                break
            inside = True
            text = text[2:].strip()

        if text.endswith("*/"):
            text = text[:-2].strip()
            if text:
                header.append(text)
            break

        if text.startswith("*"):
            text = text[1:].strip()

        header.append(text)

    return header


def parse_declarations(source):
    """Return the literal Expect: and Reject: lines of a test file."""
    expected = []
    rejected = []
    mode = None

    for raw in read_header(source):
        text = raw.strip()

        if not text:
            continue

        lowered = text.lower()
        if lowered.startswith("run:"):
            mode = None
            continue

        if lowered.startswith("expect:"):
            mode = "expect"
            text = text[len("expect:"):].strip()
            if not text:
                continue
        elif lowered.startswith("reject:"):
            mode = "reject"
            text = text[len("reject:"):].strip()
            if not text:
                continue
        elif mode is None:
            continue

        if mode == "expect":
            expected.append(text)
        else:
            rejected.append(text)

    return expected, rejected


def find_ikos(clang):
    """The clang driver prefers the ikos tool next to itself."""
    candidate = Path(clang).resolve().parent / "ikos"
    if os.access(candidate, os.X_OK):
        return candidate
    found = shutil.which("ikos")
    return Path(found) if found else None


def diagnostic_lines(output):
    """Return the diagnostic lines of an IKOS report or clang output."""
    return [line for line in output.splitlines() if DIAGNOSTIC.match(line)]


def check_exactly_once(expected, actual, stream):
    """Each expected line must appear exactly once in actual."""
    counts = Counter(actual)
    failures = []

    for line in expected:
        count = counts.get(line, 0)
        if count == 0:
            failures.append("missing from %s: %s" % (stream, line))
        elif count != 1:
            failures.append("expected once but found %d times in %s: %s" %
                            (count, stream, line))

    if failures:
        failures.append("actual %s lines:" % stream)
        failures.extend("  %s" % line for line in actual)

    return failures


def run_case(source, clang, timeout):
    expected, rejected = parse_declarations(source)

    if not expected and not rejected:
        raise CaseError(
            "no Expect:/Reject: line in the leading comment block")

    # The test-only ikos wrapper forwards this to --status-filter, so safe
    # checks are part of the report.  See ikos-wrapper.py.in.
    env = os.environ.copy()
    env.setdefault("TRUSTC_IKOS_STATUS_FILTER", "*")

    with tempfile.TemporaryDirectory(prefix="trustc-%s-" % source.stem) as work:
        try:
            completed = subprocess.run(
                [clang, "-fverify=interval", source.name, "-o", "/dev/null"],
                cwd=str(source.parent),
                env=env,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                encoding="utf-8",
                errors="replace",
                timeout=timeout,
            )
        except subprocess.TimeoutExpired:
            return ["timed out after %d seconds" % timeout]

    if rejected:
        if completed.returncode == 0:
            return ["expected a compile error, but compilation succeeded"]
        return check_exactly_once(rejected,
                                  diagnostic_lines(completed.stderr),
                                  "stderr")

    if completed.returncode != 0:
        return ["compilation failed with exit code %d:\n%s" %
                (completed.returncode, completed.stderr.strip())]

    return check_exactly_once(expected,
                              diagnostic_lines(completed.stdout),
                              "stdout")


def run_suite(suite, clang, timeout):
    directory = HERE / "regression" / suite
    sources = sorted(directory.glob("*.tc"))

    if not sources:
        print("error: no .tc files in %s" % directory, file=sys.stderr)
        return 1

    failed = 0

    for source in sources:
        try:
            failures = run_case(source, clang, timeout)
        except CaseError as error:
            failures = [str(error)]

        if failures:
            failed += 1
            print("FAIL %s" % source.relative_to(HERE))
            for failure in failures:
                print("  %s" % failure.replace("\n", "\n  "))
        else:
            print("PASS %s" % source.relative_to(HERE))

    total = len(sources)
    print("%s: %d/%d passed" % (suite, total - failed, total))
    return 1 if failed else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clang", default="clang",
                        help="path to the TrustC clang driver")
    parser.add_argument("--suite", required=True, choices=SUITES)
    parser.add_argument("--timeout", type=int, default=300,
                        help="per-case timeout in seconds")
    args = parser.parse_args()

    clang = shutil.which(args.clang) or args.clang
    if not os.path.isfile(clang) or not os.access(clang, os.X_OK):
        print("error: cannot execute clang: %s" % args.clang, file=sys.stderr)
        return 1

    if find_ikos(clang) is None:
        print("error: cannot locate the ikos driver next to %s or in PATH"
              % clang, file=sys.stderr)
        return 1

    return run_suite(args.suite, clang, args.timeout)


if __name__ == "__main__":
    sys.exit(main())
