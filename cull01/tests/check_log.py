#!/usr/bin/env python3
"""Summarize RE9 VA, culling and UMAX log evidence without exposing raw log rows."""
import argparse
import json
import re
import sys
import zipfile
from collections import Counter
from contextlib import contextmanager
from io import TextIOWrapper

IB = ":d3d12_command_list_IASetIndexBuffer: Invalid VA lookup."
VB = ":d3d12_command_list_IASetVertexBuffers: Attempting to bind a VBO VA that does not exist"
PREFIX = re.compile(r"^(?:(\d+\.\d+):)?([0-9a-f]+):([0-9a-f]+):", re.I)
PAIR = re.compile(r"UMAX02(?:\.1)? pair=([0-9a-f]{16}) validation=pass\b")
REC = re.compile(r"UMAX02(?:\.1)? recorded=([0-9a-f]{16}) indirect=([01]) phases=2\b")
REJECT = re.compile(r"Attempting to use Int64Atomic operations in shader ([0-9a-f]{16}), but this is not supported\.")
CULL = re.compile(r"NX02v1 submit=\d+ .*? hash=(b677d48c0873c782|d4a17001fc5d0f80) skip=([01])\b")
RETIRED = re.compile(r"CULL01 retired submission hash=([0-9a-f]{16}) indirect=([01])\b")
BATCH = re.compile(r"CULL01 recorded hash=b677d48c0873c782 workers=(\d+) batches=(\d+) total=256\b")
PROFILE = re.compile(r"GS01\.1 active re9\.exe mode=([01]{3})\b")


@contextmanager
def open_log(path):
    if path == "-":
        yield sys.stdin
    elif zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as archive:
            logs = [m for m in archive.infolist() if not m.is_dir()
                    and m.filename.lower().endswith((".txt", ".log"))]
            if len(logs) != 1:
                raise ValueError("ZIP must contain exactly one .txt or .log member")
            with archive.open(logs[0]) as raw, TextIOWrapper(raw, encoding="utf-8-sig", errors="replace") as lines:
                yield lines
    else:
        with open(path, encoding="utf-8-sig", errors="replace") as lines:
            yield lines


def summarize(lines):
    counts = Counter()
    retired, batched = Counter(), Counter()
    groups = Counter()
    pending = {}
    pair, record, reject, cull, profile = (Counter() for _ in range(5))
    start = first_ia = last_ia = end = None
    for line in lines:
        prefix = PREFIX.match(line)
        if prefix and prefix[1]:
            end = float(prefix[1])
            if start is None:
                start = end
        for pattern, target in ((PAIR, pair), (REC, record), (REJECT, reject),
                                (CULL, cull), (PROFILE, profile), (RETIRED, retired), (BATCH, batched)):
            if match := pattern.search(line):
                target["/".join(match.groups())] += 1
        if re.search(r"\b(?:VK_ERROR_DEVICE_LOST|DXGI_ERROR_DEVICE_(?:REMOVED|HUNG))\b", line):
            counts["textual_device_loss_signals"] += 1

        ib, vb = IB in line, VB in line
        if not (ib or vb):
            continue
        counts["index" if ib else "vertex"] += 1
        if not prefix:
            counts["unattributed"] += 1
            continue
        if prefix[1]:
            if first_ia is None:
                first_ia = end
            last_ia = end
        thread = prefix[2], prefix[3]
        if ib:
            if thread in pending:
                groups[pending[thread]] += 1
            pending[thread] = 0
        elif thread in pending:
            pending[thread] += 1
        else:
            counts["vertex_before_index_on_thread"] += 1

    for total in pending.values():
        groups[total] += 1

    return {
        "ia_recording_warnings": {
            k: counts[k] for k in ("vertex", "index", "unattributed", "vertex_before_index_on_thread")
        },
        "thread_filtered_vertices_after_each_index": dict(sorted(groups.items())),
        "threads_with_index_warnings": len(pending),
        "first_ia_seconds_from_log_start": None if first_ia is None else round(first_ia - start, 3),
        "last_ia_seconds_from_log_start": None if last_ia is None else round(last_ia - start, 3),
        "timestamped_log_span_seconds": None if start is None else round(end - start, 3),
        "cull01_batched_recordings_sampled_workers_batches": dict(batched),
        "cull01_retired_submissions_sampled_by_hash_indirect": dict(retired),
        "gs011_profile_activations": dict(profile),
        "nx02_hash_skip_observations_sampled": dict(cull),
        "umax_validated_pipeline_pairs": dict(pair),
        "umax_two_phase_recordings_sampled_by_hash_indirect": dict(record),
        "int64atomic_validation_rejections": dict(reject),
        "textual_device_loss_signals": counts["textual_device_loss_signals"],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", nargs="+", help="Text log, single-log ZIP, or '-' for stdin")
    args = parser.parse_args()
    results = []
    try:
        for path in args.trace:
            with open_log(path) as lines:
                results.append(summarize(lines))
    except (OSError, zipfile.BadZipFile, ValueError) as exc:
        parser.exit(2, f"cannot summarize trace: {exc}\n")
    print(json.dumps(results[0] if len(results) == 1 else results, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
