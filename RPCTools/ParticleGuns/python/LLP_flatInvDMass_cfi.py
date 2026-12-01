import FWCore.ParameterSet.Config as cms

generator = cms.EDProducer("FlatRandomLLPGunProducer2",
    PGunParameters = cms.PSet(
        MaxMassH   = cms.double(1200),
        MinMassH   = cms.double(20),
        MaxPtH     = cms.double(500),
        MinPtH     = cms.double(1),
        MaxCTauLLP = cms.double(15),
        MinCTauLLP = cms.double(5),
        MaxEta     = cms.double(3.5),
        MinEta     = cms.double(1e-6),
        MaxPhi     = cms.double(3.141592653589793),
        MinPhi     = cms.double(-3.141592653589793),
        LLPMassSpectrum = cms.string('flatInvDMass'),
        PartID     = cms.vint32(1000015)
    ),
    Verbosity = cms.untracked.int32(0),
    psethack = cms.string('LLP decay with flat inverse mass difference spectrum'),
    AddAntiParticle = cms.bool(False),
    firstRun = cms.untracked.uint32(1)
)
