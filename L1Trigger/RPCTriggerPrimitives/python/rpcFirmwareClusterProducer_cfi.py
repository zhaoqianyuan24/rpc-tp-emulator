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
    # Shared by the two 48-strip partitions; applied after BX assignment.
    irpcMaxClustersPerRollBX=cms.uint32(4),
)
