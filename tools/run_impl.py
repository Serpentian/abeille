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


def is_running(proc: Popen | None) -> bool:
    return proc is not None and proc.poll() is None


def signal_from_name(name):
    if isinstance(name, int):
        return name

    if name is None:
        return signal.SIGINT

    normalized = str(name).upper()
    mapping = {
        "SIGINT": signal.SIGINT,
        "SIGTERM": signal.SIGTERM,
        "SIGKILL": signal.SIGKILL,
    }

    if normalized not in mapping:
        raise ValueError(
            f"unsupported signal '{name}', expected one of: "
            f"{', '.join(mapping.keys())}"
        )

    return mapping[normalized]


def resolve_path(path_str, base_dir: Path) -> Path:
    path = Path(path_str)
    if path.is_absolute():
        return path
    return (base_dir / path).resolve()

def trace_path_for_incarnation(base_trace_path: Path, incarnation: int) -> Path:
    return base_trace_path.with_name(
        f"{base_trace_path.stem}.part{incarnation:03d}{base_trace_path.suffix}"
    )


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


def start_node_process(node: dict, *, config_dir: Path, workdir: Path,
                       binary: Path, clock_path: Path, trace_path: Path) -> Popen:
    name = node["name"]
    node_cfg = resolve_path(node["config"], config_dir)
    trace_path.parent.mkdir(parents=True, exist_ok=True)

    args = [str(binary), "--config", str(node_cfg)]
    env = os.environ.copy()
    env["TLAC_TRACE_FILE"] = str(trace_path)
    env["TLAC_CLOCK_FILE"] = str(clock_path)

    print(f"start {name}: {' '.join(args)}")
    return Popen(args, cwd=str(workdir), env=env)


def schedule_event(events: list[dict], event: dict):
    events.append(event)
    events.sort(key=lambda e: float(e["at_s"]))


def execute_event(event: dict, node_states: dict, *, config_dir: Path,
                  workdir: Path, binary: Path, clock_path: Path,
                  events: list[dict]):
    action = event["action"]
    node_name = event["node"]

    if node_name not in node_states:
        raise ValueError(f"unknown node in event: {node_name}")

    state = node_states[node_name]
    proc = state["proc"]

    if action == "start":
        if is_running(proc):
            print(f"event start({node_name}) ignored: node is already running")
            return
        incarnation = state["incarnation"]
        base_trace_path = resolve_path(state["node"]["trace"], config_dir)
        trace_path = trace_path_for_incarnation(base_trace_path, incarnation)
        state["proc"] = start_node_process(
            state["node"],
            config_dir=config_dir,
            workdir=workdir,
            binary=binary,
            clock_path=clock_path,
            trace_path=trace_path,
        )
        state["trace_files"].append(str(trace_path))
        state["incarnation"] += 1
        state["expected_running"] = True
        return

    if action in ("stop", "kill"):
        sig = signal_from_name(event.get("signal", "SIGINT" if action == "stop" else "SIGKILL"))
        state["expected_running"] = False
        if is_running(proc):
            print(f"event {action}({node_name}, {sig.name})")
            proc.send_signal(sig)
        else:
            print(f"event {action}({node_name}) ignored: node is not running")
        return

    if action == "restart":
        stop_signal = signal_from_name(event.get("signal", "SIGINT"))
        restart_delay_s = float(event.get("restart_delay_s", 1.0))
        state["expected_running"] = False
        if is_running(proc):
            print(f"event restart-stop({node_name}, {stop_signal.name})")
            proc.send_signal(stop_signal)
        else:
            print(f"event restart-stop({node_name}) ignored: node is not running")

        schedule_event(events, {
            "at_s": float(event["at_s"]) + restart_delay_s,
            "action": "start",
            "node": node_name,
        })
        return

    raise ValueError(f"unsupported event action: {action}")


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
    events = sorted(cfg.get("events", []), key=lambda e: float(e["at_s"]))
    nodes = cfg.get("nodes", [])

    if not nodes:
        raise ValueError("run config must contain a non-empty 'nodes' array")

    node_states = {}
    for node in nodes:
        name = node.get("name")
        if not name:
            raise ValueError("every node must have a non-empty 'name'")
        if name in node_states:
            raise ValueError(f"duplicate node name in run config: {name}")
        node_states[name] = {
            "node": node,
            "proc": None,
            "expected_running": False,
            "incarnation": 0,
            "trace_files": [],
        }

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
            incarnation = node_states[name]["incarnation"]
            base_trace_path = resolve_path(node["trace"], config_dir)
            trace_path = trace_path_for_incarnation(base_trace_path, incarnation)
            proc = start_node_process(
                node,
                config_dir=config_dir,
                workdir=workdir,
                binary=binary,
                clock_path=clock_path,
                trace_path=trace_path,
            )
            node_states[name]["proc"] = proc
            node_states[name]["expected_running"] = True
            node_states[name]["trace_files"].append(str(trace_path))
            node_states[name]["incarnation"] += 1
            time.sleep(node_start_gap_s)

        print(f"--- All nodes started, waiting {startup_delay_s:.2f}s for stabilization ---")
        time.sleep(startup_delay_s)

        print("--- Event clock starts now ---")
        start_ts = time.monotonic()
        deadline = start_ts + duration_s
        next_event_idx = 0

        while time.monotonic() < deadline:
            elapsed = time.monotonic() - start_ts

            while next_event_idx < len(events) and float(events[next_event_idx]["at_s"]) <= elapsed:
                execute_event(
                    events[next_event_idx],
                    node_states,
                    config_dir=config_dir,
                    workdir=workdir,
                    binary=binary,
                    clock_path=clock_path,
                    events=events,
                )
                next_event_idx += 1

            for name, state in node_states.items():
                proc = state["proc"]
                if proc is None:
                    continue

                rc = proc.poll()
                if rc is None:
                    continue

                if state["expected_running"]:
                    print(f"node {name} exited unexpectedly with code {rc}")
                    return rc if rc != 0 else 1

                print(f"node {name} stopped with code {rc}")
                state["proc"] = None
            time.sleep(0.1)

        return 0

    finally:
        print("--- Sending SIGINT to all nodes ---")
        for state in node_states.values():
            terminate_gracefully(state["proc"], signal.SIGINT)

        grace_deadline = time.time() + shutdown_grace_s
        while time.time() < grace_deadline:
            alive = [state["proc"] for state in
                node_states.values() if is_running(state["proc"])]
            if not alive:
                break
            time.sleep(0.1)

        print("--- Escalating remaining processes if needed ---")
        for state in node_states.values():
            if is_running(state["proc"]):
                terminate_gracefully(state["proc"], signal.SIGTERM)

        time.sleep(0.2)

        for state in node_states.values():
            if is_running(state["proc"]):
                kill_force(state["proc"], signal.SIGKILL)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Run abeille raft nodes from an NDJSON config")
    parser.add_argument("--config", type=str, default="run_conf.ndjson", help="Run config NDJSON file")
    args = parser.parse_args()
    raise SystemExit(run(args.config))

