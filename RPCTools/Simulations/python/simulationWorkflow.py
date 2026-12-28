"""Build the DIGI process for the RPCtest and EMTFtest presets.
Use the CMSSW producers for TP formation and keep the split and merged products.
Return the process or propagate setup errors. Leave track comparisons to EMTFtest.
"""

def make_process(default_endcap, default_job_index, sample_name, sample_kind="muon", emtf=False, defaults=None,
                 pileup=None):
    """Create one process and write its configuration outside the source tree.

    Presets supply endcap, job index, sample name and kind, with optional defaults.
    Use a named pileup scenario for mixing or None for signal only.
    The caller owns the returned process. Use a fresh output path on every call.
    Invalid settings raise ValueError. Filesystem and framework errors propagate.
    """
    import json
    import os
    import runpy
    from pathlib import Path
    import FWCore.ParameterSet.Config as cms

    from FWCore.ParameterSet.VarParsing import VarParsing
    from RPCTools.Simulations.rpcGeometry import DEFAULT_RPC_GEOMETRY, set_rpc_geometry
    defaults = defaults or {}
    options = VarParsing('analysis')
    options.setDefault('maxEvents', 2000)
    options.register(
        'outdir',
        '',
        VarParsing.multiplicity.singleton,
        VarParsing.varType.string,
        'Output directory; default is CMSSW_BASE/output/<sample>_<timestamp>')
    options.register(
        'endcap',
        default_endcap,
        VarParsing.multiplicity.singleton,
        VarParsing.varType.string,
        'plus or minus')
    options.register('pdgId', defaults.get('pdgId', 1000015 if sample_kind == 'hscp' else 13), VarParsing.multiplicity.singleton,
                     VarParsing.varType.int, '13 (mu-) or -13 (mu+)')
    options.register(
        'jobIndex',
        default_job_index,
        VarParsing.multiplicity.singleton,
        VarParsing.varType.int,
        'Unique job index')
    options.register('seedBase', 6100000, VarParsing.multiplicity.singleton,
                     VarParsing.varType.int, 'Random-seed campaign base')
    options.register(
        'digitization',
        '',
        VarParsing.multiplicity.singleton,
        VarParsing.varType.string,
        'rpc, muon or full (default: muon when preparing EMTF inputs, rpc otherwise)')
    options.register('prepareEMTF', False, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                     'Save CSC, GEM and GE0/ME0 triggers for a separate EMTF tracking job')
    options.register('minPt', defaults.get('minPt', 2.0), VarParsing.multiplicity.singleton, VarParsing.varType.float, 'Minimum pT [GeV]')
    options.register('maxPt', defaults.get('maxPt', 120.0), VarParsing.multiplicity.singleton, VarParsing.varType.float, 'Maximum pT [GeV]')
    options.register('minEta', defaults.get('minEta', 1.2 if default_endcap == 'plus' else -2.4), VarParsing.multiplicity.singleton, VarParsing.varType.float, 'Minimum generator eta')
    options.register('maxEta', defaults.get('maxEta', 2.4 if default_endcap == 'plus' else -1.2), VarParsing.multiplicity.singleton, VarParsing.varType.float, 'Maximum generator eta')
    options.register('ptSpectrum', defaults.get('ptSpectrum', 'flatPt'), VarParsing.multiplicity.singleton, VarParsing.varType.string, 'flatPt or flatOneOverPt')
    options.register('mass', 500.0, VarParsing.multiplicity.singleton, VarParsing.varType.float, 'Stable stau mass [GeV]')
    for name, value in [('minMassH', 20.0), ('maxMassH', 1000.0), ('minMassLLP', 10.0), ('maxMassLLP', -1.0), ('minCTau', 10.0), ('maxCTau', 5000.0)]:
        options.register(name, defaults.get(name, value), VarParsing.multiplicity.singleton, VarParsing.varType.float, 'LLP toy-gun mass [GeV] or proper decay length [mm]')
    options.register('rpcInput', defaults.get('rpcInput', ''), VarParsing.multiplicity.singleton,
                     VarParsing.varType.string, 'all (RPC + iRPC), rpc (RPC only), irpc (iRPC only), or none (both off)')
    options.register('irpcEnabled', True, VarParsing.multiplicity.singleton, VarParsing.varType.bool,
                     'Compatibility option for older EMTFtest commands')
    options.register('rpcGeometry', DEFAULT_RPC_GEOMETRY, VarParsing.multiplicity.singleton,
                     VarParsing.varType.string, 'D128 RPC XML version (v6 or v7)')
    options.parseArguments()
    if not emtf and (options.rpcInput or not options.irpcEnabled):
        raise ValueError('RPC input selection requires EMTFtest')
    rpc_input = options.rpcInput or ('all' if options.irpcEnabled else 'rpc')
    if not options.irpcEnabled and rpc_input in ('all', 'irpc'):
        raise ValueError(f'rpcInput={rpc_input} requires irpcEnabled=true')
    cmssw_base = Path(os.environ['CMSSW_BASE']).resolve()
    if options.outdir:
        WORK = Path(options.outdir).resolve()
    else:
        from datetime import datetime
        WORK = cmssw_base / 'output' / (sample_name + '_' + datetime.now().strftime('%Y%m%d_%H%M%S_%f'))
    source_tree = cmssw_base / 'src'
    if WORK == source_tree or source_tree in WORK.parents:
        raise ValueError('Keep output outside the CMSSW source tree')
    if not 0 < options.minPt <= options.maxPt:
        raise ValueError('Require 0 < minPt <= maxPt')
    WORK.mkdir(parents=True, exist_ok=True)
    print("Output directory:", WORK, flush=True)
    INDEX, N = options.jobIndex, options.maxEvents
    MODE = options.digitization or ('muon' if emtf or options.prepareEMTF else 'rpc')
    if not 0 <= INDEX < 100000 or N < 1 or MODE not in ('rpc', 'muon', 'full'):
        raise ValueError('Invalid job index/events/digitization')
    if options.endcap not in ('plus', 'minus') or options.pdgId == 0:
        raise ValueError('Invalid endcap or PDG ID')
    if not options.minEta < options.maxEta:
        raise ValueError('Require minEta < maxEta')
    if (emtf or options.prepareEMTF) and MODE == 'rpc':
        raise ValueError('EMTF inputs require muon or full digitization')
    if not 1 <= options.seedBase < 800000000:
        raise ValueError('seedBase out of range')
    for name in ('events.root', 'performance.root', 'resolved_cfg.py', 'configuration.json'):
        if (WORK / name).exists():
            raise FileExistsError(WORK / name)
    process = runpy.run_path(str(Path(__file__).with_name('base_config.py')))["process"]
    rpc_geometry_xml = set_rpc_geometry(process, options.rpcGeometry)
    process.maxEvents.input = N
    process.options.numberOfThreads = 2
    process.options.numberOfStreams = 1
    process.options.accelerators = cms.untracked.vstring("cpu")
    process.options.wantSummary = True
    process.source.firstRun = cms.untracked.uint32(61001 + INDEX)
    process.generator.firstRun = cms.untracked.uint32(61001 + INDEX)
    from RPCTools.Simulations.sampleGuns import configure_generator
    configure_generator(process, options, sample_kind, WORK)
    for offset, name in enumerate(sorted(process.RandomNumberGeneratorService.parameterNames_())):
        parameter = getattr(process.RandomNumberGeneratorService, name)
        if hasattr(parameter, "initialSeed"):
            parameter.initialSeed = cms.untracked.uint32(options.seedBase + 1000 * INDEX + offset)
    process.load("RecoLocalMuon.RPCRecHit.rpcRecHits_cfi")
    from L1Trigger.L1TMuonEndCapPhase2.customiseRPCFirmware import add_rpc_trigger_primitives
    add_rpc_trigger_primitives(process)
    process.performance = cms.EDAnalyzer(
        "RPCTPPerformanceNtuple",
        signalPropagationSpeed=cms.double(0.572),
        primaryPdgId=cms.untracked.int32(abs(options.pdgId)),
        requireSinglePrimary=cms.untracked.bool(sample_kind != "llp"))
    process.TFileService = cms.Service("TFileService",
                                       fileName=cms.string(str(WORK / "performance.root")))
    process.performance_step = cms.Path(
        process.rpcRecHits + process.RPCTPproducer
        + process.iRPCTPproducer + process.simRpcTriggerPrimitiveDigisForEMTF + process.performance
    )
    removed_aliases = []
    if MODE == "rpc":
        # Retain full Geant4 material/propagation; run only RPC/iRPC digitization.
        process.mix.digitizers = cms.PSet()
        for name, alias in list(process.aliases_().items()):
            if "mix" in alias.parameterNames_():
                removed_aliases.append(name)
                delattr(process, name)
        process.digitisation_step = cms.Path(
            process.mix +
            process.simMuonRPCDigisPhase2 +
            process.simMuonIRPCDigis)
    elif MODE == 'muon':
        process.mix.digitizers = cms.PSet()
        for name, alias in list(process.aliases_().items()):
            if "mix" in alias.parameterNames_():
                removed_aliases.append(name)
                delattr(process, name)
        process.digitisation_step = cms.Path(
            process.mix + process.simMuonCSCDigis + process.simMuonGEMDigis
            + process.simMuonRPCDigisPhase2 + process.simMuonIRPCDigis)
    process.FEVTDEBUGoutput.fileName = cms.untracked.string("file:" + str(WORK / "events.root"))
    compact_commands = cms.untracked.vstring(
        "drop *",
        "keep *_g4SimHits_MuonRPCHits_*",
        "keep *_g4SimHits__*",
        "keep *_genParticles_*_*",
        "keep *_simMuonRPCDigisPhase2_*_*",
        "keep *_simMuonIRPCDigis_*_*",
        "keep *_rpcRecHits_*_*",
        "keep *_RPCTPproducer_*_*",
        "keep *_iRPCTPproducer_*_*",
        "keep *_simRpcTriggerPrimitiveDigisForEMTF_*_*",
    )
    if MODE in ("rpc", "muon"):
        process.FEVTDEBUGoutput.outputCommands = compact_commands
    else:
        process.FEVTDEBUGoutput.outputCommands.extend(list(compact_commands)[1:])
    if pileup:
        # Attach pileup once the digitisation path and the output content are
        # final (so addPileupInfo lands in the right Path and is persisted),
        # but before the configuration snapshot below.
        from RPCTools.Simulations.pileup import configure_pileup, attach_pileup_summary
        configure_pileup(process, pileup)
        attach_pileup_summary(process)
    process.schedule = cms.Schedule(
        process.generation_step, process.genfiltersummary_step, process.simulation_step,
        process.digitisation_step, process.performance_step, process.endjob_step, process.FEVTDEBUGoutput_step,
    )
    if emtf:
        from RPCTools.Simulations.emtfWorkflow import add_emtf
        add_emtf(process, rpc_input=rpc_input)
    elif options.prepareEMTF:
        from RPCTools.Simulations.emtfWorkflow import add_emtf_inputs
        add_emtf_inputs(process)
        process.FEVTDEBUGoutput_step.associate(process.emtfInputTask)
    process.MessageLogger.cerr.FwkReport.reportEvery = 100
    from RPCTools.Simulations.pileup import describe as describe_pileup
    pileup_settings = describe_pileup(process) if pileup else {"pileup": "NoPileUp"}
    with (WORK / "resolved_cfg.py").open("x") as stream:
        stream.write(process.dumpPython())
    configuration = {
        "sample_kind": sample_kind, "emtf": emtf, "rpc_nn_time_enabled": False,
        "pileup_requested": pileup,
        "pileup_settings": pileup_settings,
        "saved_emtf_inputs": emtf or options.prepareEMTF,
        "emtf_rpc_input": rpc_input if emtf else None,
        "irpc_enabled": emtf and rpc_input in ("all", "irpc"),
        "emtf_rpc_tp_input": (process.simEmtfDigisPhase2.RPCFirmwareInput.value()
                              if emtf and process.simEmtfDigisPhase2.RPCEnabled.value() else None),
        "irpc_tp_bx_convention": "centered",
        "events": N, "job_index": INDEX, "digitization": MODE, "endcap": options.endcap,
        "seed_base": options.seedBase, "seeds": {name: getattr(process.RandomNumberGeneratorService, name).initialSeed.value() for name in process.RandomNumberGeneratorService.parameterNames_() if hasattr(getattr(process.RandomNumberGeneratorService, name), "initialSeed")},
        "globaltag": process.GlobalTag.globaltag.value(),
        "rpc_geometry": options.rpcGeometry,
        "rpc_geometry_xml": rpc_geometry_xml,
        "pt": [options.minPt, options.maxPt],
        "eta": [process.generator.PGunParameters.MinEta.value(), process.generator.PGunParameters.MaxEta.value()],
        "pdg": [options.pdgId],
        "removed_mix_aliases": removed_aliases,
        "gun_parameters": str(process.generator.PGunParameters),
        "hscp_mass_gev": options.mass if sample_kind == "hscp" else None,
        "irpc_response": {name: getattr(process.simMuonIRPCDigis.digiIRPCModelConfig, name).value()
                          for name in ("signalPropagationSpeed", "iRPCTimeResolution", "iRPCElectronicsJitter", "iRPCTimeWalk", "sigmaY")},
    }
    with (WORK / "configuration.json").open("x") as stream:
        json.dump(configuration, stream, indent=2)
    return process
