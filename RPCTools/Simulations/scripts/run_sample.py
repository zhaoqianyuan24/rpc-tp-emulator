#!/usr/bin/env python3
import argparse
import datetime
import json
import pathlib
import subprocess
import sys
from common import REPO, execute, outside, runtime, verify
p = argparse.ArgumentParser(
    description='Generate a new D128 single-muon sample and validate all output events.')
p.add_argument('--cmssw', required=True)
p.add_argument('--output', required=True)
p.add_argument('--events', type=int, default=2000)
p.add_argument('--endcap', choices=['plus', 'minus'], default='plus')
p.add_argument('--pdg-id', type=int, choices=[13, -13], default=13)
p.add_argument('--job-index', type=int, default=0)
p.add_argument('--seed-base', type=int, default=6100000)
p.add_argument('--digitization', choices=['rpc', 'full'], default='rpc')
p.add_argument('--timeout', type=int, default=3600)
a = p.parse_args()
area = pathlib.Path(a.cmssw).resolve()
out = pathlib.Path(a.output).resolve()
if a.events < 1 or not 0 <= a.job_index < 100000 or not 1 <= a.seed_base < 800000000 or a.timeout < 1:
    p.error('Invalid event count, job index, seed base or timeout')
if not outside(out, REPO) or not outside(out, area / 'src'):
    p.error('Output must be outside source/Git trees')
installation = verify(area)
out.mkdir(parents=True)
status = {
    'status': 'RUNNING',
    'started_utc': datetime.datetime.now(
        datetime.timezone.utc).isoformat(),
    'arguments': vars(a),
    'installation': installation}


def save():
    (out / 'run_status.json').write_text(json.dumps(status, indent=2) + '\n')


save()
try:
    command = ['cmsRun',
               REPO / ('RPCTools/Simulations/RPCtest/phase2/pset_SingleMuon_' + ('PosEnd' if a.endcap == 'plus' else 'NegEnd') + '_FlatPt_2To120GeV.py'),
               'maxEvents=' + str(a.events),
               'outdir=' + str(out),
               'endcap=' + a.endcap,
               'pdgId=' + str(a.pdg_id),
               'jobIndex=' + str(a.job_index),
               'seedBase=' + str(a.seed_base),
               'digitization=' + a.digitization]
    status['cmsrun_exit'] = execute(runtime(area, command), out / 'cmsrun.log', out, a.timeout)
    save()
    if status['cmsrun_exit']:
        raise RuntimeError('cmsRun failed; see cmsrun.log')
    status['readback_exit'] = execute(runtime(area,
                                              ['python3',
                                               REPO / 'RPCTools/Simulations/scripts/inspect_sample.py',
                                               '--input',
                                               out / 'events.root',
                                               '--output',
                                               out / 'validation.json',
                                               '--events',
                                               a.events]),
                                      out / 'readback.log',
                                      out,
                                      600)
    save()
    if status['readback_exit']:
        raise RuntimeError('EDM readback failed; see readback.log')
    verify(area)
    status['validation'] = json.loads((out / 'validation.json').read_text())
    status['status'] = 'PASSED'
except Exception as error:
    status['status'] = 'FAILED'
    status['error'] = str(error)
    raise
finally:
    status['finished_utc'] = datetime.datetime.now(datetime.timezone.utc).isoformat()
    save()
print(json.dumps(status['validation']), flush=True)
