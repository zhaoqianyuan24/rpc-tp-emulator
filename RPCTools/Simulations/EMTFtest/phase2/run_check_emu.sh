#!/usr/bin/env bash
# Run the RPCTools EDM adapter with an EMTFAnalysis checkout and CMSSW Python.
# Paths and errors are passed through to the adapter; outputs require a new directory.
set -euo pipefail

if [[ $# -lt 3 || -z "${CMSSW_BASE:-}" ]]; then
    echo "In a CMSSW runtime: bash $0 EMTFANALYSIS_DIR NEW_OUTPUT_DIR --replay PAIRED_EMTF.root [PAIRED_EMTF.root ...]" >&2
    exit 2
fi

analysis_root=$(cd -- "$1" && pwd)
output=$2
shift 2
if [[ ! -f "$analysis_root/src/emtf/commands/phase2/check_performance/analyzers/pt_efficiencies.py" ]]; then
    echo "Missing Phase-2 efficiency analyzer under $analysis_root/src" >&2
    exit 2
fi
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
export PYTHONPATH="$analysis_root/src${EMTF_ANALYSIS_DEPS:+:$EMTF_ANALYSIS_DEPS}${PYTHONPATH:+:$PYTHONPATH}"
export PYTHONDONTWRITEBYTECODE=1
export MPLCONFIGDIR="${MPLCONFIGDIR:-$(dirname -- "$output")/.matplotlib}"
exec python3 "$script_dir/analyze_emtf_efficiency.py" --output "$output" "$@"
