#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

i=0
while true; do
  i=$((i+1))
  echo "=== pipeline run #$i ==="

  python3 pipeline.py \
    --run-config run_conf.ndjson \
    --tla-config conf.ndjson \
    --spec ../spec/RaftTrace.tla \
    --out-trace data/trace.ndjson \
    --clock data/abeille-raft.clock || {
      rc=$?
      echo "=== TLC failed (pipeline exit code $rc) on run #$i ==="
      exit "$rc"
    }
done
