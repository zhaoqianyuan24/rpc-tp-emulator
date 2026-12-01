import FWCore.ParameterSet.Config as cms


def customise_rpc_firmware(process):
    """Enable native RPC/iRPC digis -> firmware clusters -> EMTF.

    Call after the EMTF module and the schedule have been created. Both Phase-2
    digi collections and RPC geometry must be available in the input or process.
    This is opt-in while the emulator and the hardware LUT are being validated.
    """
    if not hasattr(process, 'simEmtfDigisPhase2'):
        raise RuntimeError('Load simEmtfDigisPhase2 before enabling RPC firmware emulation')
    if process.schedule is None:
        raise RuntimeError('Create process.schedule before enabling RPC firmware emulation')
    if not hasattr(process, 'RPCTPproducer'):
        process.load('L1Trigger.RPCTriggerPrimitives.RPCTPproducer_cfi')
    if not hasattr(process, 'iRPCTPproducer'):
        process.load('L1Trigger.RPCTriggerPrimitives.iRPCTPproducer_cfi')
    # Preserve existing combined-producer settings when upgrading a configuration.
    previous = getattr(process, 'rpcFirmwareClusterProducer', None)
    if previous is not None and previous.type_() == 'RPCFirmwareClusterProducer':
        for producer in (process.RPCTPproducer, process.iRPCTPproducer):
            for name, value in previous.parameters_().items():
                setattr(producer, name, value)
    # Keep the historical combined product label for existing EMTF consumers.
    process.rpcFirmwareClusterProducer = cms.EDProducer(
        'RPCTPCollectionMerger',
        Inputs=cms.VInputTag(
            cms.InputTag('RPCTPproducer', '', process.name_()),
            cms.InputTag('iRPCTPproducer', '', process.name_()),
        ),
    )
    process.rpcFirmwareEmulationTask = cms.Task(
        process.RPCTPproducer, process.iRPCTPproducer, process.rpcFirmwareClusterProducer
    )
    process.schedule.associate(process.rpcFirmwareEmulationTask)
    process.simEmtfDigisPhase2.RPCFirmwareEnabled = cms.untracked.bool(True)
    # Resolve the new product in this process even if an older TP is in the input file.
    process.simEmtfDigisPhase2.RPCFirmwareInput = cms.untracked.InputTag(
        'rpcFirmwareClusterProducer', '', process.name_()
    )
    return process
