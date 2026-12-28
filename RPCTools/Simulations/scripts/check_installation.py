#!/usr/bin/env python3
"""Check a built CMSSW area without modifying sources or rebuilding products.
Run with --cmssw AREA --output DIR outside src. Write logs and checks.json using common.py.
Stop on a failed test or manifest error. Use a fresh output directory for each run.
"""
import argparse
import json
import pathlib
from common import REPO, ARCH, execute, outside, runtime, verify
p = argparse.ArgumentParser()
p.add_argument('--cmssw', required=True)
p.add_argument('--output', required=True)
a = p.parse_args()
area = pathlib.Path(a.cmssw).resolve()
out = pathlib.Path(a.output).resolve()
verify(area)
if not outside(out, REPO) or not outside(out, area / 'src'):
    p.error('Output must be outside source/Git trees')
out.mkdir(parents=True)
commands = [(n, [area / 'test' / ARCH / n]) for n in ['testIRPCDigiTime',
                                                      'testIRPCFirmwareEncoding', 'testPhase2RPCData', 'testPhase2RPCTiming', 'testRPCNNFeatures']]
commands += [('configuration',
              ['python3',
               area / 'src/RecoLocalMuon/RPCRecHit/test/testRPCRecHitConfiguration.py']),
             ('dictionary',
              ['edmCheckClassVersion',
               '-l',
               'libDataFormatsRPCDigi',
               '-x',
               area / 'src/DataFormats/RPCDigi/src/classes_def.xml']),
             ('synthetic',
              ['cmsRun',
               REPO / 'RPCTools/Simulations/RPCtest/phase2/pset_RPCNativeSynthetic.py'])]
results = []
for name, cmd in commands:
    rc = execute(runtime(area, cmd), out / (name + '.log'), out, 600)
    results.append({'test': name, 'exit': rc})
    (out / 'checks.json').write_text(json.dumps(results, indent=2) + '\n')
    print(name, rc, flush=True)
    if rc:
        raise SystemExit(1)
verify(area)
print('ALL CHECKS PASSED', flush=True)
