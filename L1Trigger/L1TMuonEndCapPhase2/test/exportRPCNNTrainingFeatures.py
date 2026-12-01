#!/usr/bin/env python3
"""Export candidate EMTF RPC timing inputs; no truth matching is performed."""
import argparse
import csv

from DataFormats.FWLite import Events, Handle


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", nargs="+", help="input EDM ROOT files")
    parser.add_argument("--output", required=True, help="new CSV path (will not overwrite)")
    parser.add_argument("--module", default="simEmtfDigisPhase2")
    parser.add_argument("--instance", default="")
    parser.add_argument("--process", default="")
    args = parser.parse_args()

    columns = ["run", "lumi", "event", "track_index", "endcap", "sector", "bx", "unconstrained"]
    columns += [f"feature_{i:02d}" for i in range(40)]
    columns += [f"re{i}_time_ticks" for i in range(1, 5)]
    columns += [f"re{i}_time_valid" for i in range(1, 5)]
    handle = Handle("std::vector<l1t::phase2::EMTFTrack>")
    count_events = count_tracks = 0
    with open(args.output, "x", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(columns)
        for event in Events(args.inputs):
            count_events += 1
            event.getByLabel((args.module, args.instance, args.process), handle)
            if not handle.isValid():
                raise RuntimeError("EMTFTrack collection not found; check input label and process")
            aux = event.eventAuxiliary()
            for index, track in enumerate(handle.product()):
                if not track.valid():
                    continue
                features = [int(x) for x in track.modelFeatures()]
                timing = [int(x) for x in track.rpcNNTimeFeatures()]
                if len(timing) != 8:
                    raise RuntimeError("Missing 8 timing inputs: reprocess with the updated firmware-enabled code")
                if len(features) == 40:
                    candidate = features + timing
                elif len(features) == 48 and features[40:] == timing:
                    candidate = features
                else:
                    raise RuntimeError("Unexpected network feature contract or inconsistent timing inputs")
                writer.writerow([aux.run(), aux.luminosityBlock(), aux.event(), index,
                                 int(track.endcap()), int(track.sector()), int(track.bx()),
                                 int(track.unconstrained())] + candidate)
                count_tracks += 1
    print(f"Exported {count_tracks} valid tracks from {count_events} events to {args.output}")
    print("Truth labels are not included; match by event and track before training.")


if __name__ == "__main__":
    main()
