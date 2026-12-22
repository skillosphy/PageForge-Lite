#!/usr/bin/env python3
"""Run PageForge Lite correctness checks, 48-run benchmark suite, or custom frame/policy sweeps."""

import argparse
import csv
import pathlib
import subprocess
import sys
from typing import Dict, List, Tuple

ROOT = pathlib.Path(__file__).resolve().parent.parent
DEFAULT_BUILD = ROOT / "build"
TRACES_DIR = ROOT / "Project Guide" / "Project 15%_2" / "traces"
EXPECTED_DIR = ROOT / "Project Guide" / "Project 15%_2" / "expected"

TINY_EXPECTED: Dict[str, str] = {
    "lru": "lru,3,4,20,17,4,0.1667",
    "clock": "clock,3,3,21,18,4,0.1250",
    "lru2": "lru2,3,9,15,12,3,0.3750",
    "arc": "arc,3,6,18,15,4,0.2500",
}


def run_cmd(cmd: List[str]) -> str:
    res = subprocess.run(cmd, capture_output=True, text=True, check=True)
    return res.stdout


def verify_tiny(build_dir: pathlib.Path) -> None:
    sim = str(build_dir / "sim")
    index_sim = str(build_dir / "index_sim")

    for policy, expected in TINY_EXPECTED.items():
        got = run_cmd([sim, str(TRACES_DIR / "tiny.trace"), "3", policy]).strip()
        if got != expected:
            raise AssertionError(f"tiny.trace mismatch for {policy}: expected {expected!r}, got {got!r}")
        print(f"[PASS] tiny.trace {policy}: {got}")

    checks: List[Tuple[str, str, str, str]] = [
        ("hash", "idx_tiny_hash.ops", "idx_tiny_hash_page_accesses.txt", "hash,3,4,2,2,1,30"),
        ("btree", "idx_tiny_btree.ops", "idx_tiny_btree_page_accesses.txt", "btree,3,9,5,1,1,8,56"),
    ]
    for idx_type, ops_name, exp_name, exp_struct in checks:
        out_lines = run_cmd([index_sim, str(TRACES_DIR / ops_name), idx_type, "3", "lru", "--dump"]).splitlines()
        exp_accesses = [
            ln.strip()
            for ln in (EXPECTED_DIR / exp_name).read_text().splitlines()
            if ln.strip() and not ln.strip().startswith("#")
        ]
        got_accesses = out_lines[:-2]
        got_struct = out_lines[-2]
        if got_accesses != exp_accesses:
            raise AssertionError(f"{ops_name} --dump mismatch against {exp_name}")
        if got_struct != exp_struct:
            raise AssertionError(f"{ops_name} structure mismatch: expected {exp_struct!r}, got {got_struct!r}")
        print(f"[PASS] {ops_name} ({len(got_accesses)} accesses): {got_struct}")


def run_suite(
    build_dir: pathlib.Path,
    frames_list: List[int],
    policies: List[str],
    csv_path: pathlib.Path | None,
) -> None:
    sim = str(build_dir / "sim")
    index_sim = str(build_dir / "index_sim")

    workloads: List[Tuple[str, str, str]] = [
        ("trace", "zipf_reads", "zipf_reads.trace"),
        ("trace", "scan_pollution", "scan_pollution.trace"),
        ("trace", "mixed", "mixed.trace"),
        ("hash", "idx_point_hash", "idx_point.ops"),
        ("btree", "idx_point_btree", "idx_point.ops"),
        ("btree", "idx_range_btree", "idx_range.ops"),
    ]

    rows: List[Dict[str, str]] = []
    header = f"{'Workload':<16} {'Frames':>6} {'Policy':<6} {'Hits':>7} {'Misses':>7} {'Evict':>7} {'WB':>6} {'HitRatio':>8}"
    print(header)
    print("-" * len(header))

    for frames in frames_list:
        for kind, label, filename in workloads:
            path = str(TRACES_DIR / filename)
            for policy in policies:
                if kind == "trace":
                    pool_line = run_cmd([sim, path, str(frames), policy]).strip()
                else:
                    lines = run_cmd([index_sim, path, kind, str(frames), policy]).strip().splitlines()
                    pool_line = lines[-1]
                pol, fr, hits, misses, evict, wb, hr = pool_line.split(",")
                rows.append({
                    "workload": label,
                    "frames": fr,
                    "policy": pol,
                    "hits": hits,
                    "misses": misses,
                    "evictions": evict,
                    "writebacks": wb,
                    "hit_ratio": hr,
                })
                print(f"{label:<16} {fr:>6} {pol:<6} {hits:>7} {misses:>7} {evict:>7} {wb:>6} {hr:>8}")

    if csv_path is not None:
        csv_path.parent.mkdir(parents=True, exist_ok=True)
        with csv_path.open("w", newline="") as f:
            writer = csv.DictWriter(
                f,
                fieldnames=["workload", "frames", "policy", "hits", "misses", "evictions", "writebacks", "hit_ratio"],
            )
            writer.writeheader()
            writer.writerows(rows)
        print(f"\nSaved {len(rows)} rows to {csv_path}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Experiment and verify PageForge Lite policies.")
    parser.add_argument("--build-dir", type=pathlib.Path, default=DEFAULT_BUILD, help="CMake build directory")
    parser.add_argument("--frames", type=int, nargs="+", default=[32, 128], help="Frame counts to sweep")
    parser.add_argument(
        "--policies",
        nargs="+",
        default=["lru", "clock", "lru2", "arc"],
        help="Policies to benchmark",
    )
    parser.add_argument("--csv", type=pathlib.Path, default=None, help="Optional CSV output path")
    parser.add_argument("--verify", action="store_true", help="Verify tiny.trace and tiny index --dump outputs")
    args = parser.parse_args()

    if args.verify:
        verify_tiny(args.build_dir)
    run_suite(args.build_dir, args.frames, args.policies, args.csv)
    return 0


if __name__ == "__main__":
    sys.exit(main())
