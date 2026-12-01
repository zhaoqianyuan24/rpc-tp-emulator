"""hscp sample; RPCtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'minus', 1, 'RPCtest_pset_HSCP_Stau_NegEnd_M500GeV_FlatPt_5To500GeV',
    sample_kind='hscp', emtf=False,
    defaults={'minPt': 5.0, 'maxPt': 500.0},
)
