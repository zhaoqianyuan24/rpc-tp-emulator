"""llp sample; EMTFtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'plus', 2, 'EMTFtest_pset_LLPTo4Mu_FlatMass',
    sample_kind='llp', emtf=True,
    defaults={'minPt': 1.0, 'maxPt': 120.0, 'minEta': 1e-06, 'maxEta': 3.5},
)
