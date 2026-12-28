# CMSSW paths import this producer configuration for one-based native Digis.
# Timing is in ns and speed in units of c. The producer validates limits and reports errors.
# Keep detector selection upstream of EMTF. Do not split iRPC rolls at strip 48.
import FWCore.ParameterSet.Config as cms

rpcFirmwareClusterProducer = cms.EDProducer(
    "RPCFirmwareClusterProducer",
    rpcInput=cms.InputTag("simMuonRPCDigisPhase2"),
    irpcInput=cms.InputTag("simMuonIRPCDigis"),
    HRAtPositiveYEnd=cms.untracked.bool(True),
    # Keep the adapter and clustering propagation speeds consistent.
    signalPropagationSpeed=cms.double(0.572),
    # Interim software clustering settings, pending hardware LUT/algorithm validation.
    irpcTimeWindowNs=cms.double(3.0),
    irpcMaxYSegmentSpan=cms.uint32(1),
    # Limit the full roll only after assigning the cluster BX.
    irpcMaxClustersPerRollBX=cms.uint32(4),
)
