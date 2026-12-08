"""Attach the Phase-2 endcap muon trigger chain and the existing 40-input models."""
import FWCore.ParameterSet.Config as cms


def add_emtf(process, *, rpc_input='all', compare_irpc=False):
    """Schedule EMTF on the caller-owned process after shared TP production.

    The caller supplies the simulation paths and output module. A paired
    run requires the full input for the nominal producer. Invalid selections
    raise ValueError and framework setup errors propagate.
    """
    if rpc_input not in ('all', 'rpc', 'irpc', 'none'):
        raise ValueError('rpcInput must be all, rpc, irpc, or none')
    if compare_irpc and rpc_input != 'all':
        raise ValueError('compareIRPC requires rpcInput=all')
    process.load('CalibMuon.CSCCalibration.CSCL1TPLookupTableEP_cff')
    process.load('L1Trigger.L1TMuonEndCapPhase2.simCscTriggerPrimitiveDigisForEMTF_cfi')
    process.load('L1Trigger.L1TGEM.simGEMDigis_cff')
    process.load('L1Trigger.L1TGEM.me0TriggerDigis_cff')
    process.load('L1Trigger.L1TMuonEndCapPhase2.simEmtfDigisPhase2_cfi')
    process.simEmtfDigisPhase2.Verbosity = cms.untracked.int32(0)
    process.simEmtfDigisPhase2.RPCNNTimeEnabled = cms.bool(False)
    process.emtfPerformance = cms.EDAnalyzer('RPCToolsEMTFPerformanceNtuple',
        tracks=cms.InputTag('simEmtfDigisPhase2'),
        particles=cms.InputTag('genParticles'))
    process.emtfInputTask = cms.Task(
        process.simCscTriggerPrimitiveDigisForEMTF,
        process.simMuonGEMPadTask, process.me0TriggerAllDigiTask)
    process.emtf_step = cms.Path(
        process.simEmtfDigisPhase2 + process.emtfPerformance, process.emtfInputTask)
    process.schedule.insert(len(process.schedule)-2, process.emtf_step)
    from L1Trigger.L1TMuonEndCapPhase2.customiseRPCFirmware import customise_rpc_firmware
    customise_rpc_firmware(process)
    emtf = process.simEmtfDigisPhase2
    input_tags = {
        'rpc': cms.untracked.InputTag('RPCTPproducer', '', process.name_()),
        'irpc': cms.untracked.InputTag('iRPCTPproducer', '', process.name_()),
    }
    if rpc_input in input_tags:
        emtf.RPCFirmwareInput = input_tags[rpc_input]
    if rpc_input == 'none':
        emtf.RPCEnabled = cms.bool(False)
    if compare_irpc:
        process.emtfWithoutIRPC = emtf.clone(RPCFirmwareInput=input_tags['rpc'])
        process.emtf_step += process.emtfWithoutIRPC
        process.FEVTDEBUGoutput.outputCommands.append('keep *_emtfWithoutIRPC_*_*')
    process.FEVTDEBUGoutput.outputCommands.extend([
        'keep *_simEmtfDigisPhase2_*_*',
        'keep *_simCscTriggerPrimitiveDigisForEMTF_*_*',
        'keep *_simMuonGEMPadDigiClusters_*_*',
        'keep *_ge0TriggerConvertedPseudoDigis_*_*',
        'keep *_me0TriggerConvertedPseudoDigis_*_*',
        'keep *_simMuonCSCDigis_*_*',
        'keep *_simMuonGEMDigis_*_*'])
