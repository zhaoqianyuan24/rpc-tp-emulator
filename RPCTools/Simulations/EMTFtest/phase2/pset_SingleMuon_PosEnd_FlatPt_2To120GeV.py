"""muon sample; EMTFtest workflow; 2,000 events by default.

Phase-2 pileup 200 (AVE_200_BX_25ns) is enabled: 200 interactions per bunch
crossing in BX -3..+3, i.e. the scenario Configuration/StandardSequences/
python/Mixing.py defines for this release.  Pileup input files are listed in
RPCTools/Simulations/data/pileup_AVE_200_BX_25ns.txt; override the path with
the RPC_PILEUP_INPUT environment variable.  Pass pileup='NoPileUp' to switch
pileup off again.
"""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'plus', 0, 'EMTFtest_pset_SingleMuon_PosEnd_FlatPt_2To120GeV',
    sample_kind='muon', emtf=True,
    # Set rpcInput in defaults to all (RPC + iRPC), rpc (RPC only),
    # irpc (iRPC only), or none (both off).
    defaults={},
    pileup='AVE_200_BX_25ns',
)