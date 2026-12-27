#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Score paired, independent field clips on one annotated timeline per clip."""
import argparse
import hashlib
import json
from pathlib import Path
import re
from statistics import median


LANES = ("radar_ms", "radar_csi_ms")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def unique(pairs):
    row = {}
    for key, value in pairs:
        require(key not in row, f"duplicate JSON key: {key}")
        row[key] = value
    return row


def score(times, start, window):
    if start is None:
        return {"outcome": "quiet", "false_events": len(times)}
    match = next((t for t in times if start <= t < start + window), None)
    return {"outcome": "hit" if match is not None else "miss",
            "delay_ms": None if match is None else match - start,
            "extra_events": len(times) - int(match is not None)}


def summarize(rows, lane, quiet_ms):
    arrivals = [r[lane] for r in rows if r["truth"] == "arrival"]
    delays = [r["delay_ms"] for r in arrivals if r["outcome"] == "hit"]
    false = sum(r[lane]["false_events"] for r in rows if r["truth"] == "quiet")
    return {"hits": len(delays), "misses": len(arrivals) - len(delays),
            "median_delay_ms": median(delays) if delays else None,
            "arrival_extras": sum(r["extra_events"] for r in arrivals),
            "quiet_false_events": false if quiet_ms else None,
            "quiet_per_hour": false * 3600000 / quiet_ms if quiet_ms else None}


def compare(path):
    with Path(path).open("rb") as stream:
        raw = stream.read(8 * 1024 * 1024 + 1)
    require(len(raw) <= 8 * 1024 * 1024, "split inputs above 8 MiB")
    data = json.loads(raw.decode("utf-8-sig"), object_pairs_hook=unique)
    require(isinstance(data, dict) and data.get("schema") == "deskbot.field-trials.v1",
            "expected deskbot.field-trials.v1")
    require(set(data) == {"schema", "simulated", "window_ms", "trials"}, "unexpected document fields")
    window, simulated = data.get("window_ms"), data.get("simulated")
    require(type(window) is int and 0 < window <= 86400000, "invalid window_ms")
    require(type(simulated) is bool, "expected simulated flag")
    require(isinstance(data.get("trials"), list) and data["trials"], "expected clips")
    rows, excluded, ids, sources = [], [], set(), set()
    for trial in data["trials"]:
        require(isinstance(trial, dict), "expected trial object")
        key, duration = trial.get("id"), trial.get("duration_ms")
        require(isinstance(key, str) and key.strip() == key and key and key not in ids,
                f"missing or duplicate id: {key}")
        ids.add(key)
        allowed = {"id", "simulated", "duration_ms", "truth", "arrival_ms", "reason", *LANES}
        if not simulated:
            allowed.add("source_sha256")
        require(set(trial) <= allowed, f"{key}: unexpected trial fields")
        require(trial.get("simulated") is simulated, f"{key}: missing or mixed simulated flag")
        if not simulated:
            digest = trial.get("source_sha256")
            require(isinstance(digest, str) and re.fullmatch("[0-9a-f]{64}", digest)
                    and digest not in sources, f"{key}: invalid or duplicate source hash")
            sources.add(digest)
        require(type(duration) is int and 0 < duration <= 86400000, f"{key}: invalid duration")
        truth, start = trial.get("truth"), trial.get("arrival_ms")
        require(truth in ("quiet", "arrival"), f"{key}: expected explicit truth")
        if truth == "arrival":
            require(type(start) is int and 0 <= start <= duration - window,
                    f"{key}: incomplete arrival window")
        else:
            require(start is None, f"{key}: conflicting quiet label")

        for lane in LANES:
            require(lane in trial, f"{key}: missing {lane}")
            times = trial[lane]
            if times is not None:
                require(isinstance(times, list) and
                        all(type(t) is int and 0 <= t < duration for t in times) and
                        all(a < b for a, b in zip(times, times[1:])),
                        f"{key}: invalid or unordered {lane}")
        if any(trial[lane] is None for lane in LANES):
            why = trial.get("reason")
            require(isinstance(why, str) and why.strip(), f"{key}: explain missing observation")
            excluded.append({"id": key, "reason": why})
            continue
        require("reason" not in trial, f"{key}: mark missing observations as null")
        a, b = (score(trial[lane], start, window) for lane in LANES)
        rows.append({"id": key, "truth": truth, "duration_ms": duration,
                     "radar": a, "radar_csi": b})

    require(rows, "no complete pair")
    quiet_ms = sum(r["duration_ms"] for r in rows if r["truth"] == "quiet")
    gained, lost, paired, quiet_delta = [], [], [], {}
    for r in rows:
        a, b = r["radar"], r["radar_csi"]
        if r["truth"] == "quiet":
            quiet_delta[r["id"]] = b["false_events"] - a["false_events"]
        elif a["outcome"] != b["outcome"]:
            (gained if b["outcome"] == "hit" else lost).append(r["id"])
        elif a["outcome"] == "hit":
            paired.append(b["delay_ms"] - a["delay_ms"])
    return {"schema": "deskbot.field-comparison.v1", "simulated": simulated,
            "source_sha256": hashlib.sha256(raw).hexdigest(), "window_ms": window,
            "pairs": len(rows), "excluded": excluded, "quiet_ms": quiet_ms,
            "radar": summarize(rows, "radar", quiet_ms),
            "radar_csi": summarize(rows, "radar_csi", quiet_ms),
            "delta": {"gained": gained, "lost": lost, "quiet_events": quiet_delta,
                      "both_hit": len(paired),
                      "paired_median_delay_ms": median(paired) if paired else None},
            "clips": rows}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(compare(args.input), indent=2))
    except (ValueError, OSError, RecursionError) as error:
        parser.error(str(error))
