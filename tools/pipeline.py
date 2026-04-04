#!/usr/bin/env python3
import argparse
import json
import os
from pathlib import Path

import ndjson

import run_impl
import trace_merger
import tla_trace_validation


def read_ndjson(filename):
    with open(filename) as f:
        return ndjson.load(f)


def read_json_or_ndjson(filename):
    with open(filename) as f:
        text = f.read().strip()

    if not text:
        raise ValueError(f"empty config file: {filename}")

    try:
        return json.loads(text)
    except json.JSONDecodeError:
        pass

    return ndjson.loads(text)


def read_run_config(filename):
    config = read_json_or_ndjson(filename)
    if isinstance(config, dict):
        return config
    if isinstance(config, list) and len(config) == 1 and isinstance(config[0], dict):
        return config[0]
    raise ValueError("run config must be either one JSON object or one-line NDJSON object")


def resolve_path(path_str, base_dir: Path) -> Path:
    path = Path(path_str)
    if path.is_absolute():
        return path
    return (base_dir / path).resolve()


def collect_trace_files(run_cfg: dict, config_dir: Path):
    files = []
    for node in run_cfg.get("nodes", []):
        trace_name = node.get("trace")
        if not trace_name:
            raise ValueError(f"node {node.get('name', '<unknown>')} is missing 'trace'")
        files.append(str(resolve_path(trace_name, config_dir)))
    return files


def collect_snapshot_files(run_cfg: dict, config_dir: Path):
    snapshot_files = []
    for node in run_cfg.get("nodes", []):
        node_cfg_path = resolve_path(node["config"], config_dir)
        try:
            with open(node_cfg_path) as f:
                node_cfg = json.load(f)
        except Exception:
            continue

        snapshot_to = node_cfg.get("snapshot_to")
        if snapshot_to:
            snapshot_files.append(str(resolve_path(snapshot_to, node_cfg_path.parent)))
    return snapshot_files


def cleanup(paths):
    for p in paths:
        path = Path(p)
        if path.is_file():
            print(f"remove {path}")
            path.unlink()


def main():
    parser = argparse.ArgumentParser("")
    parser.add_argument("--run-config", type=str, default="run_conf.ndjson",
                        help="NDJSON config used to start abeille nodes")
    parser.add_argument("--tla-config", type=str, default="conf.ndjson",
                        help="NDJSON config consumed by RaftTrace.tla")
    parser.add_argument("--spec", type=str, default="../spec/RaftTrace.tla",
                        help="Path to Raft trace wrapper spec")
    parser.add_argument("--out-trace", type=str, default="data/trace.ndjson",
                        help="Merged trace output")
    parser.add_argument("--clock", type=str, default="data/abeille-raft.clock",
                        help="Shared tlac clock file to remove before each run")
    parser.add_argument("-dfs", "--dfs", type=bool,
                        action=argparse.BooleanOptionalAction,
                        help="depth-first search")
    args = parser.parse_args()

    script_dir = Path(__file__).resolve().parent
    run_config_path = resolve_path(args.run_config, script_dir)
    tla_config_path = resolve_path(args.tla_config, script_dir)
    spec_path = resolve_path(args.spec, script_dir)
    out_trace_path = resolve_path(args.out_trace, script_dir)
    clock_path = resolve_path(args.clock, script_dir)
    out_trace_path.parent.mkdir(parents=True, exist_ok=True)
    clock_path.parent.mkdir(parents=True, exist_ok=True)

    run_cfg = read_run_config(str(run_config_path))
    trace_files = collect_trace_files(run_cfg, run_config_path.parent)
    snapshot_files = collect_snapshot_files(run_cfg, run_config_path.parent)

    print("# Clean up")
    cleanup(trace_files + [str(out_trace_path), str(clock_path)] + snapshot_files)

    print("# Start implementation\n")
    rc = run_impl.run(str(run_config_path))
    # if rc != 0:
        # raise SystemExit(rc)

    print("# Merge traces\n")
    trace_merger.run(trace_files, sort=True, remove_meta=True, out=str(out_trace_path))

    print("# Start TLA+ trace spec\n")
    rc = tla_trace_validation.run_tla(
        str(spec_path),
        str(out_trace_path),
        str(tla_config_path),
        args.dfs,
    )
    print("End pipeline.")
    raise SystemExit(rc)


if __name__ == "__main__":
    main()
