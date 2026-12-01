#!/usr/bin/env python3
import argparse
import json
from pathlib import Path
p = argparse.ArgumentParser(
    description='Report readback-validated batch attempts, without treating queue completion as success.')
p.add_argument('campaign')
a = p.parse_args()
out = Path(a.campaign)
manifest = json.loads((out / 'campaign.json').read_text())
summary = {
    'requested_jobs': manifest['jobs'],
    'requested_events': manifest['total_events'],
    'passed_jobs': 0,
    'failed_jobs': 0,
    'running_or_missing_jobs': 0,
    'validated_events': 0,
    'rpc_digis': 0,
    'irpc_digis': 0,
    'rechits': 0,
    'tps': 0}
for index in range(manifest['jobs']):
    attempts = sorted((out / ('job_%03d' % index)).glob('attempt_*/run_status.json'),
                      key=lambda x: x.stat().st_mtime)
    statuses = [json.loads(x.read_text()) for x in attempts]
    passed = [s for s in statuses if s['status'] == 'PASSED']
    if passed:
        summary['passed_jobs'] += 1
        values = passed[-1]['validation']
        for key in ['rpc_digis', 'irpc_digis', 'rechits', 'tps']:
            summary[key] += values[key]
        summary['validated_events'] += values['events']
    elif statuses and statuses[-1]['status'] == 'FAILED':
        summary['failed_jobs'] += 1
    else:
        summary['running_or_missing_jobs'] += 1
print(json.dumps(summary, indent=2))
raise SystemExit(0 if summary['passed_jobs'] == summary['requested_jobs'] else 1)
