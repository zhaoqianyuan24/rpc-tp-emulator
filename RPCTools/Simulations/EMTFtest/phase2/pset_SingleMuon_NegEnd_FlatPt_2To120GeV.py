"""muon sample; EMTFtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'minus', 1, 'EMTFtest_pset_SingleMuon_NegEnd_FlatPt_2To120GeV',
    sample_kind='muon', emtf=True,
    # Set rpcInput in defaults to all (RPC + iRPC), rpc (RPC only),
    # irpc (iRPC only), or none (both off).
    defaults={},
)
