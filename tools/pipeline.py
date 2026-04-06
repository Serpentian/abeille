#!/usr/bin/env python3
import argparse
import copy
import json
import os
import random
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


def read_object_config(filename, what: str):
    config = read_json_or_ndjson(filename)
    if isinstance(config, dict):
        return config
    if isinstance(config, list) and len(config) == 1 and isinstance(config[0], dict):
        return config[0]
    raise ValueError(f"{what} must be either one JSON object or one-line NDJSON object")


def read_run_config(filename):
    return read_object_config(filename, "run config")


def resolve_path(path_str, base_dir: Path) -> Path:
    path = Path(path_str)
    if path.is_absolute():
        return path
    return (base_dir / path).resolve()


def split_run_config(run_cfg: dict):
    base_cfg = {
        k: copy.deepcopy(v)
        for k, v in run_cfg.items()
        if k not in ("clusters",)
    }
    clusters = copy.deepcopy(run_cfg.get("clusters") or [])

    if not clusters:
        return base_cfg, [{"name": base_cfg.get("name", "default")}]

    names = set()
    for idx, cluster in enumerate(clusters):
        if not isinstance(cluster, dict):
            raise ValueError(f"cluster #{idx} must be an object")
        name = cluster.get("name")
        if not name:
            raise ValueError(f"cluster #{idx} must have a non-empty 'name'")
        if name in names:
            raise ValueError(f"duplicate cluster name in run config: {name}")
        names.add(name)

    return base_cfg, clusters


def choose_cluster(clusters: list[dict], *, mode: str, cluster_name: str | None,
                   state_path: Path) -> dict:
    if cluster_name is not None:
        for cluster in clusters:
            if cluster.get("name") == cluster_name:
                return cluster
        raise ValueError(f"unknown cluster '{cluster_name}'")

    if len(clusters) == 1:
        return clusters[0]

    if mode == "single":
        return clusters[0]

    if mode == "random":
        return random.choice(clusters)

    if mode == "round_robin":
        state_path.parent.mkdir(parents=True, exist_ok=True)
        try:
            current = int(state_path.read_text().strip())
        except Exception:
            current = 0
        idx = current % len(clusters)
        state_path.write_text(str(current + 1))
        return clusters[idx]

    raise ValueError(f"unsupported cluster mode: {mode}")


def build_effective_run_config(base_cfg: dict, cluster_cfg: dict, config_dir: Path) -> dict:
    effective = copy.deepcopy(base_cfg)

    for key, value in cluster_cfg.items():
        if key == "tla":
            continue
        effective[key] = copy.deepcopy(value)

    if "nodes" not in effective or not effective["nodes"]:
        raise ValueError("effective run config must contain a non-empty 'nodes' array")

    if "workdir" in effective:
        effective["workdir"] = str(resolve_path(effective["workdir"], config_dir))
    if "binary" in effective:
        effective["binary"] = str(resolve_path(effective["binary"], config_dir))
    if "trace_dir" in effective:
        effective["trace_dir"] = str(resolve_path(effective["trace_dir"], config_dir))
    if "clock" in effective:
        effective["clock"] = str(resolve_path(effective["clock"], config_dir))

    for node in effective["nodes"]:
        node["config"] = str(resolve_path(node["config"], config_dir))
        node["trace"] = str(resolve_path(node["trace"], config_dir))

    return effective


def infer_servers_from_run_config(run_cfg: dict) -> list[str]:
    servers = []
    for node in run_cfg.get("nodes", []):
        node_cfg_path = Path(node["config"])
        with open(node_cfg_path) as f:
            node_cfg = json.load(f)

        raft_address = node_cfg.get("raft_address")
        if not raft_address:
            raise ValueError(
                f"node config {node_cfg_path} does not contain 'raft_address'"
            )
        servers.append(raft_address)
    return servers


def build_effective_tla_config(run_cfg: dict, cluster_cfg: dict) -> dict:
    base_tla = copy.deepcopy(run_cfg.get("tla", {}))
    cluster_tla = copy.deepcopy(cluster_cfg.get("tla", {}))

    effective = {
        "Value": [],
        "MaxElections": 20,
        "MaxRestarts": 0,
    }
    effective.update(base_tla)
    effective.update(cluster_tla)
    effective["Server"] = infer_servers_from_run_config(run_cfg)
    return effective


def write_json_config(path: Path, obj: dict):
    path.parent.mkdir(parents=True, exist_ok=True)
    # active_*.ndjson must stay a single-line JSON object.
    # The TLA Json/TraceSpec integration expects NDJSON-style input;
    # pretty-printed JSON makes the first line just "{", which then
    # blows up in Json.ndDeserialize with EOF.
    with open(path, "w", encoding="utf-8") as f:
        json.dump(obj, f, ensure_ascii=False, separators=(",", ":"))
        f.write("\n")


def collect_trace_files(run_cfg: dict, config_dir: Path):
    files = []
    for node in run_cfg.get("nodes", []):
        trace_name = node.get("trace")
        if not trace_name:
            raise ValueError(f"node {node.get('name', '<unknown>')} is missing 'trace'")
        base = resolve_path(trace_name, config_dir)

        if base.is_file():
            files.append(str(base))

        files.extend(
            str(p.resolve())
            for p in sorted(base.parent.glob(f"{base.stem}.part*{base.suffix}"))
            if p.is_file()
        )

    return sorted(set(files))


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
    parser.add_argument("--spec", type=str, default="../spec/RaftTrace.tla",
                        help="Path to Raft trace wrapper spec")
    parser.add_argument("--out-trace", type=str, default="data/trace.ndjson",
                        help="Merged trace output")
    parser.add_argument("--clock", type=str, default="data/abeille-raft.clock",
                        help="Shared tlac clock file to remove before each run")
    parser.add_argument("--cluster", type=str, default=None,
                        help="Select cluster by name from run config")
    parser.add_argument("--cluster-mode", type=str,
                        choices=["single", "random", "round_robin"],
                        default="single",
                        help="How to choose one cluster when run config contains 'clusters'")
    parser.add_argument("--cluster-state", type=str, default="data/.cluster_index",
                        help="State file used by --cluster-mode round_robin")
    parser.add_argument("-dfs", "--dfs", type=bool,
                        action=argparse.BooleanOptionalAction,
                        help="depth-first search")
    args = parser.parse_args()

    script_dir = Path(__file__).resolve().parent
    run_config_path = resolve_path(args.run_config, script_dir)
    spec_path = resolve_path(args.spec, script_dir)
    out_trace_path = resolve_path(args.out_trace, script_dir)
    clock_path = resolve_path(args.clock, script_dir)
    cluster_state_path = resolve_path(args.cluster_state, script_dir)
    out_trace_path.parent.mkdir(parents=True, exist_ok=True)
    clock_path.parent.mkdir(parents=True, exist_ok=True)

    raw_run_cfg = read_run_config(str(run_config_path))
    base_run_cfg, clusters = split_run_config(raw_run_cfg)
    selected_cluster = choose_cluster(
        clusters,
        mode=args.cluster_mode,
        cluster_name=args.cluster,
        state_path=cluster_state_path,
    )

    effective_run_cfg = build_effective_run_config(
        base_run_cfg,
        selected_cluster,
        run_config_path.parent,
    )
    effective_run_config_path = out_trace_path.parent / "active_run_conf.ndjson"
    write_json_config(effective_run_config_path, effective_run_cfg)

    effective_tla_cfg = build_effective_tla_config(effective_run_cfg, selected_cluster)
    effective_tla_config_path = out_trace_path.parent / "active_conf.ndjson"
    write_json_config(effective_tla_config_path, effective_tla_cfg)

    trace_files_for_cleanup = collect_trace_files(
        effective_run_cfg,
        effective_run_config_path.parent,
    )
    snapshot_files = collect_snapshot_files(effective_run_cfg, effective_run_config_path.parent)

    print("# Clean up")
    cleanup(trace_files_for_cleanup + [str(out_trace_path), str(clock_path)] + snapshot_files)

    print(f"# Selected cluster: {selected_cluster.get('name', '<unnamed>')}")
    print("# Start implementation\n")
    rc = run_impl.run(str(effective_run_config_path))
    # if rc != 0:
        # raise SystemExit(rc)

    trace_files = collect_trace_files(
        effective_run_cfg,
        effective_run_config_path.parent,
    )
    if not trace_files:
        raise RuntimeError("no trace files were produced by the run")

    print("# Merge traces\n")
    trace_merger.run(trace_files, sort=True, remove_meta=True, out=str(out_trace_path))

    print("# Start TLA+ trace spec\n")
    rc = tla_trace_validation.run_tla(
        str(spec_path),
        str(out_trace_path),
        str(effective_tla_config_path),
        args.dfs,
    )
    print("End pipeline.")
    raise SystemExit(rc)


if __name__ == "__main__":
    main()
