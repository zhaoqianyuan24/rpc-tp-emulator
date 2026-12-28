# RPC/iRPC timing features for the EMTF neural network

This is a proposed software training and inference contract. It is not a
trained model or a claim that the FPGA neural network consumes these features.

## Feature layout

The original 40 EMTF features keep their existing order. The optional
48-input graph appends:

| Index | Feature |
|---|---|
| 0-39 | Existing EMTF inputs |
| 40-43 | RE1, RE2, RE3, RE4 time in units of 0.3125 ns |
| 44-47 | RE1, RE2, RE3, RE4 time-valid flags |

Each RE site uses the hit actually attached to the track; RE3 and RE4 can
hold either regular RPC or iRPC hits. A missing value is zero with flag zero;
a measured zero is distinguishable because its flag is one. Time comes from
the calibrated TP BX and quantized word; this interface does not subtract a
reference time again. In the current simulation, RPCSynchronizer subtracts
the per-DetId prompt reference during digitization. These values are therefore
relative to that reference, not the absolute SimHit time of flight.

In 0.3125 ns ticks, the decoder uses:

* RPC: 80*(hitBX - RPCInputBXShift) + 5*subBX - 40
* iRPC: 80*(hitBX - RPCInputBXShift) + 2*(word - 20)

The iRPC producer assigns the centered BX and its phase before emitting the
TP. The collector passes the phase unchanged and applies only RPCInputBXShift.

The iRPC word stores coarse in bits [5:2] and fine in bits [1:0].
Each value from 0 to 39 counts 0.625 ns bins from the left edge of the BX.
Word 20 is the BX center. Values from 40 to 63 are invalid.
For older EMTF hits with the opposite field order, rerun EMTF from the
separate coarse and fine TP fields. The word alone cannot identify its layout.

## Training data

For firmware-enabled input the saved EMTFTrack has an eight-element
rpcNNTimeFeatures() vector. With firmware input disabled, the vector is empty
and cannot be used as firmware training data. When RPCNNTimeEnabled is false, modelFeatures()
still contains the original 40 values, and the two can be concatenated. With
RPCNNTimeEnabled true, modelFeatures() already contains all 48 values.
Reprocess older ROOT files to populate the new vector.

The test/exportRPCNNTrainingFeatures.py FWLite script exports valid tracks to
a new CSV with event and track identifiers and the candidate 48 inputs. It
does not supply truth labels, perform truth matching, or train a network.

## Inference

After training compatible prompt and displaced graphs, specify both graph
paths and enable RPCFirmwareEnabled and RPCNNTimeEnabled. Each graph must
resolve via CMSSW FileInPath in a known CMSSW or CMS data area, and
provide an inputs placeholder with shape [batch, 48] and the standard Identity
output. A 40-input graph is rejected before inference. The default remains
the existing 40-feature models.

For new iRPC TPs, the sector uses the BX assigned at encoding, plus the
configured input shift. The counters and trigger timing still require
validation against hardware.
