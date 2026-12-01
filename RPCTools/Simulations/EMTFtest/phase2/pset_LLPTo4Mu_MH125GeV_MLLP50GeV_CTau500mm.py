"""llp sample; EMTFtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'plus', 3, 'EMTFtest_pset_LLPTo4Mu_MH125GeV_MLLP50GeV_CTau500mm',
    sample_kind='llp', emtf=True,
    defaults={'minPt': 1.0, 'maxPt': 120.0, 'minEta': 1e-06, 'maxEta': 3.5, 'minMassH': 125.0, 'maxMassH': 125.0, 'minMassLLP': 50.0, 'maxMassLLP': 50.0, 'minCTau': 500.0, 'maxCTau': 500.0},
)
