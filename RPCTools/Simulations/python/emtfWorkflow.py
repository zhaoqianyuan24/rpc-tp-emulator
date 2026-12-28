"""Select existing RPC TP products and schedule Phase-2 EMTF with the 40-input models.
Simulation and tracking presets call these process helpers. The merger combines the two detector products.
Keep input labels consistent with DIGI output. Propagate missing products and invalid modes.
"""
import FWCore.ParameterSet.Config as cms


RPC_INPUT_TAGS = {
    'all': 'simRpcTriggerPrimitiveDigisForEMTF',
    'rpc': 'RPCTPproducer',
    'irpc': 'iRPCTPproducer',
    'none': None,
}


def set_rpc_input(emtf, rpc_input, input_process):
    """Select the RPC TP collection on a caller-owned Phase-2 EMTF producer.

    A source process name resolves the tags even when the same labels occur in
    multiple processes. The other subdetector inputs and NN settings stay in
    the caller's configuration. An unknown mode raises ValueError.
    """
    if rpc_input not in RPC_INPUT_TAGS:
        raise ValueError('RPC input must be all, rpc, irpc, or none')
    label = RPC_INPUT_TAGS[rpc_input]
    emtf.RPCEnabled = cms.bool(label is not None)
    if label is not None:
        emtf.RPCFirmwareInput = cms.untracked.InputTag(label, '', input_process)


def add_emtf_inputs(process):
    """Attach the non-RPC TP producers and output rules to a DIGI process.

    The caller owns the process, its CSC/GEM Digi producers and the output
    module. Associate the resulting task with a path consuming its products.
    RPC TP production and EMTF tracking remain in the caller. CMSSW reports
    configuration and missing-product errors.
    """
    process.load('CalibMuon.CSCCalibration.CSCL1TPLookupTableEP_cff')
    process.load('L1Trigger.L1TMuonEndCapPhase2.simCscTriggerPrimitiveDigisForEMTF_cfi')
    process.load('L1Trigger.L1TGEM.simGEMDigis_cff')
    process.load('L1Trigger.L1TGEM.me0TriggerDigis_cff')
    process.emtfInputTask = cms.Task(
        process.simCscTriggerPrimitiveDigisForEMTF,
        process.simMuonGEMPadTask, process.me0TriggerAllDigiTask)
    process.FEVTDEBUGoutput.outputCommands.extend([
        'keep *_simCscTriggerPrimitiveDigisForEMTF_*_*',
        'keep *_simMuonGEMPadDigiClusters_*_*',
        'keep *_ge0TriggerConvertedPseudoDigis_*_*',
        'keep *_me0TriggerConvertedPseudoDigis_*_*',
    ])


def add_emtf(process, *, rpc_input='all'):
    """Schedule EMTF on the caller-owned process after shared TP production.

    The caller supplies the simulation paths and output module. The input
    mode selects one EMTF producer. Invalid selections raise ValueError
    and framework setup errors propagate.
    """
    add_emtf_inputs(process)
    process.load('L1Trigger.L1TMuonEndCapPhase2.simEmtfDigisPhase2_cfi')
    process.simEmtfDigisPhase2.Verbosity = cms.untracked.int32(0)
    process.simEmtfDigisPhase2.RPCNNTimeEnabled = cms.bool(False)
    process.emtfPerformance = cms.EDAnalyzer('RPCToolsEMTFPerformanceNtuple',
        tracks=cms.InputTag('simEmtfDigisPhase2'),
        particles=cms.InputTag('genParticles'))
    process.emtf_step = cms.Path(
        process.simEmtfDigisPhase2 + process.emtfPerformance, process.emtfInputTask)
    process.schedule.insert(len(process.schedule)-2, process.emtf_step)
    from L1Trigger.L1TMuonEndCapPhase2.customiseRPCFirmware import customise_rpc_firmware
    customise_rpc_firmware(process)
    set_rpc_input(process.simEmtfDigisPhase2, rpc_input, process.name_())
    process.FEVTDEBUGoutput.outputCommands.extend([
        'keep *_simEmtfDigisPhase2_*_*',
        'keep *_simMuonCSCDigis_*_*',
        'keep *_simMuonGEMDigis_*_*'])
