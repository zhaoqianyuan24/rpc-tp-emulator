"""Compare paired Phase-2 EMTF EDM files with EMTFAnalysis.

The command accepts local EDM files with one stable generator muon and two
EMTF track collections per event. It maps BX 0 prompt tracks and generator
kinematics (GeV, cm, radians for truth phi) into the analysis API. The caller
owns the input files and provides a new output directory. EMTFAnalysis defines
trigger selections, eta bins and TEfficiency intervals. EDM and ROOT failures
propagate to the launcher.
"""
import argparse
import csv
import json
import math
import os
from collections import Counter
from pathlib import Path
from types import SimpleNamespace

import ROOT
from DataFormats.FWLite import Events, Handle
from emtf.commands.phase2.check_performance.analyzers import pt_efficiencies as legacy
from emtf.commands.phase2.check_performance.config.pt_config import prompt_eff_definitions
from emtf.core.commons.emtf import (
    calc_phi_glob_deg_from_loc, calc_phi_loc_deg_from_int, calc_theta_deg_from_int,
)
from emtf.core.commons.kinematics import calc_d0_cmssw_convention, calc_eta_from_theta_deg, calc_z0_cmssw_convention, propagate_particle
from emtf.core.commons.variables import emtf_pt_thresholds, eta_eff_bins
from emtf.core.root import environment
from emtf.phase2.commons.emtf_constants import emtf_pt_eps, emtf_rels_eps
from emtf.phase2.commons.emtf_quality import calc_emtf_quality
from emtf.phase2.luts.emtf_luts import prompt_pt_emtf_lut
from emtf.phase2.luts.model_luts import rels_model_lut

MODES = ("with_irpc", "without_irpc")
IRPC_COMPARISON = ("all", "rpc")
MODE_TITLES = {
    "with_irpc": "With iRPC",
    "without_irpc": "Without iRPC",
    "all": "RPC + iRPC",
    "rpc": "RPC only",
    "irpc": "iRPC only",
    "none": "Without RPC and iRPC",
}
THRESHOLDS = tuple(emtf_pt_thresholds)
REGION = "eta_st2_ge_1p2_lt_2p4"
DEFINITION = {
    (threshold, plateau): next(
        definition for definition in prompt_eff_definitions
        if definition["name"] == (f"num_pt_ge_{threshold}_denom_"
                                  f"{f'pt_ge_{threshold}_' if plateau else ''}{REGION}")
    )
    for threshold in THRESHOLDS for plateau in (False, True)
}
GEN_HANDLE = Handle("std::vector<reco::io_v1::GenParticle>")
TRACK_HANDLE = Handle("std::vector<l1t::phase2::EMTFTrack>")


def muon_from_edm(muon):
    """Propagate generator kinematics with the original station-2 function in cm."""
    momentum = ROOT.TVector3(muon.px(), muon.py(), muon.pz())
    vertex = ROOT.TVector3(muon.vx(), muon.vy(), muon.vz())
    _, at_station_2 = propagate_particle(int(muon.charge()), momentum, vertex, z_star=850.)
    eta = at_station_2.Eta()
    d0 = calc_d0_cmssw_convention(muon.phi(), muon.vx(), muon.vy())
    z0 = calc_z0_cmssw_convention(muon.pt(), muon.eta(), muon.phi(), muon.vx(), muon.vy(), muon.vz())
    return SimpleNamespace(
        bx=0, q=int(muon.charge()), pt=muon.pt(), d0=d0, dxy=d0,
        lxy=vertex.Perp(), lxyz=vertex.Mag(), vz=muon.vz(), z0=z0,
        phi=muon.phi(), eta_gen=muon.eta(), eta_st2=eta, phi_st2=at_station_2.Phi(),
        endcap=1 if eta >= 0 else -1,
    )


def tracks_from_edm(event, label, process, format_checks):
    """Translate current BX0 prompt tracks into the original analyzer's inputs."""
    event.getByLabel((label, "", process), TRACK_HANDLE)
    if not TRACK_HANDLE.isValid():
        raise RuntimeError(f"Missing EMTF track branch {label}::{process} in {event.eventAuxiliary().id()}")
    for track in TRACK_HANDLE.product():
        if track.bx() != 0 or track.unconstrained() or not track.valid():
            continue
        if len(track.modelFeatures()) != 40:
            raise ValueError(f"Expected 40 EMTF features in {label}::{process}")
        endcap = int(track.endcap())
        quality = int(track.emtfQuality())
        pt_code = int(track.emtfPt())
        rels_code = int(track.emtfRels())
        format_checks["prompt_track_count"] += 1
        format_checks["old_vs_current_pt_code_diff"] += (
            prompt_pt_emtf_lut[int(track.modelPtAddress())] != pt_code)
        format_checks["old_vs_current_rels_code_diff"] += (
            rels_model_lut[int(track.modelRelsAddress())] != rels_code)
        format_checks["old_vs_current_quality_diff"] += (
            calc_emtf_quality(True, int(track.modelQual()), int(track.emtfModeV1()),
                              int(track.emtfModeV2())) != quality)
        eta = endcap * calc_eta_from_theta_deg(calc_theta_deg_from_int(track.modelEta()))
        phi = calc_phi_glob_deg_from_loc(calc_phi_loc_deg_from_int(track.modelPhi()), track.sector())
        yield SimpleNamespace(
            endcap=endcap, valid=True, unconstrained=False, algo=0, model_eta=eta, model_phi=phi,
            emtf_quality=quality, parameters_emtf=(pt_code * emtf_pt_eps, rels_code * emtf_rels_eps, 0),
        )


def evaluate(muon, tracks, definition):
    """Keep the original analyzer's trigger decision for each member of a pair."""
    gen = {"gen_bx": muon.bx, "gen_q": muon.q, "gen_pt": muon.pt, "gen_eta_st2": muon.eta_st2}
    if not definition["denominator"](gen):
        return None
    return any(definition["numerator"]({
        "trk_algo": track.algo, "trk_eta": track.model_eta, "trk_qual": track.emtf_quality,
        "trk_pt": track.parameters_emtf[0], "trk_rels": track.parameters_emtf[1],
    }) for track in tracks if track.endcap == muon.endcap)


def summary(rows, lo, hi, threshold, plateau=False, modes=MODES):
    """Count discordant event pairs and report the efficiency of A minus B."""
    prefix = f"{'plateau' if plateau else 'inclusive'}_{threshold}"
    mode_a, mode_b = modes
    field_a, field_b = f"{mode_a}_{prefix}", f"{mode_b}_{prefix}"
    counts = Counter((row[field_a], row[field_b]) for row in rows
                     if lo <= abs(row["eta_st2"]) < hi and row[field_a] is not None)
    n = sum(counts.values())
    a_only, b_only = counts[True, False], counts[False, True]
    discordant = a_only + b_only
    p = min(1., 2. * sum(math.comb(discordant, k) for k in range(min(a_only, b_only) + 1)) / 2**discordant)
    only_a_key, only_b_key = ("on_only", "off_only") if modes == MODES else ("a_only", "b_only")
    return {
        "n": n, mode_a: counts[True, True] + a_only, mode_b: counts[True, True] + b_only,
        only_a_key: a_only, only_b_key: b_only,
        "diff_pp": 100. * (a_only - b_only) / n if n else None, "paired_p": p,
    }


def check_histograms(analyzers, rows):
    """Check event-level pair decisions against the original TEfficiency bin fills."""
    for mode, analyzer in analyzers.items():
        for (threshold, plateau), definition in DEFINITION.items():
            plot = analyzer.eff_vs_eta_st2_plots[definition["name"]].plot
            total_hist = plot.GetTotalHistogram()
            passed_hist = plot.GetPassedHistogram()
            field = f"{mode}_{'plateau' if plateau else 'inclusive'}_{threshold}"
            for bin_number in range(1, len(eta_eff_bins)):
                low, high = eta_eff_bins[bin_number - 1:bin_number + 1]
                selected = [row[field] for row in rows if low <= abs(row["eta_st2"]) < high and
                            row[field] is not None]
                assert total_hist.GetBinContent(bin_number) == len(selected), (mode, field, bin_number)
                assert passed_hist.GetBinContent(bin_number) == sum(selected), (mode, field, bin_number)


def visual_label(x, y, text=None):
    """Put simulation and sample labels above the frame while retaining the ROOT axes."""
    if text is not None:
        return
    pad = ROOT.gPad
    left, top = pad.GetLeftMargin(), 1. - pad.GetTopMargin()
    label = ROOT.TLatex()
    label.SetNDC()
    label.SetTextSize(0.027)
    label.DrawLatex(left, top + 0.019, "#font[62]{#scale[1.3]{CMS}}  #it{Phase-2 Simulation Preliminary}")
    label.SetTextAlign(31)
    label.DrawLatex(1. - pad.GetRightMargin(), top + 0.019, "PU 0, single #mu^{#minus}")


def draw_original(analyzer, outdir, mode, plateau):
    """Call the original eta plotting method and save its native ROOT canvas."""
    outdir.mkdir()
    old_tcanvas, old_label = legacy.TCanvas, legacy.draw_fancy_label
    old_legend, old_line = legacy.TLegend, legacy.TLine
    canvases = []
    decorations = []

    def keep_canvas(name, title):
        canvas = ROOT.TCanvas(f"{name}_{mode}_{int(plateau)}", title, 1250, 1040)
        canvases.append(canvas)
        return canvas

    def keep_legend(*args):
        legend = old_legend(*args)
        decorations.append(legend)
        return legend

    def keep_line(*args):
        line = old_line(*args)
        decorations.append(line)
        return line

    legacy.TCanvas, legacy.draw_fancy_label = keep_canvas, visual_label
    legacy.TLegend, legacy.TLine = keep_legend, keep_line
    cwd = Path.cwd()
    try:
        os.chdir(outdir)
        selected = {DEFINITION[threshold, plateau]["name"] for threshold in THRESHOLDS}
        analyzer.plot_efficiencies(
            "", lambda definition: definition["name"] in selected,
            lambda definition: definition["num_label"], legend_columns=3, eta_st2_plot_en=True,
        )
        canvas, = canvases
        canvas.cd()
        label = ROOT.TLatex()
        label.SetNDC()
        label.SetTextAlign(31)
        label.SetTextSize(.038)
        label.DrawLatex(.92, .375, MODE_TITLES[mode])
        if plateau:
            label.SetTextSize(.027)
            label.DrawLatex(.92, .337, "GEN p_{T} #geq threshold + 4 GeV")
        canvas.Modified()
        canvas.Update()
        canvas.Print("pt_eff_vs_eta_st2.png")
        canvas.Print("pt_eff_vs_eta_st2.pdf")
        canvas.Close()
    finally:
        os.chdir(cwd)
        legacy.TCanvas, legacy.draw_fancy_label = old_tcanvas, old_label
        legacy.TLegend, legacy.TLine = old_legend, old_line


def replay_pair(path):
    """Read ordered modes and module labels from the replay file's EDM branches.

    The ROOT file is opened for metadata only. Older IRPCAB files with fixed
    labels encode the all/rpc pair. Missing or ambiguous labels raise ValueError.
    """
    with ROOT.TFile.Open(str(path), "READ") as root_file:
        events = root_file.Get("Events")
        if not events:
            raise ValueError(f"Missing EDM Events tree in {path}")
        labels = {
            branch.GetName().rstrip(".").rsplit("_", 3)[1]
            for branch in events.GetListOfBranches()
            if branch.GetName().rstrip(".").endswith("__IRPCAB")
        }
    if labels == {"withIRPC", "withoutIRPC"}:
        return IRPC_COMPARISON, ("withIRPC", "withoutIRPC")
    selected = [
        [(mode, label) for mode in ("all", "rpc", "irpc", "none")
         if (label := f"emtf{side}{mode.title()}") in labels]
        for side in "AB"
    ]
    if any(len(matches) != 1 for matches in selected) or selected[0][0][0] == selected[1][0][0]:
        raise ValueError(f"Expected two distinct RPC input modes in {path}, found {sorted(labels)}")
    (mode_a, label_a), (mode_b, label_b) = (matches[0] for matches in selected)
    return (mode_a, mode_b), (label_a, label_b)


def main():
    """Read the two track collections per event, validate pairs and export the results."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", nargs="*", type=Path, help="Paired EMTFtest events.root files")
    parser.add_argument("--replay", nargs="+", type=Path, default=[],
                        help="Paired ROOT files from EMTF_Track_finding.py")
    parser.add_argument("--output", type=Path, required=True, help="New directory for the efficiency outputs")
    args = parser.parse_args()
    inputs = [(p.resolve(strict=True), "DIGI", "simEmtfDigisPhase2", "emtfWithoutIRPC")
              for p in args.inputs]
    if not inputs and not args.replay:
        parser.error("Supply paired EMTFtest inputs or --replay files")
    comparison = IRPC_COMPARISON if inputs else None
    for path in args.replay:
        path = path.resolve(strict=True)
        modes, labels = replay_pair(path)
        if comparison is not None and modes != comparison:
            parser.error(f"{path}: expected replay modes {comparison}, found {modes}")
        comparison = modes
        inputs.append((path, "IRPCAB", *labels))
    modes = MODES if comparison == IRPC_COMPARISON else comparison
    output = args.output.resolve()
    source_tree = (Path(os.environ["CMSSW_BASE"]) / "src").resolve()
    if output == source_tree or source_tree in output.parents:
        parser.error("Keep analysis output outside the CMSSW source tree")
    output.mkdir(parents=True)
    ROOT.gROOT.SetBatch(True)
    ROOT.TH1.AddDirectory(False)
    environment.configure(load_macros_en=False)
    ROOT.gStyle.SetOptTitle(0)
    ROOT.gStyle.SetPadGridX(0)
    ROOT.gStyle.SetPadGridY(0)
    analyzers = {mode: legacy.PtEfficiencyAnalyzer(False, True, False) for mode in modes}
    format_checks = Counter()
    rows = []
    event_ids = set()
    for path, process, *labels in inputs:
        for event in Events(str(path)):
            aux = event.eventAuxiliary().id()
            event_id = int(aux.run()), int(aux.luminosityBlock()), int(aux.event())
            if event_id in event_ids:
                raise ValueError(f"Duplicate event {event_id} in {path}")
            event_ids.add(event_id)
            event.getByLabel(("genParticles", "", "DIGI"), GEN_HANDLE)
            muons = [particle for particle in GEN_HANDLE.product()
                     if abs(particle.pdgId()) == 13 and particle.status() == 1]
            if len(muons) != 1:
                raise ValueError(f"{path}: expected one stable generator muon in {event_id}, found {len(muons)}")
            muon = muon_from_edm(muons[0])
            row = dict(zip(("run", "lumi", "event"), event_id))
            row.update(pt=muon.pt, eta_gen=muon.eta_gen, eta_st2=muon.eta_st2)
            for mode, label in zip(modes, labels):
                tracks = tuple(tracks_from_edm(event, label, process, format_checks))
                analyzers[mode].process_entry(SimpleNamespace(muons=(muon,), emtf_tracks=tracks))
                for (threshold, plateau), definition in DEFINITION.items():
                    key = f"{mode}_{'plateau' if plateau else 'inclusive'}_{threshold}"
                    row[key] = evaluate(muon, tracks, definition)
            rows.append(row)
        print(f"{path.parent.name}/{path.name}: {len(rows)} paired events", flush=True)
    if not rows:
        raise ValueError("No events in the paired input files")
    check_histograms(analyzers, rows)

    results = {"comparison": dict(zip("AB", comparison))}
    intervals = ((1.2, 2.4), (1.8, 2.4), (1.8, 2.0), (2.0, 2.2), (2.2, 2.4))
    for plateau in (False, True):
        results["plateau" if plateau else "inclusive"] = {
            str(threshold): {
                f"{lo:.2f}-{hi:.2f}": summary(rows, lo, hi, threshold, plateau, modes)
                for lo, hi in intervals
            } for threshold in THRESHOLDS
        }
    results["legacy_field_checks"] = dict(format_checks)
    with (output / "paired_events.csv").open("x", newline="") as stream:
        table = csv.DictWriter(stream, fieldnames=list(rows[0]))
        table.writeheader()
        table.writerows(rows)
    with (output / "summary.json").open("x") as stream:
        json.dump(results, stream, indent=2)
    with ROOT.TFile(str(output / "efficiencies.root"), "CREATE") as outfile:
        for mode, analyzer in analyzers.items():
            subdir = outfile.mkdir(mode)
            subdir.cd()
            for definition in DEFINITION.values():
                analyzer.eff_vs_eta_st2_plots[definition["name"]].plot.Write()
            outfile.cd()
    for mode, analyzer in analyzers.items():
        for plateau in (False, True):
            name = f"{mode}_{'plateau' if plateau else 'inclusive'}"
            draw_original(analyzer, output / name, mode, plateau)
    print(json.dumps(results, indent=2))


if __name__ == "__main__":
    main()
