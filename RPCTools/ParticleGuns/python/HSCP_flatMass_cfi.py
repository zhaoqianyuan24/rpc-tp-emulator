
import FWCore.ParameterSet.Config as cms

# Stable HSCP gun: generate a single long-lived charged particle directly.
#
# Notes:
# - The particle mass is taken from the PDG/particle data table, not from this cfi.
# - If you use a custom HSCP species, make sure its PDG ID and mass exist in the
#   particle data table used by CMSSW.
# - This is a kinematic toy gun for detector/trigger studies, not a full physics model.

generator = cms.EDProducer("FlatRandomPtGunProducer2",
    PGunParameters = cms.PSet(
        MinPt = cms.double(5.0),
        MaxPt = cms.double(500.0),
        MinDxy = cms.double(0.0),
        MaxDxy = cms.double(0.0),
        MaxLxy = cms.double(300.0),
        MinEta = cms.double(1.2),
        MaxEta = cms.double(2.5),
        MinPhi = cms.double(-3.141592653589793),
        MaxPhi = cms.double(3.141592653589793),
        PtSpectrum = cms.string('flatPt'),
        VertexSpectrum = cms.string('none'),
        RandomCharge = cms.bool(True),
        PartID = cms.vint32(1000015)
    ),
    Verbosity = cms.untracked.int32(0),
    psethack = cms.string('stable HSCP flat-pt gun'),
    firstRun = cms.untracked.uint32(1)
)
