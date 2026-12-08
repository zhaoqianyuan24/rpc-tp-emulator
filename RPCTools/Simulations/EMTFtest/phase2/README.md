# Prompt EMTF efficiency

Use the paired single-muon workflow to test iRPC input with a common set of Digi and trigger primitives. Both EMTF instances use the existing 40-input models. `compareIRPC=true` writes `simEmtfDigisPhase2` with iRPC and `emtfWithoutIRPC` with iRPC disabled to the same EDM file.

For a single configuration, pass `rpcInput=all` (default), `rpcInput=rpc`
(ordinary RPC only), `rpcInput=irpc` (iRPC only), or `rpcInput=none` (neither
RPC input) to the same EMTFtest cfg. The setting applies to the EMTF input;
each mode produces both kinds of Digi and TP. Use `compareIRPC=true` with the
default full input to compare with and without iRPC in one job.

Activate the CMSSW runtime and set `EMTFANALYSIS` to the `emtfpp-analysys` checkout containing `src/emtf`. The launcher uses the CMSSW Python for FWLite and ROOT.

```bash
testdir="$CMSSW_BASE/src/RPCTools/Simulations/EMTFtest/phase2"
mkdir -p "$CMSSW_BASE/output"
run=$(mktemp -d "$CMSSW_BASE/output/emtf_efficiency_XXXXXX")
cmsRun "$testdir/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py" \
  compareIRPC=true outdir="$run/sample"
```

If the analysis packages are missing or incompatible, use the following versions, tested with analysis checkout `88584ce` in CMSSW_20_1_0_pre5:

```bash
python3 -m pip install --target "$run/python" \
  numpy==1.26.4 scipy==1.15.3 matplotlib==3.8.4 numba==0.61.2
export EMTF_ANALYSIS_DEPS="$run/python"
```

```bash
bash "$testdir/run_check_emu.sh" "$EMTFANALYSIS" "$run/efficiency" \
  "$run/sample/events.root"
```

The adapter propagates the stable generator muon to the original station-2 plane and passes prompt BX 0 tracks to `PtEfficiencyAnalyzer`. The original analysis owns the quality, reliability and L1 momentum cuts, station-2 eta binning, and ROOT efficiency intervals. The launcher saves all six L1 thresholds in both the inclusive generator-pT selection and the original threshold-plus-4 GeV selection. It also writes the paired per-event decisions and the 1.8–2.4 summary.
