"""hscp sample; EMTFtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'minus', 1, 'EMTFtest_pset_HSCP_Stau_NegEnd_M500GeV_FlatPt_5To500GeV',
    sample_kind='hscp', emtf=True,
    defaults={'minPt': 5.0, 'maxPt': 500.0},
)
