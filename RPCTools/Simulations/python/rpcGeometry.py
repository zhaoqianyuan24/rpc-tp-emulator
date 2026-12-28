"""Select the RPC XML in a D128 workflow after loading its geometry fragments.

The simulation and replay workflows share this setting because both resolve
RPC geometry from the same ideal detector description. This module only edits
the process XML list. The CMSSW geometry source resolves and parses the files. Never replace the release plugins.
"""

DEFAULT_RPC_GEOMETRY = "v7"
# A partial Geometry/MuonCommonData package would hide the release's geometry plugins in SCRAM.
_RPC_XMLS = {
    "v6": "Geometry/MuonCommonData/data/rpcf/2030/v6/rpcf.xml",
    "v7": "RPCTools/Simulations/data/rpcf/2030/v7/rpcf.xml",
}
_RPC_ENTRIES = {*_RPC_XMLS.values(), "Geometry/MuonCommonData/data/rpcf/2030/v7/rpcf.xml"}


def set_rpc_geometry(process, version=DEFAULT_RPC_GEOMETRY):
    """Update an existing D128 process in place and return the selected XML path.

    The caller owns the process. Reapplying v6 or v7 is idempotent. Raise ValueError
    if the version is unknown or the shared ideal XML list has no unique RPC entry.
    """
    if version not in _RPC_XMLS:
        raise ValueError(f"Unknown D128 RPC geometry {version!r}; choose v6 or v7")
    source = getattr(process, "XMLIdealGeometryESSource", None)
    if source is None:
        raise ValueError("Load the D128 ideal geometry before selecting the RPC XML")
    files = list(source.geomXMLFiles)
    rpc_indices = [index for index, path in enumerate(files) if path in _RPC_ENTRIES]
    if len(rpc_indices) != 1:
        raise ValueError("The D128 ideal geometry must contain exactly one supported RPC XML")
    files[rpc_indices[0]] = _RPC_XMLS[version]
    source.geomXMLFiles = files
    return _RPC_XMLS[version]
