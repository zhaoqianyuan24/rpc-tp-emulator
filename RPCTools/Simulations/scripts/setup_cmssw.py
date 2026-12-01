#!/usr/bin/env python3
import argparse
import glob
import json
import pathlib
import shlex
import shutil
import subprocess
import sys
from common import ARCH, REPO, execute, outside, runtime, sha
p = argparse.ArgumentParser(description='Create a NEW CMSSW area and install the package snapshot.')
p.add_argument('--project', required=True)
p.add_argument('--logs', required=True)
p.add_argument(
    '--release',
    default='CMSSW_20_1_0_pre5',
    choices=['CMSSW_20_1_0_pre5'])
p.add_argument('--jobs', type=int, default=4)
p.add_argument('--install-only', action='store_true')
a = p.parse_args()
area = pathlib.Path(a.project).resolve()
logs = pathlib.Path(a.logs).resolve()
if area.exists() or logs.exists():
    p.error('Project and logs paths must both be new; existing files are never replaced.')
if not outside(area, REPO) or not outside(logs, REPO) or not outside(logs, area / 'src'):
    p.error('Keep projects and output outside this Git repository.')
if a.jobs < 1:
    p.error('--jobs must be positive')
origin = json.loads((REPO / 'RPCTools/Simulations/doc/provenance/origin.json').read_text())
source = json.loads((REPO / 'RPCTools/Simulations/doc/provenance/package_manifest.json').read_text())
tool_source = json.loads((REPO / 'RPCTools/Simulations/doc/provenance/tool_manifest.json').read_text())
for name, digest in {**source, **tool_source, **origin['compatibility_sha256']}.items():
    if sha(REPO / name) != digest:
        raise RuntimeError('Package snapshot changed: ' + name)
logs.mkdir(parents=True)
area.parent.mkdir(parents=True, exist_ok=True)
release = a.release
if '_X_' in release:
    matches = glob.glob('/cvmfs/cms-ib.cern.ch/sw/x86_64/nweek-*/' + ARCH + '/cms/cmssw/' + release)
    if not matches:
        raise RuntimeError('Pinned IB no longer installed. Use the supported stable pre5 profile.')
    release = matches[0]
setup = 'source /cvmfs/cms.cern.ch/cmsset_default.sh\nexport SCRAM_ARCH=' + ARCH + \
    '\nexec ' + shlex.join(['scram', 'project', '-f', '-n', area.name, release])
rc = execute(['bash', '-lc', setup], logs / 'project.log', area.parent, 1800)
if rc:
    raise SystemExit('Project creation failed; see ' + str(logs / 'project.log'))
for package in origin['packages']:
    target = area / 'src' / package
    if target.exists():
        raise RuntimeError('Unexpected existing package: ' + str(target))
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(REPO / package, target, symlinks=True)
expected = {**source, **tool_source}
for source_package, installed_package in origin.get('tool_packages', {}).items():
    target = area / 'src' / installed_package
    if target.exists():
        raise RuntimeError('Unexpected existing tool package: ' + str(target))
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(REPO / source_package, target, symlinks=True,
                    ignore=shutil.ignore_patterns('__pycache__', '*.pyc'))
    prefix = source_package + '/'
    for name, digest in tool_source.items():
        if name.startswith(prefix):
            expected[installed_package + '/' + name[len(prefix):]] = digest
if a.release == 'CMSSW_20_1_0_pre5':
    rel = 'IOMC/RandomEngine/plugins/RandomNumberGeneratorService.cc'
    compatibility = REPO / 'RPCTools/Simulations/doc/compat' / a.release / rel
    shutil.copy2(compatibility, area / 'src' / rel)
    expected[rel] = sha(compatibility)
manifest = {
    'release': a.release,
    'source_commit': origin['source_commit'],
    'repository': str(REPO),
    'packages': origin['packages'] + list(origin.get('tool_packages', {}).values()),
    'files': expected}
(area / 'rpctp_installation.json').write_text(json.dumps(manifest, indent=2) + '\n')
print('Installed', len(expected), 'files in', area, flush=True)
if a.install_only:
    sys.exit(0)
rc = execute(runtime(area, ['scram', 'b', '-j', a.jobs,
             'IGNORE_DELETED=1']), logs / 'build.log', logs, 3600)
(logs / 'build.exit').write_text(str(rc) + '\n')
if rc:
    raise SystemExit('Build failed; see ' + str(logs / 'build.log'))
print('BUILD PASSED. Next: python3 ' + str(REPO / 'RPCTools/Simulations/scripts/check_installation.py') +
      ' --cmssw ' + str(area) + ' --output NEW_CHECK_DIRECTORY', flush=True)
