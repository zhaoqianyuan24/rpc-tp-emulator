"""Configure RPC inputs for simulation and EMTF without running reconstruction.
CMSSW workflows supply a process and native Digis. Merge only current-process TP products.
Return the same process or propagate configuration errors. Do not substitute RecHits.
"""
import FWCore.ParameterSet.Config as cms


def add_rpc_trigger_primitives(process):
    """Share one merged product between the validation path and the EMTF task.

    A caller-owned cms.Process supplies both native Digi collections at run time.
    Return it with the two producers and the merger attached, without scheduling them.
    Keep an existing merger on repeated calls. Propagate framework configuration errors.
    """
    if not hasattr(process, 'RPCTPproducer'):
        process.load('L1Trigger.RPCTriggerPrimitives.RPCTPproducer_cfi')
    if not hasattr(process, 'iRPCTPproducer'):
        process.load('L1Trigger.RPCTriggerPrimitives.iRPCTPproducer_cfi')
    if hasattr(process, 'simRpcTriggerPrimitiveDigisForEMTF'):
        return process
    # Preserve existing combined-producer settings when upgrading a configuration.
    previous = getattr(process, 'rpcFirmwareClusterProducer', None)
    if previous is not None and previous.type_() == 'RPCFirmwareClusterProducer':
        for producer in (process.RPCTPproducer, process.iRPCTPproducer):
            for name, value in previous.parameters_().items():
                setattr(producer, name, value)
    process.simRpcTriggerPrimitiveDigisForEMTF = cms.EDProducer(
        'RPCTPCollectionMerger',
        Inputs=cms.VInputTag(
            cms.InputTag('RPCTPproducer', '', process.name_()),
            cms.InputTag('iRPCTPproducer', '', process.name_()),
        ),
    )
    return process


def customise_rpc_firmware(process):
    """Attach the TP task once to a scheduled process so EMTF uses this job's products.

    The caller owns the process and schedule. Return the modified process with
    firmware input enabled. Missing EMTF or schedule raises RuntimeError.
    Call after loading the EMTF producer. Framework configuration errors propagate.
    """
    if not hasattr(process, 'simEmtfDigisPhase2'):
        raise RuntimeError('Load simEmtfDigisPhase2 before enabling RPC firmware emulation')
    if process.schedule is None:
        raise RuntimeError('Create process.schedule before enabling RPC firmware emulation')
    add_rpc_trigger_primitives(process)
    if not hasattr(process, 'rpcFirmwareEmulationTask'):
        process.rpcFirmwareEmulationTask = cms.Task(
            process.RPCTPproducer, process.iRPCTPproducer, process.simRpcTriggerPrimitiveDigisForEMTF
        )
    process.schedule.associate(process.rpcFirmwareEmulationTask)
    process.simEmtfDigisPhase2.RPCFirmwareEnabled = cms.untracked.bool(True)
    process.simEmtfDigisPhase2.RPCFirmwareInput = cms.untracked.InputTag(
        'simRpcTriggerPrimitiveDigisForEMTF', '', process.name_()
    )
    return process
