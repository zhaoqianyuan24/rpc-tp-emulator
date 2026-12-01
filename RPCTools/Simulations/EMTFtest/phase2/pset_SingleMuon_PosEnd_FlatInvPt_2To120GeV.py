"""muon sample; EMTFtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'plus', 0, 'EMTFtest_pset_SingleMuon_PosEnd_FlatInvPt_2To120GeV',
    sample_kind='muon', emtf=True,
    defaults={'ptSpectrum': 'flatOneOverPt'},
)
