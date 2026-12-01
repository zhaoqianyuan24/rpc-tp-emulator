"""Generator choices shared by RPC and EMTF simulation jobs."""
import os
import shutil
import uuid
from pathlib import Path
import FWCore.ParameterSet.Config as cms


def configure_generator(process, options, sample_kind, output):
    eta_min, eta_max = options.minEta, options.maxEta
    if options.ptSpectrum not in ('flatPt', 'flatOneOverPt'):
        raise ValueError('ptSpectrum must be flatPt or flatOneOverPt')
    if sample_kind == 'muon' and options.ptSpectrum == 'flatPt':
        process.generator.PGunParameters.AddAntiParticle = False
        process.generator.PGunParameters.ParticleID = [options.pdgId]
        process.generator.PGunParameters.MinPt = options.minPt
        process.generator.PGunParameters.MaxPt = options.maxPt
        process.generator.PGunParameters.MinEta = eta_min
        process.generator.PGunParameters.MaxEta = eta_max
    elif sample_kind == 'llp':
        from RPCTools.ParticleGuns.LLP_flatMass_cfi import generator
        process.generator = generator.clone()
        params = process.generator.PGunParameters
        params.PartID = [options.pdgId]
        params.MinMassH, params.MaxMassH = options.minMassH, options.maxMassH
        params.MinMassLLP = cms.double(options.minMassLLP)
        params.MaxMassLLP = cms.double(options.maxMassLLP)
        params.MinCTauLLP, params.MaxCTauLLP = options.minCTau, options.maxCTau
        params.MinPtH, params.MaxPtH = options.minPt, options.maxPt
        params.MinEta, params.MaxEta = eta_min, eta_max
    else:
        from RPCTools.ParticleGuns.SingleMuon_PosEnd_FlatPt_2GeV_cfi import generator
        process.generator = generator.clone(AddAntiParticle=False)
        params = process.generator.PGunParameters
        params.PartID = [options.pdgId]
        params.MinPt, params.MaxPt = options.minPt, options.maxPt
        params.MinEta, params.MaxEta = eta_min, eta_max
        params.MinDxy, params.MaxDxy = 0.0, 0.0
        params.VertexSpectrum = 'none'
        params.PtSpectrum = options.ptSpectrum
        params.RandomCharge = False
    process.generator.firstRun = cms.untracked.uint32(61001 + options.jobIndex)
    if sample_kind == 'hscp':
        if abs(options.pdgId) != 1000015 or options.mass <= 0:
            raise ValueError('The HSCP configuration describes a stable stau: abs(pdgId)=1000015, mass>0')
        relative_table = 'SimGeneral/HepPDTESSource/data/pythiaparticle.tbl'
        candidates = [Path(prefix) / relative_table for prefix in os.environ.get('CMSSW_SEARCH_PATH', '').split(':') if prefix]
        source = next((path for path in candidates if path.is_file()), None)
        if source is None:
            raise RuntimeError('Cannot locate ' + relative_table + ' in CMSSW_SEARCH_PATH')
        rows = []
        count = 0
        with open(source) as stream:
            for line in stream:
                fields = line.split()
                if fields and fields[0] in ('1000015', '-1000015'):
                    fields[3] = str(options.mass)
                    fields[4] = '0.0'
                    fields[5] = '0.0'
                    line = ' '.join(fields) + '\n'
                    count += 1
                rows.append(line)
        if count != 2:
            raise RuntimeError('Expected both stau charge states in the particle table')
        pdt = output / 'particles_stau.tbl'
        slha = output / 'particles_stau.slha'
        with pdt.open('x') as stream:
            stream.writelines(rows)
        with slha.open('x') as stream:
            stream.write('BLOCK MASS\n 1000015 '+str(options.mass)+' # ~tau_1-\n#\nDECAY 1000015 0.0\n')
        runtime_files = output
        cmssw_base = Path(os.environ['CMSSW_BASE']).resolve()
        if cmssw_base not in output.resolve().parents:
            runtime_files = cmssw_base / 'output' / 'particle_tables' / uuid.uuid4().hex
            runtime_files.mkdir(parents=True)
            shutil.copy2(pdt, runtime_files / pdt.name)
            shutil.copy2(slha, runtime_files / slha.name)
        os.environ['CMSSW_SEARCH_PATH'] = str(runtime_files) + ':' + os.environ.get('CMSSW_SEARCH_PATH', '')
        process.generator.hscpFlavor = cms.string('stau')
        process.generator.processFile = cms.FileInPath('SimG4Core/CustomPhysics/data/RhadronProcessList.txt')
        process.generator.particleFile = cms.FileInPath('particles_stau.slha')
        process.generator.pdtFile = cms.string(str(pdt))
        process.generator.useregge = cms.bool(False)
        from SimG4Core.CustomPhysics.Exotica_HSCP_SIM_cfi import customise
        customise(process)
        process.HepPDTESSource.pdtFileName = cms.FileInPath('particles_stau.tbl')
