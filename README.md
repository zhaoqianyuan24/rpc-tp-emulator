# RPC/iRPC TP Emulator

CMSSW packages for RPC/iRPC digitization, offline RecHit reconstruction and TP emulation.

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

Braces in the table abbreviate two separate files. Each entry defaults to 2,000 events and no pileup. These HSCP/LLP configurations are toy generators for detector studies, not full production models.

Single-muon defaults: 2,000 single mu- events (PDG 13), flat pT from 2 to 120 GeV, 1.2 < |eta| < 2.4, no pileup, D128 geometry. `PosEnd` and `NegEnd` specify the endcap, not the particle charge.

Parameters can be overridden:

```bash
cmsRun RPCTools/Simulations/RPCtest/phase2/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py maxEvents=10 pdgId=-13
```

`pdgId=-13` selects mu+. Other options: `minPt`, `maxPt`, `jobIndex`, `seedBase`, `outdir` and `digitization`. Use different job indices for independent jobs in the same campaign.

The RPC workflow runs generation, Geant4, RPC/iRPC digitization, RecHit reconstruction and TP emulation. The EMTF workflow adds CSC/GEM digitization, the required CSC/GEM/GE0 trigger inputs, and EMTF tracking. The 48-input NN remains disabled.

LLP options are `minMassH`, `maxMassH`, `minMassLLP`, `maxMassLLP` in GeV, and `minCTau`, `maxCTau` in mm. The flat-mass preset retains the original gun ranges (parent 20–1000 GeV; LLP 10 GeV up to half the parent mass; c-tau 10–5000 mm). For LLP samples, eta and pT cuts apply to the parent, not to each daughter.

## Select RPC inputs to EMTF

The iRPC TP encoder assigns each BX over a centered 25 ns interval and keeps
the 0.625 ns time bins. The EMTF collector also accepts archived iRPC TPs
with the previous BX convention.
The iRPC digitizer reads SimLinks from the buffer filled for the current roll.

Set `rpcInput` on an `EMTFtest` configuration. Both RPC and iRPC Digi and TP
products are available in every mode.

| `rpcInput` | EMTF input |
| --- | --- |
| `all` (default) | RPC and iRPC |
| `rpc` | Ordinary RPC only |
| `irpc` | iRPC only |
| `none` | Neither RPC input |

```bash
cmsRun "$CMSSW_BASE/src/RPCTools/Simulations/EMTFtest/phase2/pset_SingleMuon_PosEnd_FlatPt_2To120GeV.py" rpcInput=irpc
```

To set the default for a preset, add `"rpcInput": "irpc"` to its `defaults`
dictionary. A command-line value takes precedence. Run `cmsRun` again after
changing a Python parameter.

With `rpcInput=all`, add `compareIRPC=true` to save candidates with and without
iRPC in the same `events.root`. See the [efficiency workflow](RPCTools/Simulations/EMTFtest/phase2/README.md)
for sample and plotting commands.

## Output

Both workflows write RPC performance trees. EMTF workflows also write `emtfPerformance/events`, `emtfPerformance/tracks` and `emtfPerformance/particles` into `performance.root`; track/gen truth matching is not applied. `features_raw` stores the saved raw EMTF features, not a finalized training tensor.

The output directory is printed at startup and defaults to `$CMSSW_BASE/output/<sample>_<timestamp>/`.

| File | Contents |
| --- | --- |
| `events.root` | EDM events containing simulation, native Digi, RecHit and TP products |
| `performance.root` | Performance trees under `performance/`: events, primaries, truth, digi, links, rechit, tp and calibration |
| `configuration.json` | Sample settings, GlobalTag and random seeds |
| `resolved_cfg.py` | Resolved CMSSW configuration |




