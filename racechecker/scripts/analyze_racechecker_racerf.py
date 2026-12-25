#!/usr/bin/env python3
"""Compare aligned RaceChecker and RacerF SV-COMP result CSV files."""

from __future__ import annotations

import argparse
import csv
from collections import Counter
from pathlib import Path
from typing import Dict, Iterable, List, Mapping


RACY = "RACY"
SAFE = "SAFE"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("racechecker_csv", type=Path)
    parser.add_argument("racerf_csv", type=Path)
    return parser.parse_args()


def read_csv(path: Path) -> List[Dict[str, str]]:
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def expected_class(verdict: str) -> str:
    return RACY if verdict.startswith("FALSE") else SAFE


def racechecker_result(row: Mapping[str, str]) -> str:
    if row["status"] in {"ERROR", "TIMEOUT"}:
        return row["status"]
    verdict = row["tool_verdict"]
    if verdict.startswith("FALSE"):
        return RACY
    if verdict.startswith("TRUE"):
        return SAFE
    return "UNKNOWN"


def racerf_result(row: Mapping[str, str]) -> str:
    return {
        "FALSE": RACY,
        "TRUE": SAFE,
        "UNKNOWN": "UNKNOWN",
        "ERROR": "ERROR",
        "TIMEOUT": "TIMEOUT",
    }[row["status"]]


def metrics(
    racechecker_rows: Iterable[Mapping[str, str]],
    racerf_by_id: Mapping[str, Mapping[str, str]],
    tool: str,
) -> Counter:
    result: Counter = Counter()
    for row in racechecker_rows:
        expected = expected_class(row["expected_verdict"])
        actual = (
            racechecker_result(row)
            if tool == "RaceChecker"
            else racerf_result(racerf_by_id[row["task_id"]])
        )
        result["total"] += 1
        result["expected_racy" if expected == RACY else "expected_safe"] += 1
        result[actual] += 1
        if expected == RACY and actual == RACY:
            result["TP"] += 1
        elif expected == SAFE and actual == SAFE:
            result["TN"] += 1
        elif expected == SAFE and actual == RACY:
            result["FP"] += 1
        elif expected == RACY and actual == SAFE:
            result["FN"] += 1
    return result


def percentage(numerator: int, denominator: int) -> str:
    if denominator == 0:
        return "—"
    return f"{100.0 * numerator / denominator:.2f}%"


def format_metric_tuple(value: Counter) -> str:
    return "/".join(
        str(value[key])
        for key in ("TP", "TN", "FP", "FN", "UNKNOWN", "ERROR", "TIMEOUT")
    )


def print_category_table(
    racechecker_rows: List[Mapping[str, str]],
    racerf_by_id: Mapping[str, Mapping[str, str]],
) -> None:
    categories = sorted({row["task_id"].split("/", 1)[0] for row in racechecker_rows})
    print(
        "| 类别 | N/竞态 | RC TP/TN/FP/FN/U/E/T | RC全量正确率 | "
        "RC竞争精确率 | RC竞态检出率 | RC安全误报率 | "
        "RF TP/TN/FP/FN/U/E/T | RF全量正确率 | RF竞争精确率 | "
        "RF竞态检出率 | RF安全误报率 |"
    )
    print("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for category in ["ALL", *categories]:
        rows = (
            racechecker_rows
            if category == "ALL"
            else [
                row
                for row in racechecker_rows
                if row["task_id"].split("/", 1)[0] == category
            ]
        )
        columns = []
        for tool in ("RaceChecker", "RacerF"):
            value = metrics(rows, racerf_by_id, tool)
            columns.extend(
                [
                    format_metric_tuple(value),
                    percentage(value["TP"] + value["TN"], value["total"]),
                    percentage(value["TP"], value["TP"] + value["FP"]),
                    percentage(value["TP"], value["expected_racy"]),
                    percentage(value["FP"], value["expected_safe"]),
                ]
            )
        racy = sum(
            expected_class(row["expected_verdict"]) == RACY for row in rows
        )
        print(
            f"| {category} | {len(rows)}/{racy} | "
            + " | ".join(columns)
            + " |"
        )


def print_racechecker_errors(
    racechecker_rows: List[Mapping[str, str]],
    racerf_by_id: Mapping[str, Mapping[str, str]],
) -> None:
    for kind, expected, actual in (("FP", SAFE, RACY), ("FN", RACY, SAFE)):
        rows = [
            row
            for row in racechecker_rows
            if expected_class(row["expected_verdict"]) == expected
            and racechecker_result(row) == actual
        ]
        print(f"\n## RaceChecker {kind} ({len(rows)})")
        for row in sorted(rows, key=lambda item: item["task_id"]):
            racerf = racerf_by_id[row["task_id"]]
            racerf_expected = (
                RACY if racerf["expected_status"] == "FALSE" else SAFE
            )
            racerf_actual = racerf_result(racerf)
            if racerf_actual == racerf_expected:
                comparison = "CORRECT"
            elif racerf_actual in {RACY, SAFE}:
                comparison = "WRONG"
            else:
                comparison = racerf_actual
            print(f"- `{row['task_id']}` — RacerF {comparison}")


def main() -> int:
    args = parse_args()
    racechecker_rows = read_csv(args.racechecker_csv)
    racerf_rows = read_csv(args.racerf_csv)
    racerf_by_id = {row["task_id"]: row for row in racerf_rows}
    racechecker_ids = {row["task_id"] for row in racechecker_rows}
    racerf_ids = set(racerf_by_id)
    if len(racechecker_ids) != len(racechecker_rows):
        raise SystemExit("RaceChecker CSV contains duplicate task_id values")
    if len(racerf_ids) != len(racerf_rows):
        raise SystemExit("RacerF CSV contains duplicate task_id values")
    if racechecker_ids != racerf_ids:
        only_rc = sorted(racechecker_ids - racerf_ids)
        only_rf = sorted(racerf_ids - racechecker_ids)
        raise SystemExit(
            f"task sets differ: RaceChecker-only={only_rc}, RacerF-only={only_rf}"
        )

    print(f"Aligned tasks: {len(racechecker_ids)}")
    print_category_table(racechecker_rows, racerf_by_id)
    print_racechecker_errors(racechecker_rows, racerf_by_id)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
