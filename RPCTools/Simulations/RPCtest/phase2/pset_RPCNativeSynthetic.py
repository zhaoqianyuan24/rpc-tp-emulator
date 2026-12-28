import FWCore.ParameterSet.Config as cms
from Configuration.Eras.Era_Phase2C26I13M9_cff import Phase2C26I13M9
from RPCTools.Simulations.rpcGeometry import set_rpc_geometry
process=cms.Process('SYNTHETIC',Phase2C26I13M9)
process.load('Configuration.StandardSequences.Services_cff')
process.load('FWCore.MessageService.MessageLogger_cfi')
process.load('Configuration.Geometry.GeometryExtendedRun4D128Reco_cff')
set_rpc_geometry(process)
process.CSCGeometryESModule.applyAlignment=False
process.DTGeometryESModule.applyAlignment=False
process.source=cms.Source('EmptySource')
process.maxEvents=cms.untracked.PSet(input=cms.untracked.int32(2))
process.native=cms.EDProducer('RPCFirmwareSyntheticDigis')
process.load('L1Trigger.RPCTriggerPrimitives.RPCTPproducer_cfi')
process.load('L1Trigger.RPCTriggerPrimitives.iRPCTPproducer_cfi')
for m in (process.RPCTPproducer,process.iRPCTPproducer):
 m.rpcInput=cms.InputTag('native','RPC')
 m.irpcInput=cms.InputTag('native')
process.p=cms.Path(process.native+process.RPCTPproducer+process.iRPCTPproducer)
