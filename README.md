# RPC/iRPC TP Emulator

This repository extends CMSSW_20_1_0_pre5 with strip-by-strip geometry mapping
and a revised iRPC digitization response. The same native RPC/iRPC digis feed
offline RecHit reconstruction and a firmware-style TP emulator. The emulator
reconstructs strip hits, builds clusters, and supplies encoded trigger primitives
to the Phase-2 Endcap Muon Track Finder (EMTF).

For algorithm conventions and contributor history, see the
[implementation and provenance notes](L1Trigger/RPCTriggerPrimitives/doc/Provenance.md).

## Requirements

- CMSSW_20_1_0_pre5, el9_amd64_gcc14.
- Linux x86-64 with a compatible EL9 environment, Git, CMS CVMFS and access to CMS conditions.

Use the environment and conditions configuration provided by your site. For other host operating systems, see the [CMS container instructions](https://cms-sw.github.io/singularity.html).

Unmodified configuration modules are loaded from CMSSW. This repository retains the RPC configuration overrides and complete packages needed for compilation.

## Installation

Run in a writable directory. Create a new CMSSW area and clone into its empty `src` directory:

```bash
source /cvmfs/cms.cern.ch/cmsset_default.sh
export SCRAM_ARCH=el9_amd64_gcc14
cmsrel CMSSW_20_1_0_pre5
cd CMSSW_20_1_0_pre5/src
git clone https://github.com/zhaoqianyuan24/rpc-tp-emulator.git .
cmsenv
scram b -j 4
```

In subsequent sessions, load the CMS environment, enter this area's `src` directory and run `cmsenv`.

## Generate samples

Run configurations from the CMSSW `src` directory. `RPCtest` stops at RecHit/TP; `EMTFtest` also runs endcap muon trigger primitives and EMTF tracking with the existing 40-input models.

```bash
# Positive endcap
cmsRun RPCTools/Simulations/RPCtest/phase2/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py

# Negative endcap
cmsRun RPCTools/Simulations/RPCtest/phase2/pset_SingleMuon_NegEnd_FlatPt_2To120GeV.py
```

For the corresponding EMTF workflow:

```bash
cmsRun RPCTools/Simulations/EMTFtest/phase2/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py
```

Both `RPCtest/phase2` and `EMTFtest/phase2` provide these samples:

| Configuration | Generator |
| --- | --- |
| `pset_SingleMuon_{PosEnd,NegEnd}_FlatPt_2To120GeV.py` | Single mu-, flat pT |
| `pset_SingleMuon_{PosEnd,NegEnd}_FlatInvPt_2To120GeV.py` | Single mu-, flat 1/pT |
| `pset_SingleParticle_{PosEnd,NegEnd}_FlatPt_2To120GeV.py` | Single particle; select its PDG ID with `pdgId` |
| `pset_HSCP_Stau_{PosEnd,NegEnd}_M500GeV_FlatPt_5To500GeV.py` | Stable stau toy gun; `mass` in GeV |
| `pset_LLPTo4Mu_FlatMass.py` | Two-body LLP toy gun; mass and lifetime scans |
| `pset_LLPTo4Mu_MH125GeV_MLLP50GeV_CTau500mm.py` | Fixed 125 GeV parent, 50 GeV LLP, c-tau 500 mm |

The presets generate 2,000 events by default. The single-muon flat-pT samples
cover 2–120 GeV and 1.2 < |eta| < 2.4. The default is a negative muon (PDG 13).
`PosEnd` and `NegEnd` specify the endcap.

In both workflows, `pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py` uses PU 200
and the [CERN EOS input list](RPCTools/Simulations/data/pileup_AVE_200_BX_25ns.txt).
To use a local list, set `RPC_PILEUP_INPUT` to its absolute path.
For PU 0, set `pileup='NoPileUp'` in the preset. The other presets use PU 0.
See [pileup configuration](RPCTools/Simulations/doc/pileup.md) for details.

The D128 workflows use the updated RE3/1 and RE4/1 readout geometry from
[Jongwon Shin's v7 XML](https://github.com/eigen1907/cmssw/commit/d0caf391bd5e050f98feaa6f02604006f0495614).
Set `rpcGeometry=v6` to use the original CMSSW_20_1_0_pre5 RPC geometry.
The selected XML is recorded in `configuration.json`.

Parameters can be overridden:

```bash
cmsRun RPCTools/Simulations/RPCtest/phase2/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py maxEvents=10 pdgId=-13
```

`pdgId=-13` selects mu+. Other options: `minPt`, `maxPt`, `jobIndex`, `seedBase`, `outdir` and `digitization`. Use different job indices for independent jobs in the same campaign.

The RPC workflow runs generation, Geant4, RPC/iRPC digitization, RecHit reconstruction and TP emulation. The EMTF workflow adds CSC/GEM digitization, the required CSC/GEM/GE0 trigger inputs, and EMTF tracking. The 48-input NN remains disabled.

LLP options are `minMassH`, `maxMassH`, `minMassLLP`, `maxMassLLP` in GeV, and `minCTau`, `maxCTau` in mm. The flat-mass preset retains the original gun ranges (parent 20–1000 GeV; LLP 10 GeV up to half the parent mass; c-tau 10–5000 mm). For LLP samples, eta and pT cuts apply to the parent, not to each daughter.

## Plot EMTF efficiency

After `cmsenv`, generate one sample, run EMTF track finding with two input modes,
and plot the efficiencies from the paired tracks.

### 1. Generate the sample

Use an `RPCtest` preset with `prepareEMTF=true`. This runs muon digitization and
saves the RPC/iRPC, CSC, GEM and GE0 trigger inputs and generator truth in
`events.root`. The job stops before EMTF tracking.

```bash
simdir="$CMSSW_BASE/src/RPCTools/Simulations"
testdir="$simdir/EMTFtest/phase2"
mkdir -p "$CMSSW_BASE/output"
run=$(mktemp -d "$CMSSW_BASE/output/emtf_efficiency_XXXXXX")
cmsRun "$simdir/RPCtest/phase2/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py" \
  prepareEMTF=true outdir="$run/sample"
```

### 2. Run EMTF track finding

Choose two distinct modes in `EMTF_Track_finding.py` or on the command line with
`rpcInputA` and `rpcInputB`. Both modes use the same events, non-RPC inputs
and 40-input EMTF model. Use the same `rpcGeometry` version as the input sample.
For older D128/v6 samples, pass `rpcGeometry=v6`.

EMTF reads RPC and iRPC firmware TPs only. Offline RecHits remain available for validation.
The supplied EMTF workflows enable `RPCFirmwareEnabled`. In custom workflows, leaving it
off excludes both RPC types, even with `RPCEnabled=True`.

| Mode | RPC inputs to EMTF |
| --- | --- |
| `all` | RPC and iRPC from `simRpcTriggerPrimitiveDigisForEMTF` |
| `rpc` | Ordinary RPC only |
| `irpc` | iRPC only |
| `none` | Neither RPC input |

```bash
cmsRun "$testdir/EMTF_Track_finding.py" \
  inputFiles="file:$run/sample/events.root" outputFile="$run/paired_emtf.root" \
  rpcInputA=all rpcInputB=rpc
```

For `all`, use a DIGI file with the merged `simRpcTriggerPrimitiveDigisForEMTF`
product. For older files, regenerate the merged TPs from the native Digis.

Use `all` vs. `rpc` for the effect of adding iRPC, `all` vs. `irpc` for
ordinary RPC, or `all` vs. `none` for both together. Reuse the same
`events.root` and choose a new output filename for each comparison. Existing
`EMTFtest` samples with saved trigger inputs also work in this step.

### 3. Calculate and plot efficiency

Set `EMTFANALYSIS` to the path of your EMTFAnalysis checkout containing
`src/emtf`. The launcher reads the two configurations from `paired_emtf.root`
and uses the original efficiency selection and ROOT plotting code. See the
[analysis setup](RPCTools/Simulations/EMTFtest/phase2/README.md) for the tested
revision and dependencies.

```bash
export EMTFANALYSIS=/path/to/EMTFAnalysis
bash "$testdir/run_check_emu.sh" "$EMTFANALYSIS" "$run/efficiency" \
  --replay "$run/paired_emtf.root"
```

For a paired EDM from an earlier `compareIRPC=true` run, pass its
`events.root` as a positional argument to the launcher. Use a new output
directory when replotting.

For the default `all` vs. `rpc` comparison:

| Output under `$run/efficiency` | Contents |
| --- | --- |
| `with_irpc_inclusive/pt_eff_vs_eta_st2.pdf` | RPC + iRPC |
| `without_irpc_inclusive/pt_eff_vs_eta_st2.pdf` | Ordinary RPC only |
| `summary.json` | Ordered modes, pass counts and A minus B in percentage points, including the 1.8–2.4 interval |
| `efficiencies.root` | Binned ROOT efficiency objects |

Both figures are also written as PNG. Other pairs use their mode names
for the output folders, for example `irpc_inclusive` and `none_inclusive`.
In each generated station-2
`abs(eta)` bin, the inclusive denominator counts all generated muons in the
sample. The numerator counts events with at least one valid prompt BX 0 EMTF
candidate in the same endcap that passes the trigger cuts. The six curves
use L1 candidate pT thresholds of 6, 10, 20, 22, 30 and 40 GeV. The
denominator is shared across the six inclusive curves.

The inclusive curves show the trigger pass fraction for the chosen generator
spectrum. The launcher also writes a `*_plateau` directory for each mode.
For a threshold T, those plots select generated muons
with pT >= T + 4 GeV in both modes, so the paired comparison uses the same
above-threshold sample.

## Output

For both RPC and iRPC, `performance/tp` records inclusive `first` and `last`
strip numbers. The TP encodes `size = last - first + 1` and
`x_code = first + last - 1`. RPC uses codes 1–63 and iRPC uses 1–191
across all 96 strips. Zero is invalid. The center is `(x_code + 1) / 2.0`,
so odd codes mark strips and even codes mark gaps. For example, iRPC
code 96 marks the gap between strips 48 and 49.

For iRPC, the 5-bit Y code is `first_segment + last_segment + 1` with
zero-based segment indices. Odd codes 1–31 mark the 16 segment centers
and even codes 2–30 mark the gaps. Code 16 gives local y = 0.
RPC keeps its roll codes 0–4.

The producers still write RPCFirmwareClusterCollection. At the EMTF input,
TriggerPrimitive copies the strip range, X/Y codes, time code and original
BX into RPCData. GeometryTranslator::getGlobalPoint(tp) projects the codes
into global coordinates. The EMTF BX shift affects routing only.

EMTF recovers both endpoints from `x_code` and `size`. Strip 4 in roll 1
and strips 4 and 5 in roll 2 give `size = 2`, `x_code = 8` and
`stripLo = 4`, `stripHi = 5`. The roll information is in `y_code`.
The converter sets `EMTFHit::quality()` to `floor(3 * size / 2)` for RPC
and `size` for iRPC. The separate segment inputs `emtfQual1` and
`emtfQual2` are zero for both.

Regenerate older TPs from native Digis before running EMTF. The collector
rejects obsolete formats, including iRPC words with zero-based Y codes.

The iRPC TP encoder assigns each BX over a centered 25 ns interval and keeps
the 0.625 ns time bins. In iRPC EMTF hits, `emtfTime` and `subbx` store
`(coarse << 2) | fine` (0–39). Code 20 is the BX center.
Renumbering position codes leaves the time fields and decoded times unchanged.

Ordinary RPC Digis use the same BX boundaries and
store the lower edge of each 1.5625 ns bin as a signed tick from -8 to 7.
The iRPC digitizer reads SimLinks from the buffer filled for the current roll.

Both workflows write RPC performance trees. EMTF workflows also write `emtfPerformance/events`, `emtfPerformance/tracks` and `emtfPerformance/particles` into `performance.root`; track/gen truth matching is not applied. `features_raw` stores the saved raw EMTF features, not a finalized training tensor.

The output directory is printed at startup and defaults to `$CMSSW_BASE/output/<sample>_<timestamp>/`.

| File | Contents |
| --- | --- |
| `events.root` | EDM events containing simulation, native Digi, RecHit and TP products |
| `performance.root` | Performance trees under `performance/`: events, primaries, truth, digi, links, rechit, tp and calibration |
| `configuration.json` | Sample settings, GlobalTag and random seeds |
| `resolved_cfg.py` | Resolved CMSSW configuration |
