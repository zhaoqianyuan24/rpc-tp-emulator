"""Compatibility entry point; use the named psets in RPCTools/Simulations/RPCtest/phase2."""
from RPCTools.Simulations.singleMuonWorkflow import make_process
process = make_process("plus", 0, "single_muon")
