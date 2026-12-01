"""particle sample; EMTFtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'plus', 0, 'EMTFtest_pset_SingleParticle_PosEnd_FlatPt_2To120GeV',
    sample_kind='particle', emtf=True,
    defaults={},
)
