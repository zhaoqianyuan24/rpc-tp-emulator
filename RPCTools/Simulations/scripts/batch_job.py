#!/usr/bin/env python3
import json
import pathlib
import subprocess
import sys
import uuid
campaign = pathlib.Path(sys.argv[1]).resolve()
index = int(sys.argv[2])
manifest = json.loads((campaign / 'campaign.json').read_text())
if not 0 <= index < manifest['jobs']:
    raise ValueError('Invalid batch index')
job = campaign / ('job_%03d' % index)
job.mkdir(exist_ok=True)
out = job / ('attempt_' + uuid.uuid4().hex[:12])
args = [sys.executable,
        pathlib.Path(__file__).with_name('run_sample.py'),
        '--cmssw',
        manifest['cmssw'],
        '--output',
        out,
        '--events',
        str(manifest['events_per_job']),
        '--endcap',
        'plus' if index < manifest['jobs'] // 2 else 'minus',
        '--pdg-id',
        str(13 if index % 2 == 0 else -13),
        '--job-index',
        str(manifest['job_index_offset'] + index),
        '--seed-base',
        str(manifest['seed_base']),
        '--digitization',
        manifest['digitization'],
        '--timeout',
        str(manifest['timeout'])]
print('Output directory:', out, flush=True)
raise SystemExit(subprocess.call([str(x) for x in args]))
