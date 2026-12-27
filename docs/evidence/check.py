#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Check published aggregate arithmetic and optionally verify a local firmware checkout."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess


def require(condition, field):
    if not condition:
        raise ValueError(f"mismatch: {field}")


def check_hardware(root, data):
    source = data["sources"]["hardware"]
    for name, expected in source["git_blob_bytes_sha256"].items():
        blob = subprocess.check_output(
            ["git", "-C", str(root), "cat-file", "blob", f"{source['commit']}:{name}"]
        )
        require(hashlib.sha256(blob).hexdigest() == expected, name)
        if name == "contracts/performance-budget.v1.json":
            budget = json.loads(blob)
            baseline = data["device_baseline"]
            require(budget["id"] == baseline["budget_id"], "budget id")
            require(budget["floors_bytes"] == baseline["floor_bytes"], "budget floors")
    print("PASS pinned hardware source hashes and memory budget")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hardware", type=Path, help="local DeskBot-Hardware Git repository")
    args = parser.parse_args()
    data = json.loads(Path(__file__).with_name("deskbot-s3.json").read_bytes())
    require(data["schema"] == "deskbot.perception.benchmarks/v1", "schema")
    baseline = data["device_baseline"]
    require(sum(baseline["same_boot_segments"]) == 16, "tool coverage")
    margins = {k: v - baseline["floor_bytes"][k] for k, v in baseline["min_bytes"].items()}
    require(margins == baseline["margin_bytes"], "memory margins")

    link = data["prototype_link"]
    variants = link["variants"]
    for name in ("r1", "r1_radar_rx", "r1_csi", "r1_csi_radar_rx"):
        row = variants[name]
        require(row["app_bytes"] - variants["r1"]["app_bytes"] == row["app_delta"], name)
        require(0 < row["app_bytes"] <= link["partition_bytes"], name)
    sim = data["prototype_simulation"]
    require(sim["simulated"] is True, "simulation provenance")
    require(sim["duration_s"] * sim["hz"] == sim["scheduled"], "simulation cadence")
    require(sim["accepted"] + sim["intentional_loss"] == sim["scheduled"], "message totals")

    replay = data["historical_csi"]["activity_replay"]
    total = replay["calibration_runs"] + replay["insufficient_coverage_runs"]
    for event, counts in replay["events"].items():
        require(0 <= counts["fired"] <= counts["trials"], event)
        total += counts["trials"]
    require(total == replay["runs"], "CSI trial totals")
    print("PASS aggregate margins, linked sizes, simulation and CSI trial totals")
    if args.hardware:
        check_hardware(args.hardware, data)


if __name__ == "__main__":
    main()
