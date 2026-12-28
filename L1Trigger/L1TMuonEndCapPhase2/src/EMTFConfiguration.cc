// Resolve TrackFinder inputs once per configuration. Event data and geometry belong to the collectors and converters.
// The caller retains the parameter set. Invalid NN settings raise cms::Exception. Preserve BX shifts in clock units.
// Disabled firmware excludes both RPC types and never requests an offline product.
#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include <string>

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/Exception.h"

#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFConfiguration.h"

using namespace emtf::phase2;

EMTFConfiguration::EMTFConfiguration(const edm::ParameterSet& pset) {
  verbosity_ = pset.getUntrackedParameter<int>("Verbosity");

  // Validation
  validation_dir_ = pset.getParameter<std::string>("ValidationDirectory");

  // Neural Network
  prompt_graph_path_ = pset.getParameter<std::string>("PromptGraphPath");
  displ_graph_path_ = pset.getParameter<std::string>("DisplacedGraphPath");
  rpc_nn_timing_en_ = pset.getParameter<bool>("RPCNNTimeEnabled");

  // Trigger
  min_bx_ = pset.getParameter<int>("MinBX");
  max_bx_ = pset.getParameter<int>("MaxBX");
  bx_window_ = pset.getParameter<int>("BXWindow");

  // Subsystems
  csc_en_ = pset.getParameter<bool>("CSCEnabled");
  rpc_en_ = pset.getParameter<bool>("RPCEnabled");
  irpc_en_ = pset.getParameter<bool>("IRPCEnabled");
  gem_en_ = pset.getParameter<bool>("GEMEnabled");
  me0_en_ = pset.getParameter<bool>("ME0Enabled");
  ge0_en_ = pset.getParameter<bool>("GE0Enabled");

  csc_bx_shift_ = pset.getParameter<int>("CSCInputBXShift");
  rpc_bx_shift_ = pset.getParameter<int>("RPCInputBXShift");
  gem_bx_shift_ = pset.getParameter<int>("GEMInputBXShift");
  me0_bx_shift_ = pset.getParameter<int>("ME0InputBXShift");

  csc_input_ = pset.getParameter<edm::InputTag>("CSCInput");
  rpc_firmware_en_ = pset.getUntrackedParameter<bool>("RPCFirmwareEnabled", false);
  rpc_firmware_input_ = pset.getUntrackedParameter<edm::InputTag>("RPCFirmwareInput", edm::InputTag());
  if (rpc_nn_timing_en_ && (!rpc_en_ || !rpc_firmware_en_)) {
    throw cms::Exception("Configuration") << "RPCNNTimeEnabled requires RPCEnabled and RPCFirmwareEnabled.";
  }
  if (rpc_en_ && !rpc_firmware_en_) {
    edm::LogWarning("EMTFRPCInput") << "RPCFirmwareEnabled is false. EMTF will skip RPC and iRPC. "
                                    << "Use customise_rpc_firmware or configure RPCFirmwareInput and enable firmware.";
    rpc_en_ = false;
  }
  gem_input_ = pset.getParameter<edm::InputTag>("GEMInput");
  me0_input_ = pset.getParameter<edm::InputTag>("ME0Input");
  ge0_input_ = pset.getParameter<edm::InputTag>("GE0Input");

  // Primitive Selection
  include_neighbor_en_ = pset.getParameter<bool>("IncludeNeighborEnabled");
}

EMTFConfiguration::~EMTFConfiguration() {}

void EMTFConfiguration::update(const edm::Event& i_event, const edm::EventSetup& i_event_setup) {
  // Do Nothing
}
