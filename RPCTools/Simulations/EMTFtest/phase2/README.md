# EMTF efficiency analysis setup

Follow the [sample and plot commands](../../../../README.md#plot-emtf-efficiency)
in the main README. Use the CMSSW Python environment for FWLite and ROOT.
The launcher has been tested with EMTFAnalysis revision `88584ce`. Point
`EMTFANALYSIS` to the directory containing `src/emtf`.

If the analysis dependencies are missing or incompatible, install the tested
versions in the run directory and export the path before calling the launcher.

```bash
python3 -m pip install --target "$run/python" \
  numpy==1.26.4 scipy==1.15.3 matplotlib==3.8.4 numba==0.61.2
export EMTF_ANALYSIS_DEPS="$run/python"
```

Use the `NegEnd` preset for the negative endcap. For several generation
jobs, assign a different `jobIndex` to each. Use `prepareEMTF=true` with
`RPCtest` to save the trigger inputs for `EMTF_Track_finding.py`. You can
pass multiple `events.root` files as a comma-separated `inputFiles` list,
or run tracking separately and pass all paired track files after `--replay`.
All files in one plot run must use the same ordered `rpcInputA` and
`rpcInputB` modes.

## Efficiency definition

The analysis extrapolates the generated muon to the station-2 reference
plane at z = +850 or -850 cm. It fills bins of width 0.05 in the absolute
pseudorapidity of that position. A passing event has at least one valid
prompt candidate in BX 0 in the same endcap, with 1.2 <= abs(L1 eta) < 2.4,
quality code >= 14, reliability code 127, and L1 pT at or above the threshold.

The `*_inclusive` figures use the full generated pT range (2–120 GeV with
the single-muon preset defaults). The `*_plateau` figures use a separate
denominator with generated pT at least 4 GeV above the L1 threshold.
`paired_events.csv` contains the per-event decisions. In `summary.json`,
`comparison` records the two input modes and `diff_pp` is the efficiency of A
minus that of B in percentage points.
