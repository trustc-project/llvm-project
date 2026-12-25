#!/usr/bin/env python3
"""Merge per-executable IKOS JSON reports into one project-level report.

crv-scan --ikos runs `ikos -a=boa --format=json` once per executable
(over the linked whole-program bitcode produced by ikos-scan). Each run emits the
standard ikos JSON schema: a `files` table (id -> path), a `statements` table
(id -> file_id, line) and a `reports` table (kind, status, statement_id).

The ConcurrentRV plugin only needs the provably-safe buffer-overflow facts: it
builds a set of (device, inode, line) from reports whose kind is
BUFFER_OVERFLOW_GETS (21) or BUFFER_OVERFLOW (22) and status is ok (0). This
script keeps exactly those, collapses duplicates that show up in several
executables, and re-emits the *same* schema (with renumbered ids) so the plugin
loader needs no change. Dropping the rest also keeps the file small, which
matters because every translation unit parses it during instrumentation.
"""
import argparse
import json
import os
import sys

# ikos check kinds counting as "provably safe array/buffer access" (see
# analyzer/python/ikos/report.py CheckKind and the plugin's loadIkosResult()).
SAFE_KINDS = (21, 22)  # BUFFER_OVERFLOW_GETS, BUFFER_OVERFLOW
OK_STATUS = 0          # CheckStatus.value_ok


def load_safe_lines(path):
    """Return the set of (absolute source path, line) proven safe in one report."""
    with open(path) as f:
        doc = json.load(f)
    if not isinstance(doc, dict):
        raise ValueError("not a JSON object")

    files = {}
    for entry in doc.get("files") or []:
        if isinstance(entry, dict) and "id" in entry and "path" in entry:
            files[entry["id"]] = entry["path"]

    statements = {}
    for entry in doc.get("statements") or []:
        if isinstance(entry, dict) and "id" in entry:
            statements[entry["id"]] = entry

    safe = set()
    for report in doc.get("reports") or []:
        if not isinstance(report, dict):
            continue
        if report.get("kind") not in SAFE_KINDS:
            continue
        if report.get("status") != OK_STATUS:
            continue
        statement = statements.get(report.get("statement_id"))
        if statement is None:
            continue
        src_path = files.get(statement.get("file_id"))
        line = statement.get("line")
        if src_path is None or line is None:
            continue
        # Normalize so the same physical file coming from different executables
        # (or different spellings) collapses to one entry. The plugin resolves
        # its own UniqueID from the path, so any spelling that points at the
        # same file works; absolute is the safest.
        safe.add((os.path.abspath(src_path), int(line)))
    return safe


def write_report(safe, output_path):
    """Emit the minimal ikos-schema report the plugin consumes."""
    files, statements, reports = [], [], []
    file_ids = {}
    for src_path, line in sorted(safe):
        file_id = file_ids.get(src_path)
        if file_id is None:
            file_id = len(file_ids) + 1
            file_ids[src_path] = file_id
            files.append({"id": file_id, "path": src_path})
        statement_id = len(statements) + 1
        statements.append({"id": statement_id, "file_id": file_id, "line": line})
        reports.append({"kind": 22, "status": OK_STATUS,
                        "statement_id": statement_id})

    with open(output_path, "w") as f:
        json.dump({
            "files": files,
            "functions": [],
            "statements": statements,
            "operands": [],
            "call_contexts": [],
            "memory_locations": [],
            "reports": reports,
        }, f)


def main(argv):
    parser = argparse.ArgumentParser(
        description="Merge per-executable ikos JSON reports into one "
                    "project-level safe-line report")
    parser.add_argument("reports", nargs="+", metavar="report.json",
                        help="ikos JSON reports to merge")
    parser.add_argument("-o", "--output", required=True,
                        help="output JSON report")
    opt = parser.parse_args(argv)

    safe = set()
    accepted = 0
    for path in opt.reports:
        if not os.path.exists(path):
            print("crv-ikos-merge: missing %s, skipped" % path, file=sys.stderr)
            continue
        try:
            safe |= load_safe_lines(path)
        except (OSError, ValueError) as err:
            # A malformed/truncated report just contributes no facts — the
            # affected lines keep their instrumentation (sound, less pruning).
            print("crv-ikos-merge: skipping %s (%s)" % (path, err),
                  file=sys.stderr)
            continue
        accepted += 1

    write_report(safe, opt.output)
    print("crv-ikos-merge: %d provably-safe line(s) from %d report(s) -> %s"
          % (len(safe), accepted, opt.output), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
