"""Direct functional check of the pileup layer added to RPCTools/Simulations.

Exercises the contract of pileup.configure_pileup / attach_pileup_summary by
building real processes, without running Geant4:
  1. default scenario attaches 200 interactions, BX -3..3, 25 ns, 47 files,
     and leaves mix.digitizers alone (the workflow empties them separately)
  2. pileup='NoPileUp' is a no-op
  3. an unknown scenario raises ValueError
  4. RPC_PILEUP_INPUT overrides the file list (file: prefix required)
  5. attach_pileup_summary puts addPileupInfo on the digitisation path once,
     keeps its product, and is idempotent
  6. describe() reports what the process actually holds
  7. no leak: building a pileup process must not mutate the cached cfi modules,
     so a later process in the same session starts clean
"""
import os
import sys

import FWCore.ParameterSet.Config as cms

ok = True


def chk(cond, msg, detail=""):
    global ok
    print(("  OK   " if cond else "  FAIL ") + msg + (("  <<< " + detail) if not cond else ""))
    ok = ok and cond


def base_process(empty_digitizers=True):
    """Mimic base_config + the workflow's MODE block, minus Geant4.

    simulationWorkflow empties mix.digitizers before pileup is attached, so the
    default here does the same; pass False to see configure_pileup is agnostic.
    """
    p = cms.Process("TEST")
    p.load("SimGeneral.MixingModule.mixNoPU_cfi")
    p.load("Configuration.EventContent.EventContent_cff")
    p.load("Configuration.StandardSequences.Digi_cff")
    if empty_digitizers:
        p.mix.digitizers = cms.PSet()
    p.digitisation_step = cms.Path(cms.Task())
    p.FEVTDEBUGoutput = cms.OutputModule(
        "PoolOutputModule",
        fileName=cms.untracked.string("file:x.root"),
        outputCommands=cms.untracked.vstring("drop *"))
    p.FEVTDEBUGoutput_step = cms.EndPath(p.FEVTDEBUGoutput)
    return p


from RPCTools.Simulations import pileup

print("1) default scenario (AVE_200_BX_25ns)")
p = pileup.configure_pileup(base_process())
chk(p.mix.input.nbPileupEvents.averageNumber.value() == 200.0,
    "averageNumber == 200", str(p.mix.input.nbPileupEvents.averageNumber.value()))
chk(p.mix.input.type.value() == "poisson", "type == poisson", p.mix.input.type.value())
chk((p.mix.minBunch.value(), p.mix.maxBunch.value()) == (-3, 3), "BX window == -3..3",
    "%s..%s" % (p.mix.minBunch.value(), p.mix.maxBunch.value()))
chk(p.mix.bunchspace.value() == 25, "bunchspace == 25 ns", str(p.mix.bunchspace.value()))
chk(len(p.mix.input.fileNames) == 47, "47 input files", str(len(p.mix.input.fileNames)))
chk(p.mix.input.sequential.value() is False, "sequential == False (random reuse)",
    str(p.mix.input.sequential.value()))
chk(p.mix.digitizers.parameterNames_() == [],
    "mix.digitizers still empty (configure_pileup does not touch it)",
    str(list(p.mix.digitizers.parameterNames_())[:3]))

print("2) pileup='NoPileUp' is a no-op")
p2 = pileup.configure_pileup(base_process(), "NoPileUp")
chk(not hasattr(p2.mix, "input"), "process.mix has no input source")
chk(pileup.describe(p2) == {"pileup": "NoPileUp"}, "describe reports NoPileUp",
    str(pileup.describe(p2)))

print("3) unknown scenario rejected")
try:
    pileup.configure_pileup(base_process(), "AVE_999_BX_25ns")
    chk(False, "ValueError raised for unknown scenario")
except ValueError as e:
    chk("AVE_999_BX_25ns" in str(e), "ValueError names the bad scenario")

print("4) RPC_PILEUP_INPUT overrides the list")
tmp = "/tmp/pu_override_test.txt"
with open(tmp, "w") as fh:
    fh.write("# comment line\n")
    fh.write("file:/store/mc/Fake/MinBias/GEN-SIM/a.root\n")
    fh.write("file:/store/mc/Fake/MinBias/GEN-SIM/b.root\n")
os.environ[pileup.ENV_OVERRIDE] = tmp
try:
    p4 = pileup.configure_pileup(base_process())
    chk(len(p4.mix.input.fileNames) == 2, "env override used (2 files)",
        str(len(p4.mix.input.fileNames)))
    chk(p4.mix.input.fileNames[0].startswith("file:"), "file: prefix preserved")
finally:
    del os.environ[pileup.ENV_OVERRIDE]

print("5) attach_pileup_summary")
p5 = pileup.configure_pileup(base_process())
pileup.attach_pileup_summary(p5)
names = list(p5.digitisation_step.moduleNames())
chk(names.count("addPileupInfo") == 1, "addPileupInfo on digitisation_step exactly once",
    str(names.count("addPileupInfo")))
chk("keep *_addPileupInfo_*_*" in p5.FEVTDEBUGoutput.outputCommands,
    "PileupSummaryInfo kept in output")
chk(p5.addPileupInfo.isPreMixed.value() is False, "isPreMixed == False")
chk(p5.addPileupInfo.PileupMixingLabel.value() == "mix", "PileupMixingLabel == mix",
    str(p5.addPileupInfo.PileupMixingLabel.value()))
pileup.attach_pileup_summary(p5)
chk(list(p5.digitisation_step.moduleNames()).count("addPileupInfo") == 1,
    "second call does not duplicate the module")
chk(list(p5.FEVTDEBUGoutput.outputCommands).count("keep *_addPileupInfo_*_*") == 1,
    "second call does not duplicate the keep rule")

print("6) describe()")
d = pileup.describe(p5)
chk(d == {"pileup": "enabled", "average_number": 200.0, "type": "poisson",
          "bunchspace_ns": 25, "min_bunch": -3, "max_bunch": 3, "input_files": 47},
    "describe matches the attached configuration", str(d))

print("7) no leak into the cached cfi modules")
import SimGeneral.MixingModule.mixNoPU_cfi as _mnp
chk(not hasattr(_mnp.mix, "input"),
    "module-level mixNoPU_cfi.mix still has no input source")
p7 = base_process()
chk(not hasattr(p7.mix, "input"), "a later process starts without pileup")
chk(pileup.describe(p7) == {"pileup": "NoPileUp"}, "later process describes as NoPileUp")
# addPileupInfo must be per-process too, otherwise a second process would share
# one EDProducer object with the first.
p8 = pileup.configure_pileup(base_process())
pileup.attach_pileup_summary(p8)
chk(p8.addPileupInfo is not p5.addPileupInfo,
    "addPileupInfo is not shared between processes")

print("8) bad input list is rejected")
bad = "/tmp/pu_bad_test.txt"
with open(bad, "w") as fh:
    fh.write("/store/mc/NoPrefix/GEN-SIM/a.root\n")
try:
    pileup.read_file_list(bad)
    chk(False, "missing file: prefix rejected")
except RuntimeError as e:
    chk("file:" in str(e), "missing file: prefix rejected")

print()
print("RESULT:", "PASS" if ok else "FAIL")
sys.exit(0 if ok else 1)