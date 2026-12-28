// TrackFinder owns configuration copied from a validated CMSSW parameter set. No event products are read here.
// Construction resolves the firmware input and BX shifts, rejecting incompatible NN options via cms::Exception.
// Collectors consume enabled sources only. Never substitute an offline source for a disabled firmware input.
#ifndef L1Trigger_L1TMuonEndCapPhase2_EMTFConfiguration_h
#define L1Trigger_L1TMuonEndCapPhase2_EMTFConfiguration_h

#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFfwd.h"

namespace emtf::phase2 {

  // Class
  class EMTFConfiguration {
  public:
    // Copy parameters at setup. Do not retain the caller's parameter set or retry an invalid configuration.
    EMTFConfiguration(const edm::ParameterSet&);

    ~EMTFConfiguration();

    // Event configuration
    void update(const edm::Event&, const edm::EventSetup&);

    // Config
    int verbosity_;

    // Validation
    std::string validation_dir_;

    // Neural Network
    std::string prompt_graph_path_;
    std::string displ_graph_path_;
    bool rpc_nn_timing_en_;

    // Trigger
    int min_bx_;
    int max_bx_;
    int bx_window_;

    // Subsystems
    bool csc_en_;
    bool rpc_en_;
    bool irpc_en_;
    bool gem_en_;
    bool me0_en_;
    bool ge0_en_;

    int csc_bx_shift_;
    int rpc_bx_shift_;
    int gem_bx_shift_;
    int me0_bx_shift_;

    edm::InputTag csc_input_;
    bool rpc_firmware_en_;
    edm::InputTag rpc_firmware_input_;
    edm::InputTag gem_input_;
    edm::InputTag me0_input_;
    edm::InputTag ge0_input_;

    // Primitive Selectoin
    bool include_neighbor_en_;
  };
}  // namespace emtf::phase2

#endif  // L1Trigger_L1TMuonEndCapPhase2_EMTFConfiguration_h not defined
