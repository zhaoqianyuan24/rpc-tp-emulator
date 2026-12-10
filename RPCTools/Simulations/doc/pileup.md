# Phase-2 pileup 200 (AVE_200_BX_25ns)

The single-particle psets in `phase2/` produce **PU200** samples: 200
interactions per bunch crossing in BX −3…+3, i.e. the scenario this release
defines for Phase-2 in `Configuration/StandardSequences/python/Mixing.py:187`
(`BX=25 ns, B=(-3,3), N=200`, Poisson). `base_config.py` starts from
`SimGeneral.MixingModule.mixNoPU_cfi`, so pileup is layered on afterwards.

## Turning it on/off

`make_process` takes a `pileup` argument:

```python
process = make_process('plus', 0, 'RPCtest_...', sample_kind='muon',
                       emtf=False, defaults={}, pileup='AVE_200_BX_25ns')
```

`pileup='NoPileUp'` (or omitting the argument) reproduces the old behaviour.
Supported scenarios: `AVE_200_BX_25ns` (default), `AVE_200_BX_25ns_m6p6`,
`AVE_200_BX_25ns_m12p3`, `AVE_200_BX_50ns`.

## Input files

`data/pileup_AVE_200_BX_25ns.txt` lists the minbias GEN-SIM used as pileup
input (47 files from
`/store/mc/Phase2Fall26GS/MinBias_TuneCP5_14TeV-pythia8/GEN-SIM/200X_mcRun4_realistic_v1-v1`,
21 000 events each). Override the path without editing code:

```bash
export RPC_PILEUP_INPUT=/path/to/another_list.txt
```

Entries must start with `file:`. The list is read when the configuration is
built, and the resolved names are written into `resolved_cfg.py`.

## Two things worth knowing

1. **Pileup events are re-used.** `EmbeddedRootSource` with
   `sequential=False` jumps to a random file when the current one is
   exhausted, so the run never fails for lack of pileup — but once the
   47 files are consumed, the same minbias events are sampled again. The list
   bounds the number of *distinct* pileup events (~987k), not the run length.
2. **`addPileupInfo` is put back on the digitisation path.** `base_config.py`
   carries it inside `pdigiTask`, but the workflow rebuilds
   `digitisation_step` by hand and used to drop it, which left every event
   without an npv record. `pileup.attach_pileup_summary` re-adds the module and
   keeps `PileupSummaryInfo`, so `trueNumInteractions` is readable per event
   (and is 0 for `NoPileUp`).
3. **`Process.load` does not copy.** `process.mix` is the very object held by
   the cached `mixNoPU_cfi` module, so editing it in place would leak the
   pileup settings into any process built later in the same Python session
   (harmless for one `cmsRun`, wrong for scripts that build several configs).
   `configure_pileup` and `attach_pileup_summary` therefore clone `mix` and
   `addPileupInfo` into the process before touching them.
   `scripts/test_pileup_layer.py` asserts this.

## Verification (measured on this area)

| check | result |
| --- | --- |
| 1 event, `AVE_200_BX_25ns` | `trueNumInteractions` = 200.0 in all 7 BX; `pu_NumInteractions` 184–233 |
| 1 event, `NoPileUp` control | 1 entry, BX 0, `trueNumInteractions` = 0.0 |
| digis, PU200 vs NoPileUp | `RPCDigiPhase2` 16 vs 0, `IRPCDigi` 32 vs 4, `RPCTPproducer` 5 vs 0, `iRPCTPproducer` 21 vs 3 |
| 10 events | npv = 200.0 in every event; 2:19 wall, 2.5 GB RSS, `events.root` 0.25 MB |
| `inspect_sample.py` on the 10-event file | `status: PASSED` (279 RPC digis, 390 iRPC, 273 rechits, 220 TPs) |
| `run_sample.py --events N --digitization rpc` | see `run_status.json` in the output directory |

Timing rule of thumb: about **14 s per event** with the default 2 threads, so
2000 events is roughly 7–8 hours of wall time.

## Provenance note

`scripts/common.py::verify()` requires every file listed in
`doc/provenance/*.json` to be unchanged. Enabling pileup necessarily edits
`simulationWorkflow.py` and the two psets, which are listed in
`tool_manifest.json`, so those three digests were re-recorded. The previous and
current sha256 of each are kept in
`doc/provenance/pileup_change_record.json`.