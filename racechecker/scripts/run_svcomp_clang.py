#!/usr/bin/env python3
"""Run TrustC Clang/RaceChecker on SV-COMP no-data-race tasks."""

from __future__ import annotations

import argparse
import csv
import datetime as dt
import fnmatch
import hashlib
import json
import os
import random
import re
import shlex
import shutil
import signal
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable, Sequence

try:
    import yaml
except ImportError:
    yaml = None


PROPERTY_NAME = "no-data-race.prp"
RACE_COUNT_RE = re.compile(r"^Potential Race Count:\s*(\d+)\s*$", re.MULTILINE)
DYNAMIC_ACCESS_SUMMARY_RE = re.compile(
    r"^DYNAMIC_ACCESS_SUMMARY\s+"
    r"total=(\d+)\s+complete=(\d+)\s+exact=(\d+)\s+"
    r"symbolic=(\d+)\s+incomplete=(\d+)\s+path_guarded=(\d+)\s+"
    r"root_rebound=(\d+)\s+"
    r"affects_race_detection=0\s*$",
    re.MULTILINE,
)
CSV_FIELDS = [
    "task_id",
    "yaml_file",
    "input_files",
    "staged_input_files",
    "data_model",
    "expected_verdict",
    "tool_verdict",
    "status",
    "race_count",
    "race_count_lines",
    "dynamic_access_total",
    "dynamic_access_complete",
    "dynamic_access_exact",
    "dynamic_access_symbolic",
    "dynamic_access_incomplete",
    "dynamic_access_path_guarded",
    "dynamic_access_root_rebound",
    "dynamic_access_summary_lines",
    "exit_code",
    "timed_out",
    "wall_time_seconds",
    "output_dir",
    "log_file",
    "command",
]


@dataclass(frozen=True)
class Task:
    task_id: str
    yaml_file: Path
    input_files: tuple[Path, ...]
    data_model: str
    expected_verdict: bool


def utc_now() -> str:
    return dt.datetime.now(dt.timezone.utc).isoformat(timespec="milliseconds")


def load_yaml(path: Path) -> dict[str, Any]:
    if yaml is None:
        raise RuntimeError(
            "PyYAML is required to read SV-COMP task files "
            "(install the Python package 'PyYAML')."
        )
    with path.open("r", encoding="utf-8") as stream:
        document = yaml.safe_load(stream)
    if not isinstance(document, dict):
        raise ValueError(f"{path}: YAML root must be a mapping")
    return document


def discover_yaml_files(target: Path) -> tuple[list[Path], Path]:
    target = target.resolve()
    if not target.exists():
        raise FileNotFoundError(f"task target does not exist: {target}")
    if target.is_dir():
        paths = set(target.rglob("*.yml")) | set(target.rglob("*.yaml"))
        return sorted(paths), target
    if target.suffix in {".yml", ".yaml"}:
        return [target], target.parent
    if target.suffix != ".set":
        raise ValueError("task target must be a YAML file, .set file, or directory")

    paths: set[Path] = set()
    for raw_line in target.read_text(encoding="utf-8").splitlines():
        pattern = raw_line.split("#", 1)[0].strip()
        if pattern:
            paths.update(path.resolve() for path in target.parent.glob(pattern))
    return sorted(path for path in paths if path.is_file()), target.parent


def yaml_relative_name(path: Path, benchmark_root: Path) -> str:
    try:
        return path.resolve().relative_to(benchmark_root.resolve()).as_posix()
    except ValueError:
        return path.name


def parse_task(path: Path, benchmark_root: Path) -> Task | None:
    document = load_yaml(path)
    race_properties = [
        prop
        for prop in document.get("properties", [])
        if isinstance(prop, dict)
        and Path(str(prop.get("property_file", ""))).name == PROPERTY_NAME
    ]
    if not race_properties:
        return None
    if len(race_properties) != 1:
        raise ValueError(f"{path}: expected one {PROPERTY_NAME} property")

    expected = race_properties[0].get("expected_verdict")
    if not isinstance(expected, bool):
        raise ValueError(f"{path}: expected_verdict must be true or false")

    raw_inputs = document.get("input_files")
    if isinstance(raw_inputs, str):
        input_names = [raw_inputs]
    elif isinstance(raw_inputs, list) and all(isinstance(item, str) for item in raw_inputs):
        input_names = raw_inputs
    else:
        raise ValueError(f"{path}: input_files must be a string or list of strings")
    if not input_names:
        raise ValueError(f"{path}: input_files is empty")

    input_files = tuple((path.parent / name).resolve() for name in input_names)
    missing = [str(item) for item in input_files if not item.is_file()]
    if missing:
        raise FileNotFoundError(f"{path}: missing input file(s): {', '.join(missing)}")

    options = document.get("options", {})
    if not isinstance(options, dict):
        raise ValueError(f"{path}: options must be a mapping")
    if options.get("language", "C") != "C":
        raise ValueError(f"{path}: only C tasks are supported")
    data_model = options.get("data_model")
    if data_model not in {"ILP32", "LP64"}:
        raise ValueError(f"{path}: unsupported data model {data_model!r}")

    relative = yaml_relative_name(path, benchmark_root)
    return Task(
        task_id=relative.rsplit(".", 1)[0],
        yaml_file=path.resolve(),
        input_files=input_files,
        data_model=data_model,
        expected_verdict=expected,
    )


def safe_task_directory(task: Task) -> Path:
    parts = []
    for part in Path(task.task_id).parts:
        cleaned = re.sub(r"[^A-Za-z0-9._-]+", "_", part).strip("._")
        parts.append(cleaned or "task")
    digest = hashlib.sha256(str(task.yaml_file).encode("utf-8")).hexdigest()[:10]
    return Path(*parts[:-1], f"{parts[-1]}-{digest}")


def clang_data_model_argument(data_model: str) -> str:
    return {"ILP32": "-m32", "LP64": "-m64"}[data_model]


def stage_inputs(task: Task, task_dir: Path) -> tuple[Path, ...]:
    """Give preprocessed .i inputs a .c name so RewriteTC retains the source."""
    staged_dir = task_dir / "staged-inputs"
    staged: list[Path] = []
    for index, source in enumerate(task.input_files):
        if source.suffix.lower() == ".c":
            staged.append(source)
            continue
        staged_dir.mkdir(parents=True, exist_ok=True)
        destination = staged_dir / f"{index:02d}-{source.stem}.c"
        shutil.copyfile(source, destination)
        staged.append(destination.resolve())
    return tuple(staged)


def make_command(
    clang: Path,
    task: Task,
    input_files: Sequence[Path],
    extra_args: Sequence[str],
) -> list[str]:
    return [
        str(clang),
        "-x",
        "tc",
        "-fverify=datarace",
        "-fsyntax-only",
        clang_data_model_argument(task.data_model),
        "-pthread",
        *extra_args,
        *(str(path) for path in input_files),
    ]


def classify(log_text: str, exit_code: int | None, timed_out: bool) -> dict[str, Any]:
    if timed_out:
        return {
            "tool_verdict": "UNKNOWN",
            "classification_status": "TIMEOUT",
            "race_count": None,
            "race_count_lines": 0,
        }
    if exit_code != 0:
        return {
            "tool_verdict": "ERROR",
            "classification_status": "ERROR",
            "race_count": None,
            "race_count_lines": 0,
        }

    matches = RACE_COUNT_RE.findall(log_text)
    if not matches:
        return {
            "tool_verdict": "UNKNOWN",
            "classification_status": "UNKNOWN",
            "race_count": None,
            "race_count_lines": 0,
        }
    race_count = sum(int(match) for match in matches)
    return {
        "tool_verdict": "FALSE(data-race)" if race_count else "TRUE(data-race)",
        "classification_status": "RESULT",
        "race_count": race_count,
        "race_count_lines": len(matches),
    }


def parse_dynamic_access_observation(log_text: str) -> dict[str, int]:
    matches = DYNAMIC_ACCESS_SUMMARY_RE.findall(log_text)
    columns = (
        "dynamic_access_total",
        "dynamic_access_complete",
        "dynamic_access_exact",
        "dynamic_access_symbolic",
        "dynamic_access_incomplete",
        "dynamic_access_path_guarded",
        "dynamic_access_root_rebound",
    )
    totals = {column: 0 for column in columns}
    for match in matches:
        for column, value in zip(columns, match):
            totals[column] += int(value)
    totals["dynamic_access_summary_lines"] = len(matches)
    return totals


def compare_result(classification: dict[str, Any], expected: bool) -> str:
    status = classification["classification_status"]
    if status != "RESULT":
        return str(status)
    actual = classification["tool_verdict"] == "TRUE(data-race)"
    return "PASS" if actual == expected else "MISMATCH"


def terminate_process_group(process: subprocess.Popen[Any]) -> None:
    try:
        os.killpg(process.pid, signal.SIGTERM)
        process.wait(timeout=2)
    except (ProcessLookupError, subprocess.TimeoutExpired):
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass


def run_task(
    task: Task,
    clang: Path,
    run_root: Path,
    timeout_seconds: float,
    extra_args: Sequence[str],
    observe_dynamic_accesses: bool = False,
    dynamic_access_mode: str = "off",
) -> dict[str, Any]:
    task_dir = run_root / "tasks" / safe_task_directory(task)
    task_dir.mkdir(parents=True, exist_ok=False)
    log_path = task_dir / "output.log"
    staged_inputs = stage_inputs(task, task_dir)
    command = make_command(clang, task, staged_inputs, extra_args)

    started_at = utc_now()
    started = time.monotonic()
    exit_code: int | None = None
    timed_out = False
    launch_error: str | None = None
    process_environment = os.environ.copy()
    if observe_dynamic_accesses:
        process_environment["RACECHECKER_OBSERVE_DYNAMIC_ACCESSES"] = "1"
    process_environment["RACECHECKER_DYNAMIC_ACCESS_MODE"] = dynamic_access_mode
    with log_path.open("wb") as log:
        try:
            process = subprocess.Popen(
                command,
                cwd=task_dir,
                stdout=log,
                stderr=subprocess.STDOUT,
                start_new_session=True,
                env=process_environment,
            )
            try:
                exit_code = process.wait(timeout=timeout_seconds)
            except subprocess.TimeoutExpired:
                timed_out = True
                terminate_process_group(process)
                exit_code = process.returncode
        except OSError as error:
            launch_error = f"{type(error).__name__}: {error}"
            log.write((launch_error + "\n").encode("utf-8", errors="replace"))

    elapsed = time.monotonic() - started
    finished_at = utc_now()
    log_text = log_path.read_text(encoding="utf-8", errors="replace")
    classification = classify(log_text, exit_code, timed_out)
    observation = parse_dynamic_access_observation(log_text)
    if launch_error is not None:
        classification = {
            "tool_verdict": "ERROR",
            "classification_status": "ERROR",
            "race_count": None,
            "race_count_lines": 0,
        }

    record: dict[str, Any] = {
        "task_id": task.task_id,
        "yaml_file": str(task.yaml_file),
        "input_files": [str(path) for path in task.input_files],
        "staged_input_files": [str(path) for path in staged_inputs],
        "data_model": task.data_model,
        "expected_verdict": (
            "TRUE(data-race)" if task.expected_verdict else "FALSE(data-race)"
        ),
        **classification,
        **observation,
        "status": compare_result(classification, task.expected_verdict),
        "exit_code": exit_code,
        "timed_out": timed_out,
        "wall_time_seconds": round(elapsed, 6),
        "started_at": started_at,
        "finished_at": finished_at,
        "output_dir": str(task_dir.resolve()),
        "log_file": str(log_path.resolve()),
        "command": command,
    }
    if len(task.input_files) > 1:
        record["warning"] = (
            "Clang invokes RaceChecker once per translation unit; race counts were "
            "summed and cross-translation-unit races are not modeled."
        )
    if launch_error is not None:
        record["error"] = launch_error

    with (task_dir / "result.json").open("w", encoding="utf-8") as stream:
        json.dump(record, stream, ensure_ascii=False, indent=2)
        stream.write("\n")
    return record


def csv_record(record: dict[str, Any]) -> dict[str, Any]:
    row = dict(record)
    row["input_files"] = json.dumps(row["input_files"], ensure_ascii=False)
    row["staged_input_files"] = json.dumps(
        row["staged_input_files"], ensure_ascii=False
    )
    row["command"] = shlex.join(row["command"])
    for field in CSV_FIELDS:
        if row.get(field) is None:
            row[field] = ""
    return {field: row.get(field, "") for field in CSV_FIELDS}


def write_results(run_root: Path, records: list[dict[str, Any]]) -> None:
    ordered = sorted(records, key=lambda item: item["task_id"])
    with (run_root / "results.jsonl").open("w", encoding="utf-8") as stream:
        for record in ordered:
            stream.write(json.dumps(record, ensure_ascii=False) + "\n")
    with (run_root / "results.csv").open(
        "w", encoding="utf-8", newline=""
    ) as stream:
        writer = csv.DictWriter(stream, fieldnames=CSV_FIELDS)
        writer.writeheader()
        writer.writerows(csv_record(record) for record in ordered)


def count_values(records: Iterable[dict[str, Any]], field: str) -> dict[str, int]:
    counts: dict[str, int] = {}
    for record in records:
        value = str(record[field])
        counts[value] = counts.get(value, 0) + 1
    return dict(sorted(counts.items()))


def write_progress(
    run_root: Path,
    records: list[dict[str, Any]],
    selected_count: int,
    suite_elapsed: float,
) -> None:
    progress = {
        "updated_at": utc_now(),
        "completed_task_count": len(records),
        "selected_task_count": selected_count,
        "remaining_task_count": selected_count - len(records),
        "suite_wall_time_seconds": round(suite_elapsed, 6),
        "statuses": count_values(records, "status"),
    }
    with (run_root / "progress.json").open("w", encoding="utf-8") as stream:
        json.dump(progress, stream, ensure_ascii=False, indent=2)
        stream.write("\n")


def build_summary(records: list[dict[str, Any]], suite_elapsed: float) -> dict[str, Any]:
    task_time = sum(record["wall_time_seconds"] for record in records)
    dynamic_total = sum(record.get("dynamic_access_total", 0) for record in records)
    dynamic_complete = sum(
        record.get("dynamic_access_complete", 0) for record in records
    )
    return {
        "task_count": len(records),
        "expected_verdicts": count_values(records, "expected_verdict"),
        "tool_verdicts": count_values(records, "tool_verdict"),
        "statuses": count_values(records, "status"),
        "suite_wall_time_seconds": round(suite_elapsed, 6),
        "sum_task_wall_time_seconds": round(task_time, 6),
        "mean_task_wall_time_seconds": (
            round(task_time / len(records), 6) if records else 0
        ),
        "max_task_wall_time_seconds": max(
            (record["wall_time_seconds"] for record in records), default=0
        ),
        "dynamic_access_observation": {
            "total": dynamic_total,
            "complete": dynamic_complete,
            "exact": sum(
                record.get("dynamic_access_exact", 0) for record in records
            ),
            "symbolic": sum(
                record.get("dynamic_access_symbolic", 0) for record in records
            ),
            "incomplete": sum(
                record.get("dynamic_access_incomplete", 0) for record in records
            ),
            "path_guarded": sum(
                record.get("dynamic_access_path_guarded", 0) for record in records
            ),
            "root_rebound": sum(
                record.get("dynamic_access_root_rebound", 0) for record in records
            ),
            "completeness_rate": (
                round(dynamic_complete / dynamic_total, 6) if dynamic_total else None
            ),
        },
    }


def default_paths() -> tuple[Path, Path, Path]:
    workspace_root = Path(__file__).resolve().parents[2]
    benchmark_candidates = [
        workspace_root.parent / "sv-benchmarks" / "c" / "Concurrency.set",
        workspace_root.parents[1] / "sv-benchmarks" / "c" / "Concurrency.set",
        workspace_root / "sv-benchmarks" / "c" / "Concurrency.set",
    ]
    target = next(
        (path for path in benchmark_candidates if path.exists()),
        benchmark_candidates[0],
    )
    clang_candidates = [
        workspace_root / "install" / "bin" / "clang",
        workspace_root / "build" / "bin" / "clang",
    ]
    clang = next(
        (path for path in clang_candidates if path.exists()), clang_candidates[0]
    )
    timestamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    output = workspace_root / "racechecker" / "svcomp-results" / timestamp
    return target, clang, output


def parse_args(argv: Sequence[str] | None = None) -> argparse.Namespace:
    default_target, default_clang, default_output = default_paths()
    parser = argparse.ArgumentParser(
        description=(
            "Run TrustC Clang (-x tc -fverify=datarace) on one SV-COMP YAML "
            "task, a .set file, or a directory."
        )
    )
    parser.add_argument(
        "target",
        nargs="?",
        type=Path,
        default=default_target,
        help=f"task YAML, .set, or directory (default: {default_target})",
    )
    parser.add_argument(
        "--clang",
        type=Path,
        default=default_clang,
        help=f"TrustC clang executable (default: {default_clang})",
    )
    parser.add_argument(
        "--output-dir",
        type=Path,
        default=default_output,
        help=f"new result directory (default: {default_output})",
    )
    parser.add_argument("--timeout", type=float, default=600.0, help="seconds per task")
    parser.add_argument("--jobs", type=int, default=1, help="parallel Clang processes")
    parser.add_argument(
        "--checkpoint-size",
        type=int,
        default=100,
        help="update aggregate result files after this many completed tasks",
    )
    parser.add_argument(
        "--filter",
        action="append",
        help="glob matched against YAML path relative to benchmark root; repeatable",
    )
    parser.add_argument(
        "--filter-file",
        action="append",
        type=Path,
        default=[],
        help="file containing one relative YAML glob per line; repeatable",
    )
    parser.add_argument(
        "--limit", type=int, help="run only the first N selected tasks"
    )
    parser.add_argument(
        "--sample", type=int, help="randomly select N tasks after filtering"
    )
    parser.add_argument(
        "--seed", type=int, default=20260819, help="seed used by --sample"
    )
    parser.add_argument(
        "--clang-arg",
        action="append",
        default=[],
        help="additional Clang argument; repeat for multiple arguments",
    )
    parser.add_argument(
        "--observe-dynamic-accesses",
        action="store_true",
        help=(
            "record dynamic-object access descriptions without including them "
            "in race decisions"
        ),
    )
    parser.add_argument(
        "--dynamic-access-mode",
        choices=("off", "exact", "symbolic"),
        default="off",
        help="dynamic-object race checking mode (default: off)",
    )
    parser.add_argument(
        "--list", action="store_true", help="list selected tasks without running Clang"
    )
    return parser.parse_args(argv)


def validate_args(args: argparse.Namespace) -> None:
    if args.timeout <= 0:
        raise ValueError("--timeout must be positive")
    if args.jobs <= 0:
        raise ValueError("--jobs must be positive")
    if args.checkpoint_size <= 0:
        raise ValueError("--checkpoint-size must be positive")
    if args.limit is not None and args.limit < 0:
        raise ValueError("--limit must be non-negative")
    if args.sample is not None and args.sample < 0:
        raise ValueError("--sample must be non-negative")
    if args.sample is not None and args.limit is not None:
        raise ValueError("--sample and --limit cannot be used together")


def read_filter_files(paths: Sequence[Path]) -> list[str]:
    patterns: list[str] = []
    for path in paths:
        for raw_line in path.read_text(encoding="utf-8").splitlines():
            pattern = raw_line.split("#", 1)[0].strip()
            if pattern:
                patterns.append(pattern)
    return patterns


def main(argv: Sequence[str] | None = None) -> int:
    args = parse_args(argv)
    try:
        validate_args(args)
        file_filters = read_filter_files(args.filter_file)
        selected_filters = [*(args.filter or []), *file_filters]
        yaml_files, benchmark_root = discover_yaml_files(args.target)
        tasks: list[Task] = []
        skipped_non_race = 0
        for path in yaml_files:
            relative = yaml_relative_name(path, benchmark_root)
            if selected_filters and not any(
                fnmatch.fnmatch(relative, pattern) for pattern in selected_filters
            ):
                continue
            task = parse_task(path, benchmark_root)
            if task is None:
                skipped_non_race += 1
            else:
                tasks.append(task)
        if args.sample is not None:
            if args.sample > len(tasks):
                raise ValueError(
                    f"--sample {args.sample} exceeds {len(tasks)} selected tasks"
                )
            tasks = sorted(
                random.Random(args.seed).sample(tasks, args.sample),
                key=lambda task: task.task_id,
            )
        if args.limit is not None:
            tasks = tasks[: args.limit]
    except (OSError, RuntimeError, ValueError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 2

    print(
        f"Discovered {len(yaml_files)} YAML files; selected {len(tasks)} "
        f"no-data-race tasks; skipped {skipped_non_race} other tasks."
    )
    if args.list:
        for task in tasks:
            expected = "TRUE" if task.expected_verdict else "FALSE"
            print(f"{task.task_id}\t{task.data_model}\t{expected}")
        return 0
    if not tasks:
        print("error: no no-data-race tasks selected", file=sys.stderr)
        return 2

    clang = args.clang.resolve()
    if not clang.is_file() or not os.access(clang, os.X_OK):
        print(f"error: TrustC clang is not executable: {clang}", file=sys.stderr)
        return 2

    run_root = args.output_dir.resolve()
    try:
        run_root.mkdir(parents=True, exist_ok=False)
    except FileExistsError:
        print(f"error: output directory already exists: {run_root}", file=sys.stderr)
        return 2

    metadata = {
        "format_version": 1,
        "created_at": utc_now(),
        "target": str(args.target.resolve()),
        "benchmark_root": str(benchmark_root.resolve()),
        "clang": str(clang),
        "driver_options": ["-x", "tc", "-fverify=datarace", "-fsyntax-only"],
        "timeout_seconds": args.timeout,
        "jobs": args.jobs,
        "checkpoint_size": args.checkpoint_size,
        "filters": selected_filters or ["*"],
        "filter_files": [str(path.resolve()) for path in args.filter_file],
        "limit": args.limit,
        "sample": args.sample,
        "seed": args.seed if args.sample is not None else None,
        "clang_args": args.clang_arg,
        "observe_dynamic_accesses": args.observe_dynamic_accesses,
        "dynamic_access_mode": args.dynamic_access_mode,
        "selected_task_count": len(tasks),
        "datarace_unwind": 2,
        "notes": [
            "The current Clang driver fixes RaceChecker --unwind to 2.",
            "Clang forwards -m32/-m64 to dranalysis as --ILP32/--LP64.",
            "SV-COMP .i files are copied to .c names because RewriteTC emits "
            "an empty result for a main file named with the .i suffix.",
        ],
    }
    with (run_root / "run.json").open("w", encoding="utf-8") as stream:
        json.dump(metadata, stream, ensure_ascii=False, indent=2)
        stream.write("\n")

    records: list[dict[str, Any]] = []
    suite_started = time.monotonic()
    write_results(run_root, records)
    write_progress(run_root, records, len(tasks), 0)
    print(f"Live CSV: {run_root / 'results.csv'}")
    try:
        with ThreadPoolExecutor(max_workers=args.jobs) as executor:
            future_tasks = {
                executor.submit(
                    run_task,
                    task,
                    clang,
                    run_root,
                    args.timeout,
                    args.clang_arg,
                    args.observe_dynamic_accesses,
                    args.dynamic_access_mode,
                ): task
                for task in tasks
            }
            for completed, future in enumerate(as_completed(future_tasks), start=1):
                task = future_tasks[future]
                try:
                    record = future.result()
                except Exception as error:
                    print(f"[internal error] {task.task_id}: {error}", file=sys.stderr)
                    continue
                records.append(record)
                print(
                    f"[{completed}/{len(tasks)}] {record['task_id']}: "
                    f"{record['tool_verdict']} / {record['status']} "
                    f"(races={record['race_count']}, "
                    f"{record['wall_time_seconds']:.3f}s)",
                    flush=True,
                )
                if completed % args.checkpoint_size == 0:
                    elapsed = time.monotonic() - suite_started
                    write_results(run_root, records)
                    write_progress(run_root, records, len(tasks), elapsed)
    except KeyboardInterrupt:
        print("Interrupted; writing completed results.", file=sys.stderr)

    suite_elapsed = time.monotonic() - suite_started
    write_results(run_root, records)
    write_progress(run_root, records, len(tasks), suite_elapsed)
    summary = build_summary(records, suite_elapsed)
    summary["completed_task_count"] = len(records)
    summary["incomplete_task_count"] = len(tasks) - len(records)
    with (run_root / "summary.json").open("w", encoding="utf-8") as stream:
        json.dump(summary, stream, ensure_ascii=False, indent=2)
        stream.write("\n")

    print(f"Results: {run_root}")
    print(json.dumps(summary, ensure_ascii=False))
    return 0 if len(records) == len(tasks) else 1


if __name__ == "__main__":
    raise SystemExit(main())
