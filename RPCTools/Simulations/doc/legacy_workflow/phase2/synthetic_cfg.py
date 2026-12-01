import os
import runpy
from pathlib import Path
process = runpy.run_path(str(Path(os.environ["CMSSW_BASE"]) / "src/RPCTools/Simulations/RPCtest/phase2/pset_RPCNativeSynthetic.py"))["process"]
