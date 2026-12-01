#!/usr/bin/env python3
import argparse
import json
import os
import pathlib
import shlex
import shutil
import subprocess
from common import REPO, outside, verify
p = argparse.ArgumentParser(
    description='Prepare an immutable IHEP batch campaign; add --submit to queue it.')
p.add_argument('--cmssw', required=True)
p.add_argument('--output', required=True)
p.add_argument('--jobs', type=int, default=20)
p.add_argument('--events-per-job', type=int, default=1000)
p.add_argument('--seed-base', type=int, default=6100000)
p.add_argument('--job-index-offset', type=int, default=0)
p.add_argument('--digitization', choices=['rpc', 'full'], default='rpc')
p.add_argument('--timeout', type=int, default=7200)
p.add_argument('--submit', action='store_true')
a = p.parse_args()
area = pathlib.Path(a.cmssw).resolve()
out = pathlib.Path(a.output).resolve()
installation = verify(area)
if a.jobs < 2 or a.jobs % 2 or a.events_per_job < 1:
    p.error('Use a positive even job count and positive events per job')
if a.job_index_offset < 0 or a.job_index_offset + \
        a.jobs > 100000 or not 1 <= a.seed_base < 800000000 or a.timeout < 1:
    p.error('Invalid job index, seed base or timeout')
if not outside(out, REPO) or not outside(out, area / 'src'):
    p.error('Campaign output must be outside source/Git trees')
out.mkdir(parents=True)
(out / 'batch_logs').mkdir()
snapshot = out / 'source_snapshot'
shutil.copytree(
    REPO,
    snapshot,
    symlinks=True,
    ignore=shutil.ignore_patterns(
        '.git',
        '__pycache__',
        '*.pyc'))
manifest = {
    'cmssw': str(area),
    'jobs': a.jobs,
    'events_per_job': a.events_per_job,
    'total_events': a.jobs * a.events_per_job,
    'job_index_offset': a.job_index_offset,
    'seed_base': a.seed_base,
    'digitization': a.digitization,
    'timeout': a.timeout,
    'source_commit': installation['source_commit'],
    'snapshot': str(snapshot),
    'endcap_mapping': 'first half plus, second half minus',
    'charge_mapping': 'even index mu-, odd index mu+',
    'submission': 'PREPARED'}
job = out / 'job.sh'
job.write_text('#!/usr/bin/env bash\nset -eu\nexec /usr/bin/python3 ' +
               shlex.quote(str(snapshot / 'RPCTools/Simulations/scripts/batch_job.py')) + ' ' + shlex.quote(str(out)) + ' "$1"\n')
job.chmod(0o755)
binpath = pathlib.Path('/afs/ihep.ac.cn/soft/common/sysgroup/hep_job/bin')
cmd = [str(binpath / 'hep_sub'),
       str(job),
       '-argu',
       '%{ProcId}',
       '-g',
       'cms',
       '-os',
       'AlmaLinux9',
       '-n',
       str(a.jobs),
       '-cpu',
       '2',
       '-m',
       '12000',
       '-o',
       str(out / 'batch_logs/job.$(ClusterId).$(ProcId).out'),
       '-e',
       str(out / 'batch_logs/job.$(ClusterId).$(ProcId).err')]
manifest['submit_command'] = cmd
(out / 'campaign.json').write_text(json.dumps(manifest, indent=2) + '\n')
(out / 'submit.sh').write_text('#!/usr/bin/env bash\nset -eu\nexport PATH=' +
                               shlex.quote(str(binpath)) + ':"$PATH"\nexec ' + shlex.join(cmd) + '\n')
(out / 'submit.sh').chmod(0o755)
if a.submit:
    env = dict(os.environ)
    env['PATH'] = str(binpath) + ':' + env.get('PATH', '')
    result = subprocess.run(
        cmd,
        cwd=out,
        env=env,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        timeout=120)
    (out / 'submission.log').write_text(result.stdout)
    manifest.update(submission='SUBMITTED' if result.returncode ==
                    0 else 'FAILED', submit_exit=result.returncode)
    (out / 'campaign.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(result.stdout, flush=True)
    if result.returncode:
        raise SystemExit(result.returncode)
else:
    print('Prepared only. Submit with: bash ' + str(out / 'submit.sh'), flush=True)
print('Campaign:', out, 'requested events:', manifest['total_events'], flush=True)
