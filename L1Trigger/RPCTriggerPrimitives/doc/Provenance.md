# RPC/iRPC TP implementation and provenance

This package converts the native Phase-2 RPC and iRPC Digi products to software-emulated trigger primitives. The offline RecHit producer independently reads the same native products.

## Shared native detector Digi input

SimMuon/RPCDigitizer produces RPCDigiPhase2Collection and IRPCDigiCollection,
both defined in DataFormats/RPCDigi. Offline reconstruction and TP emulation
consume these same native detector products directly:

    native RPCDigiPhase2Collection / IRPCDigiCollection
        |-- RPCRecHitProducer -> offline RPCRecHitCollection
        '-- RPCTPProducer / IRPCTPProducer
              -> RPCFirmwareClusterCollection -> EMTF

Ordinary RPC retains BX and 16-bin sub-BX timing (1.5625 ns).
IRPCDigi stores strip and two endpoint words, each with 16-bit coarse
(2.5 ns) and 8-bit fine (2.5/256 ns) fields. It does not persist endpoint
BX or sub-BX. Former BX/sub-BX accessors and the seven-argument constructor
remain as compatibility views/conversion entry points. ROOT schema version 5
has explicit read rules for versions 3 and 4.

The current software interprets the 16-bit coarse word in its signed
relative-time epoch. This is not a validation of the hardware counter epoch.
The existing same-strip/LR-BX equality and ordering policy is retained.
The TP producers perform endcap selection, time arithmetic, cluster finding
and encoding internally. The former RPCFirmwareDigiAdapter and its
RPCFirmwareDigi intermediate EDM type have been retired.

## Configuration entry points

| Python fragment / process label | C++ plugin type |
| --- | --- |
| RPCTPproducer_cfi.py / RPCTPproducer | RPCTPProducer |
| iRPCTPproducer_cfi.py / iRPCTPproducer | IRPCTPProducer |
| customiseRPCFirmware.py / simRpcTriggerPrimitiveDigisForEMTF | RPCTPCollectionMerger (RPC and iRPC input to EMTF) |
| rpcFirmwareClusterProducer_cfi.py / rpcFirmwareClusterProducer | RPCFirmwareClusterProducer (combined compatibility entry point) |

The producers use rpcInput and irpcInput tags for the native collections.

The earlier C++ plugin names RPCTPproducer and iRPCTPproducer remain registered as aliases. The Python fragment names and product labels remain available.

RPCTPProducerBase.h declares the shared implementation; RPCTPProducerBase.cc implements it once. RPC/iRPC selection is performed by the derived producers. All producer code stays in plugins, because it is private to these plugins. Public encoding/decoding interfaces used by EMTF are in interface/Utils. The non-template RPC code converters are implemented in src/RPCFirmwareUtils.cc and linked through this package library.

To enable the split producers and merger for EMTF, call customise_rpc_firmware from L1Trigger.L1TMuonEndCapPhase2.customiseRPCFirmware after constructing the schedule.

## Sources and contributions

- **CMSSW baseline:** development started at d1117ff5aa2b61f4d75e77d380afc7ab0c8e4f79 (CMSSW_20_1_X_2026-11-15-0000). Integration also includes the newer official master ancestor 7167add78d247d3afdaa823485392c786545f672 brought by Klajdi Berdufi's rebased branch.
- **Borislav (Boris) Pavlov, University of Sofia:** Phase-2 Digi formats and digitizer framework from [PR #47447](https://github.com/cms-sw/cmssw/pull/47447), inspected at 024b98a6317659d975bb82e8014faec403198192. Existing author comments are retained. The workspace also contains later project modifications, so the complete working tree is not identical to this PR.
- **Jongwon Shin, Kyung Hee University:** the Phase-2 RPC/iRPC RecHit workflow is present in Juhee Song's branch starting at [717aa7caf463](https://github.com/jusong21/cmssw/commit/717aa7caf4633210cf3ef59987469d76f6769525).
- **Juhee Song, Hanyang University and Vrije Universiteit Brussel:** prior two-ended RecHit clustering, matched HR/LR cluster quantities, and endcap coordinate projection work. Inspected branch: jusong21/cmssw:rpc-rechit_from-CMSSW_16_1_0_pre4, at [318368aba1e6](https://github.com/jusong21/cmssw/commit/318368aba1e63e65670eca0f0f0ca423f4619b2f). Its relevant six-commit increment starts after 717aa7caf463. The current project uses paired native Digi measurements, whole-roll offline seeding, and strip-by-strip geometry; it does not use that branch's separate HR/LR cluster matching algorithm.
- **Klaudji:** independent L1Trigger/RPCTriggerPrimitives package separation in the rpc-tp-emtf branch, inspected at 0382e4646e6c821af225bc68f9d1cee72734d7df. The package separation is a structural reference; cluster selection and encoding here are the project's implementation.
- **Qianyuan Zhao, CERN RPC Group, Institute of High Energy Physics (IHEP), <qianyuan.zhao@cern.ch>:** current native coarse/fine Digi layout and ROOT schema conversion, iRPC response changes, strip-by-strip propagation and geometry mapping, offline paired-Digi reconstruction changes, software TP cluster finding and encoding, EMTF integration, and this CMSSW20 refactoring.

The upstream tips listed above are retained in Git history through merge commits. The current native Digi layout, paired-Digi reconstruction and Phase-2 EMTF path supersede their earlier parallel RecHit and legacy EMTF/TP implementations; the retired files remain available in the upstream commits. Original upstream author comments are retained. The prior-work notes and this source record were added by this project to identify the referenced contributions; they are not author statements added by those contributors to the current files.

## Current software conventions and limits

For strip length L_i, local-y height H_i and signal speed v, the paired-endpoint reconstruction uses

    s_i = v (t_LR - t_HR) / 2
    y_i = s_i H_i / L_i
    t_i = (t_HR + t_LR - L_i/v) / 2

The endpoint orientation remains an explicit configuration convention. The TP time is decoded as

    t_TP = 25 ns * BX + 2.5 ns * coarse + 0.625 ns * fine - 12.5 ns

The iRPC TP producer assigns BX using the interval [-12.5, 12.5) ns around each
25 ns clock center. The 0.625 ns floor grid is preserved. EMTF reads the
full-chamber strip code and centered phase directly from each iRPC TP.
The iRPC in-BX coarse range is 0..9, and fine is 0..3. EMTFHit stores
the 0..39 phase in subbx and emtfTime, with coarse in bits [5:2] and fine
in bits [1:0]. Ordinary RPC uses a separate 16-bin sub-BX format. Geometry-based LUT approximations, counter epochs, channel mapping, TP size/x codes, and EMTF capacity/BX alignment still require hardware/interface validation. No bit-for-bit agreement with FPGA or detector-data performance is claimed.
