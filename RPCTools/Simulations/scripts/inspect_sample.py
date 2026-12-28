#!/usr/bin/env python3
"""Audit the supplied EDM with FWLite without modifying or recreating products.
The CLI reads DIGI labels and checks the event count and finite RecHits.
Write one JSON report to a fresh path. Missing products or I/O failures abort.
"""
import ROOT
from DataFormats.FWLite import Events, Handle
import argparse
import json
import math
from pathlib import Path
p = argparse.ArgumentParser(description='Read every EDM event and check RPC/iRPC products.')
p.add_argument('--input', required=True)
p.add_argument('--output', required=True)
p.add_argument('--events', type=int, required=True)
a = p.parse_args()
target = Path(a.output)
if target.exists():
    p.error('Output already exists')
if not ROOT.gInterpreter.Declare(r"""
#include "DataFormats/RPCDigi/interface/IRPCDigiCollection.h"
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Collection.h"
#include <stdexcept>
long long countNativeRPC(const RPCDigiPhase2Collection& digis) {
 long long n=0;
 for(auto det=digis.begin();det!=digis.end();++det)
  for(auto d=(*det).second.first;d!=(*det).second.second;++d) { if(d->strip()<1) throw std::runtime_error("Invalid RPC strip"); ++n; }
 return n;
}
long long countNativeIRPC(const IRPCDigiCollection& digis) {
 long long n=0;
 for(auto det=digis.begin();det!=digis.end();++det)
  for(auto d=(*det).second.first;d!=(*det).second.second;++d) { if(d->strip()<1 || d->fineLR()<0 || d->fineLR()>255 || d->fineHR()<0 || d->fineHR()>255) throw std::runtime_error("Invalid iRPC readout"); ++n; }
 return n;
}
"""):
    raise RuntimeError('ROOT helper declaration failed')
types = ['MuonDigiCollection<io_v1::RPCDetId,RPCDigiPhase2>',
         'MuonDigiCollection<io_v1::RPCDetId,IRPCDigi>',
         'edm::IdToHitRange<io_v1::RPCDetId,io_v1::RPCRecHit>',
         'std::vector<RPCFirmwareCluster>']
handles = [Handle(t) for t in types]
labels = ['simMuonRPCDigisPhase2', 'simMuonIRPCDigis', 'rpcRecHits', 'simRpcTriggerPrimitiveDigisForEMTF']
counts = {
    'events': 0,
    'rpc_digis': 0,
    'irpc_digis': 0,
    'rechits': 0,
    'tps': 0,
    'rpc_tps': 0,
    'irpc_tps': 0}
seen = set()
for event in Events(str(Path(a.input).resolve())):
    for label, handle in zip(labels, handles):
        event.getByLabel(label, handle)
        if not handle.isValid():
            raise RuntimeError('Missing product: ' + label)
    eid = event.eventAuxiliary().id()
    key = (int(eid.run()), int(eid.luminosityBlock()), int(eid.event()))
    if key in seen:
        raise RuntimeError('Duplicate event ID: ' + repr(key))
    seen.add(key)
    counts['events'] += 1
    counts['rpc_digis'] += int(ROOT.countNativeRPC(handles[0].product()))
    counts['irpc_digis'] += int(ROOT.countNativeIRPC(handles[1].product()))
    for hit in handles[2].product():
        values = [
            hit.localPosition().x(),
            hit.localPosition().y(),
            hit.time(),
            hit.timeError(),
            hit.localPositionError().xx(),
            hit.localPositionError().xy(),
            hit.localPositionError().yy()]
        if not all(math.isfinite(float(v)) for v in values):
            raise RuntimeError('Non-finite RecHit')
        counts['rechits'] += 1
    for tp in handles[3].product():
        if not tp.isValid():
            raise RuntimeError('Invalid TP')
        counts['tps'] += 1
        counts['irpc_tps' if tp.isIRPC() else 'rpc_tps'] += 1
if counts['events'] != a.events:
    raise RuntimeError('Readback event count differs from requested count: ' + str(counts))
counts.update(status='PASSED', input=str(Path(a.input).resolve()))
with target.open('x') as stream:
    json.dump(counts, stream, indent=2)
print(json.dumps(counts), flush=True)
