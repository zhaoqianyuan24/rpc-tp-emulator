"""Phase-2 pileup for the RPC/EMTF single-particle samples.

``base_config.py`` is generated from ``SimGeneral.MixingModule.mixNoPU_cfi``,
so the process has no pileup input at all.  This module swaps only the mixing
*source*, using the same recipe ``cmsDriver.py --pileup AVE_200_BX_25ns``
writes in this release (``Configuration/StandardSequences/python/Mixing.py``:
``BX=25, B=(-3,3), N=200``, Poisson average, i.e. 200 interactions per bunch
crossing in the 7 in-time/out-of-time bunches -3..+3).

``process.mix.digitizers`` is deliberately left untouched: ``simulationWorkflow``
empties it so that no subsystem is re-digitised inside the mixing module, and
only ``simMuonRPCDigisPhase2`` / ``simMuonIRPCDigis`` (plus the CSC/GEM
digitizers for EMTF) run afterwards, reading the ``CrossingFrame<PSimHit>``
collections that ``process.mix`` fills with signal + pileup hits.

Pileup events are sampled with replacement: ``EmbeddedRootSource`` with
``sequential=False`` picks a new random file whenever the current one is
exhausted, so the run length is not limited by the size of the input list -
only the number of *distinct* pileup events it can reuse is.
"""
import os
from pathlib import Path

import FWCore.ParameterSet.Config as cms

#: Scenarios this release defines in Configuration/StandardSequences/python/Mixing.py
SCENARIOS = {
    'AVE_200_BX_25ns': dict(average=200.0, bunchspace=25, min_bunch=-3, max_bunch=3),
    'AVE_200_BX_25ns_m6p6': dict(average=200.0, bunchspace=25, min_bunch=-6, max_bunch=6),
    'AVE_200_BX_25ns_m12p3': dict(average=200.0, bunchspace=25, min_bunch=-12, max_bunch=3),
    'AVE_200_BX_50ns': dict(average=200.0, bunchspace=50, min_bunch=-3, max_bunch=3),
}

DEFAULT_SCENARIO = 'AVE_200_BX_25ns'
ENV_OVERRIDE = 'RPC_PILEUP_INPUT'


def default_input_list():
    return Path(__file__).resolve().parents[1] / 'data' / 'pileup_AVE_200_BX_25ns.txt'


def read_file_list(path):
    p = Path(path)
    if not p.is_file():
        raise RuntimeError('Pileup input list not found: ' + str(p))
    files = [line.strip() for line in p.read_text().splitlines()
             if line.strip() and not line.lstrip().startswith('#')]
    if not files:
        raise RuntimeError('Pileup input list is empty: ' + str(p))
    for name in files:
        if not name.startswith('file:'):
            raise RuntimeError('Pileup entries must start with "file:" - got ' + name)
    return files


def configure_pileup(process, scenario=DEFAULT_SCENARIO, input_list=None):
    """Attach ``scenario`` pileup to ``process`` and return it.

    ``input_list`` overrides the default data file; the ``RPC_PILEUP_INPUT``
    environment variable overrides both.  ``scenario='NoPileUp'`` is a no-op so
    callers can switch pileup off without special-casing.
    """
    if scenario in (None, 'NoPileUp', 'noPileUp', 'none'):
        return process
    if scenario not in SCENARIOS:
        raise ValueError('Unknown pileup scenario ' + repr(scenario) +
                         '; known: ' + ', '.join(sorted(SCENARIOS)))
    if not hasattr(process, 'mix'):
        raise RuntimeError('process.mix is missing; load a mixing cfi first')

    # ``Process.load`` does not copy: process.mix IS the module-level object from
    # mixNoPU_cfi, so editing it in place would leak these settings into every
    # later process built in the same Python session (the cfi module is cached).
    # Work on a copy of the module instead.
    process.mix = process.mix.clone()

    cfg = SCENARIOS[scenario]
    # Take the authoritative SecSource layout from this release's cfi and then
    # set what this scenario needs; everything else on process.mix (digitizers,
    # mixObjects, playback flags) is left as simulationWorkflow configured it.
    from SimGeneral.MixingModule.mix_POISSON_average_cfi import mix as _poisson_source
    process.mix.input = _poisson_source.input.clone()
    process.mix.input.nbPileupEvents.averageNumber = cms.double(cfg['average'])
    process.mix.input.sequential = cms.untracked.bool(False)
    process.mix.bunchspace = cms.int32(cfg['bunchspace'])
    process.mix.minBunch = cms.int32(cfg['min_bunch'])
    process.mix.maxBunch = cms.int32(cfg['max_bunch'])

    files = read_file_list(input_list or os.environ.get(ENV_OVERRIDE) or default_input_list())
    process.mix.input.fileNames = cms.untracked.vstring(files)
    return process


def attach_pileup_summary(process):
    """Run ``addPileupInfo`` and persist it, so every event records its npv.

    ``base_config.py`` loads ``Configuration.StandardSequences.Digi_cff``, which
    carries ``addPileupInfo`` inside ``pdigiTask``, but ``simulationWorkflow``
    replaces ``digitisation_step`` with a hand-built path that drops it.  For a
    pileup sample the per-event interaction count is needed by every analysis,
    so put the module back on the path and keep its product.
    """
    if not hasattr(process, 'addPileupInfo'):
        process.load('SimGeneral.PileupInformation.AddPileupSummary_cfi')
    # Process.load does not copy, so this may still be the cfi's own object.
    process.addPileupInfo = process.addPileupInfo.clone()
    process.addPileupInfo.isPreMixed = cms.bool(False)
    process.addPileupInfo.PileupMixingLabel = cms.InputTag('mix')
    labels = set()
    try:
        labels = set(process.digitisation_step.moduleNames())
    except AttributeError:
        pass
    if 'addPileupInfo' not in labels:
        process.digitisation_step += process.addPileupInfo
    keep = 'keep *_addPileupInfo_*_*'
    if keep not in process.FEVTDEBUGoutput.outputCommands:
        process.FEVTDEBUGoutput.outputCommands.append(keep)
    return process


def describe(process):
    """Small dict with the effective pileup settings, for provenance."""
    mix = getattr(process, 'mix', None)
    if mix is None or not hasattr(mix, 'input'):
        return {'pileup': 'NoPileUp'}
    return {
        'pileup': 'enabled',
        'average_number': mix.input.nbPileupEvents.averageNumber.value(),
        'type': mix.input.type.value(),
        'bunchspace_ns': mix.bunchspace.value(),
        'min_bunch': mix.minBunch.value(),
        'max_bunch': mix.maxBunch.value(),
        'input_files': len(mix.input.fileNames),
    }