"""Check RPC RecHit modifiers in separate Python processes."""
import subprocess
import sys

import FWCore.ParameterSet.Config as cms


def check(mode):
    from Configuration.Eras.Modifier_phase2_rpc_devel_cff import phase2_rpc_devel
    from Configuration.ProcessModifiers.tau_embedding_cleaning_cff import tau_embedding_cleaning

    modifiers = {
        "legacy": (),
        "phase2": (phase2_rpc_devel,),
        "embedding": (tau_embedding_cleaning,),
        "phase2_embedding": (phase2_rpc_devel, tau_embedding_cleaning),
    }
    process = cms.Process("CONFIGCHECK", *modifiers[mode])
    process.load("RecoLocalMuon.RPCRecHit.rpcRecHits_cfi")
    module = process.rpcRecHits
    if "embedding" in mode:
        assert module.type_() == "RPCRecHitColCleaner", module.type_()
    else:
        assert module.type_() == "RPCRecHitProducer", module.type_()
        expected_rpc = "simMuonRPCDigisPhase2" if mode == "phase2" else ""
        expected_irpc = "simMuonIRPCDigis" if mode == "phase2" else ""
        assert module.rpcPhase2DigiLabel.getModuleLabel() == expected_rpc
        assert module.irpcDigiLabel.getModuleLabel() == expected_irpc
        assert not module.rpcPhase2DigiLabel.isTracked()
        assert not module.irpcDigiLabel.isTracked()


if __name__ == "__main__":
    if len(sys.argv) == 2:
        check(sys.argv[1])
    else:
        for mode in ("legacy", "phase2", "embedding", "phase2_embedding"):
            subprocess.run([sys.executable, __file__, mode], check=True)
        print("RPC RecHit configuration tests passed (4 modifier combinations)")
