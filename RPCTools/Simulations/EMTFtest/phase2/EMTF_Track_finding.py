"""Run Phase-2 EMTF track finding with two RPC input modes on the same events.

This configuration reads the existing DIGI TPs and generator truth. The two
producers share the CSC/GEM/ME0/GE0 settings and the 40-input models. The
IRPCAB producer labels record the ordered modes for the efficiency analyzer.
Choose a new output file outside CMSSW src. Invalid options raise ValueError
and framework errors propagate from cmsRun.
"""
import os
from pathlib import Path

import FWCore.ParameterSet.Config as cms
from Configuration.AlCa.GlobalTag import GlobalTag
from Configuration.Eras.Era_Phase2C26I13M9_cff import Phase2C26I13M9
from Configuration.Eras.Modifier_phase2_rpc_devel_cff import phase2_rpc_devel
from FWCore.ParameterSet.VarParsing import VarParsing
from RPCTools.Simulations.emtfWorkflow import RPC_INPUT_TAGS, set_rpc_input
from RPCTools.Simulations.rpcGeometry import DEFAULT_RPC_GEOMETRY, set_rpc_geometry

options = VarParsing()
options.register("maxEvents", -1, VarParsing.multiplicity.singleton,
                 VarParsing.varType.int, "Number of events to process (-1 for all)")
options.register("inputFiles", [], VarParsing.multiplicity.list,
                 VarParsing.varType.string, "EDM input files containing EMTF trigger primitives")
# Use a plain string so VarParsing preserves the exact requested output name.
options.register("outputFile", "paired_emtf.root", VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "Paired EMTF EDM output file name")
# all: RPC and iRPC, rpc: RPC only, irpc: iRPC only, none: neither.
options.register("rpcInputA", "all", VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "RPC input mode for EMTF A")
options.register("rpcInputB", "rpc", VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "RPC input mode for EMTF B")
options.register("rpcGeometry", DEFAULT_RPC_GEOMETRY, VarParsing.multiplicity.singleton,
                 VarParsing.varType.string, "D128 RPC XML version used to generate the input EDM (v6 or v7)")
options.parseArguments()
modes = (options.rpcInputA, options.rpcInputB)
if any(mode not in RPC_INPUT_TAGS for mode in modes):
    raise ValueError("rpcInputA and rpcInputB must each be all, rpc, irpc, or none")
if options.rpcInputA == options.rpcInputB:
    raise ValueError("Choose distinct rpcInputA and rpcInputB modes")
if not options.inputFiles:
    raise ValueError("Supply events.root with EMTF trigger primitives through inputFiles")
output = Path(options.outputFile.removeprefix("file:")).resolve()
source_tree = (Path(os.environ["CMSSW_BASE"]) / "src").resolve()
if output.exists() or output == source_tree or source_tree in output.parents:
    raise ValueError(f"Choose a new output file outside CMSSW src: {output}")

process = cms.Process("IRPCAB", Phase2C26I13M9, phase2_rpc_devel)
for fragment in (
    "Configuration.StandardSequences.Services_cff",
    "FWCore.MessageService.MessageLogger_cfi",
    "Configuration.Geometry.GeometryExtendedRun4D128Reco_cff",
    "Configuration.Geometry.GeometryExtendedRun4D128_cff",
    "Configuration.StandardSequences.MagneticField_cff",
    "Configuration.StandardSequences.FrontierConditions_GlobalTag_cff",
    "CalibMuon.CSCCalibration.CSCL1TPLookupTableEP_cff",
    "L1Trigger.L1TMuonEndCapPhase2.simEmtfDigisPhase2_cfi",
):
    process.load(fragment)

set_rpc_geometry(process, options.rpcGeometry)

process.GlobalTag = GlobalTag(process.GlobalTag, "auto:phase2_realistic_T35", "")
process.source = cms.Source(
    "PoolSource",
    fileNames=cms.untracked.vstring(*options.inputFiles),
    inputCommands=cms.untracked.vstring(
        "drop *",
        "keep *_genParticles_*_DIGI",
        *(f"keep *_{tag}_*_DIGI" for tag in RPC_INPUT_TAGS.values() if tag),
        "keep *_simCscTriggerPrimitiveDigisForEMTF_MPCSORTED_DIGI",
        "keep *_simMuonGEMPadDigiClusters_*_DIGI",
        "keep *_me0TriggerConvertedPseudoDigis_*_DIGI",
        "keep *_ge0TriggerConvertedPseudoDigis_*_DIGI",
    ),
    dropDescendantsOfDroppedBranches=cms.untracked.bool(False),
)
process.maxEvents = cms.untracked.PSet(input=cms.untracked.int32(options.maxEvents))
process.options.numberOfThreads = 1
process.options.numberOfStreams = 1
process.options.accelerators = cms.untracked.vstring("cpu")
process.MessageLogger.cerr.FwkReport.reportEvery = 100

emtf = process.simEmtfDigisPhase2.clone(
    Verbosity=cms.untracked.int32(0),
    CSCInput=cms.InputTag("simCscTriggerPrimitiveDigisForEMTF", "MPCSORTED", "DIGI"),
    GEMInput=cms.InputTag("simMuonGEMPadDigiClusters", "", "DIGI"),
    ME0Input=cms.InputTag("me0TriggerConvertedPseudoDigis", "", "DIGI"),
    GE0Input=cms.InputTag("ge0TriggerConvertedPseudoDigis", "", "DIGI"),
    RPCFirmwareEnabled=cms.untracked.bool(True),
    RPCNNTimeEnabled=cms.bool(False),
)
labels = tuple(f"emtf{side}{mode.title()}" for side, mode in zip("AB", modes))
for label, mode in zip(labels, modes):
    producer = emtf.clone()
    set_rpc_input(producer, mode, "DIGI")
    setattr(process, label, producer)
process.paired = cms.Path(getattr(process, labels[0]) + getattr(process, labels[1]))
process.edm = cms.OutputModule(
    "PoolOutputModule",
    fileName=cms.untracked.string(f"file:{output}"),
    outputCommands=cms.untracked.vstring(
        "drop *",
        "keep *_genParticles_*_DIGI",
        *(f"keep *_{label}_*_IRPCAB" for label in labels),
    ),
)
process.write = cms.EndPath(process.edm)
process.schedule = cms.Schedule(process.paired, process.write)
