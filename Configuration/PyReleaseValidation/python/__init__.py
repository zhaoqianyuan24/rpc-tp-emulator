"""Load unchanged configuration modules from the active CMSSW release."""
import os as _os

_parts = __name__.split(".")
__path__.extend([
    _os.path.join(_os.environ["CMSSW_BASE"], "cfipython", _os.environ["SCRAM_ARCH"], *_parts),
    _os.path.join(_os.environ["CMSSW_RELEASE_BASE"], "src", *_parts, "python"),
    _os.path.join(_os.environ["CMSSW_RELEASE_BASE"], "cfipython", _os.environ["SCRAM_ARCH"], *_parts),
])
del _os, _parts
