#!/usr/bin/env python3
import argparse
import json
import ndjson
import os
import signal
import time
from pathlib import Path
from subprocess import Popen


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


def terminate_gracefully(proc: Popen, sig=signal.SIGINT):
    if not proc:
        return
    try:
        if proc.poll() is None:
            proc.send_signal(sig)
    except Exception:
        pass


def kill_force(proc: Popen, sig=signal.SIGKILL):
    if not proc:
        return
    try:
        if proc.poll() is None:
            proc.send_signal(sig)
    except Exception:
        pass


def run(run_config_path: str) -> int:
    run_config_path = Path(run_config_path).resolve()
    config_dir = run_config_path.parent
    cfg = read_run_config(str(run_config_path))

    workdir = resolve_path(cfg.get("workdir", ".."), config_dir)
    binary = resolve_path(cfg.get("binary", "../build/abeille-raft"), config_dir)
    trace_dir = resolve_path(cfg.get("trace_dir", "data"), config_dir)
    clock_path = resolve_path(cfg.get("clock", str(trace_dir / "abeille-raft.clock")), config_dir)

    duration_s = float(cfg.get("duration_s", 10.0))
    startup_delay_s = float(cfg.get("startup_delay_s", 1.0))
    node_start_gap_s = float(cfg.get("node_start_gap_s", 0.25))
    shutdown_grace_s = float(cfg.get("shutdown_grace_s", 2.0))
    nodes = cfg.get("nodes", [])

    if not nodes:
        raise ValueError("run config must contain a non-empty 'nodes' array")

    processes = []
    early_exit = False

    try:
        trace_dir.mkdir(parents=True, exist_ok=True)
        clock_path.parent.mkdir(parents=True, exist_ok=True)

        print(f"--- Workdir: {workdir}")
        print(f"--- Binary:  {binary}")
        print("--- Starting abeille raft nodes ---")
        print(f"--- Trace dir: {trace_dir}")
        print(f"--- Clock: {clock_path}")
        for node in nodes:
            name = node["name"]
            node_cfg = resolve_path(node["config"], config_dir)
            args = [str(binary), "--config", str(node_cfg)]
            trace_path = resolve_path(node["trace"], config_dir)
            trace_path.parent.mkdir(parents=True, exist_ok=True)
            env = os.environ.copy()
            env["TLAC_TRACE_FILE"] = str(trace_path)
            env["TLAC_CLOCK_FILE"] = str(clock_path)
            print(f"start {name}: {' '.join(args)}")
            proc = Popen(args, cwd=str(workdir), env=env)
            processes.append((name, proc))
            time.sleep(node_start_gap_s)

        print(f"--- All nodes started, waiting {startup_delay_s:.2f}s for stabilization ---")
        time.sleep(startup_delay_s)

        deadline = time.time() + duration_s
        while time.time() < deadline:
            for name, proc in processes:
                rc = proc.poll()
                if rc is not None:
                    print(f"node {name} exited early with code {rc}")
                    early_exit = True
                    return rc if rc != 0 else 1
            time.sleep(0.1)

        return 0

    finally:
        print("--- Sending SIGINT to all nodes ---")
        for _, proc in processes:
            terminate_gracefully(proc, signal.SIGINT)

        grace_deadline = time.time() + shutdown_grace_s
        while time.time() < grace_deadline:
            alive = [proc for _, proc in processes if proc.poll() is None]
            if not alive:
                break
            time.sleep(0.1)

        print("--- Escalating remaining processes if needed ---")
        for _, proc in processes:
            if proc.poll() is None:
                terminate_gracefully(proc, signal.SIGTERM)

        time.sleep(0.2)

        for _, proc in processes:
            if proc.poll() is None:
                kill_force(proc, signal.SIGKILL)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Run abeille raft nodes from an NDJSON config")
    parser.add_argument("--config", type=str, default="run_conf.ndjson", help="Run config NDJSON file")
    args = parser.parse_args()
    raise SystemExit(run(args.config))

