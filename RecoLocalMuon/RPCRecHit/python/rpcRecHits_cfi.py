
import FWCore.ParameterSet.Config as cms

rpcRecHits = cms.EDProducer("RPCRecHitProducer",
    recAlgoConfig = cms.PSet(

    ),
    recAlgo = cms.string('RPCRecHitStandardAlgo'),
    rpcDigiLabel = cms.InputTag('muonRPCDigis'),
    irpcDigiLabel = cms.untracked.InputTag(''),
    rpcPhase2DigiLabel = cms.untracked.InputTag(''),
    irpcSignalPropagationSpeed = cms.untracked.double(0.572),
    # Uncertainty model; keep consistent with the iRPC MC/calibration being used.
    irpcEndpointJitter = cms.double(0.05),
    irpcEndpointWalk = cms.double(0.130),
    irpcIntrinsicTimeResolution = cms.double(0.5),
    irpcHRAtPositiveYEnd = cms.untracked.bool(True),
    maskSource = cms.string('File'),
    maskvecfile = cms.FileInPath('RecoLocalMuon/RPCRecHit/data/RPCMaskVec.dat'),
    deadSource = cms.string('File'),
    deadvecfile = cms.FileInPath('RecoLocalMuon/RPCRecHit/data/RPCDeadVec.dat')
)

#disabling DIGI2RAW,RAW2DIGI chain for Phase2
from Configuration.Eras.Modifier_phase2_muon_cff import phase2_muon
phase2_muon.toModify(rpcRecHits, rpcDigiLabel = 'simMuonRPCDigis')

from Configuration.Eras.Modifier_phase2_rpc_devel_cff import phase2_rpc_devel
phase2_rpc_devel.toModify(
    rpcRecHits,
    rpcPhase2DigiLabel = 'simMuonRPCDigisPhase2',
    irpcDigiLabel = 'simMuonIRPCDigis',
)


# Keep the existing tau-embedding cleaning workflow.
from Configuration.ProcessModifiers.tau_embedding_cleaning_cff import tau_embedding_cleaning
from TauAnalysis.MCEmbeddingTools.Cleaning_RECO_cff import tau_embedding_rpcRecHits_cleaner
tau_embedding_cleaning.toReplaceWith(rpcRecHits, tau_embedding_rpcRecHits_cleaner)
