"""particle sample; RPCtest workflow; 2,000 events by default."""
from RPCTools.Simulations.simulationWorkflow import make_process

process = make_process(
    'minus', 1, 'RPCtest_pset_SingleParticle_NegEnd_FlatPt_2To120GeV',
    sample_kind='particle', emtf=False,
    defaults={},
)
