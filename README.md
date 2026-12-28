# Phase-2 RPC/iRPC TP Emulator

This project adds strip-by-strip geometry and an updated iRPC response to CMSSW.
The same RPC and iRPC digis feed offline RecHit reconstruction and the trigger
primitive (TP) emulator, which builds clusters and sends encoded TPs to the
Endcap Muon Track Finder (EMTF).

## Install

Use an EL9 x86-64 environment with Git, CMS CVMFS and access to CMS conditions.
Start in a writable directory.

```bash
source /cvmfs/cms.cern.ch/cmsset_default.sh
export SCRAM_ARCH=el9_amd64_gcc14
cmsrel CMSSW_20_1_0_pre5
cd CMSSW_20_1_0_pre5/src
git clone https://github.com/zhaoqianyuan24/rpc-tp-emulator.git .
cmsenv
scram b -j 4
```

## Generate a single-muon sample

This example generates 2,000 single μ⁻ events in the negative endcap with
flat $p_T$ from 2 to 120 GeV and no pileup. Add `maxEvents=10` for a quick test.

```bash
sim="$CMSSW_BASE/src/RPCTools/Simulations"
run="$CMSSW_BASE/output/single_muon"
cmsRun "$sim/RPCtest/phase2/pset_SingleMuon_NegEnd_FlatPt_2To120GeV.py" \
  prepareEMTF=true outdir="$run/sample"
```

`$run/sample/events.root` contains the EDM products and saved EMTF inputs.
`performance.root` contains the validation trees. Choose a new `run` directory
for each sample. Omit `prepareEMTF=true` to study just RPC/iRPC RecHits and TPs.

The corresponding `PosEnd` preset uses [PU200 inputs](RPCTools/Simulations/doc/pileup.md).
See [RPCtest](RPCTools/Simulations/RPCtest/phase2) for other samples or
[EMTFtest](RPCTools/Simulations/EMTFtest/phase2) to run tracking during generation.

## Plot EMTF efficiency

One `cmsRun` job compares tracking with and without iRPC on the same events.
Choose two different inputs from `all` (RPC + iRPC), `rpc` (RPC only),
`irpc` (iRPC only) and `none` (neither). Other detector inputs stay fixed.

```bash
testdir="$sim/EMTFtest/phase2"
cmsRun "$testdir/EMTF_Track_finding.py" \
  inputFiles="file:$run/sample/events.root" outputFile="$run/paired_emtf.root" \
  rpcInputA=all rpcInputB=rpc
```

Follow the [EMTFAnalysis setup](RPCTools/Simulations/EMTFtest/phase2/README.md)
and set the path to your checkout.

```bash
export EMTFANALYSIS=/path/to/EMTFAnalysis
bash "$testdir/run_check_emu.sh" "$EMTFANALYSIS" "$run/efficiency" \
  --replay "$run/paired_emtf.root"
```

Find the PDF and PNG plots, `summary.json` and `efficiencies.root` in `$run/efficiency`.

If you have older TP files, regenerate the TPs from native digis before tracking.
See the [TP format](DataFormats/L1TMuonPhase2/interface/RPCFirmwareCluster.h) and
[implementation notes](L1Trigger/RPCTriggerPrimitives/doc/Provenance.md).
