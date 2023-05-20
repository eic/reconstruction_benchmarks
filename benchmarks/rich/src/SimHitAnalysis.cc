// Copyright 2023, Christopher Dilks
// Subject to the terms in the LICENSE file found in the top-level directory.

#include "SimHitAnalysis.h"

namespace benchmarks {

  // AlgorithmInit
  //---------------------------------------------------------------------------
  void SimHitAnalysis::AlgorithmInit(
      std::shared_ptr<spdlog::logger>& logger
      )
  {
    m_log = logger;

    // initialize histograms
    m_nphot_vs_p = new TH2D("nphot_vs_p", "N_{photons} vs. Thrown Momentum;p [GeV];N_{photons}",
        Tools::momentum_bins, 0, Tools::momentum_max,
        Tools::nphot_max,     0, Tools::nphot_max
        );
    m_nphot_vs_p__transient = new TH1D("nphot_vs_p__transient", "",
        m_nphot_vs_p->GetNbinsX(),
        m_nphot_vs_p->GetXaxis()->GetXmin(),
        m_nphot_vs_p->GetXaxis()->GetXmax()
        );
  }


  // AlgorithmProcess
  //---------------------------------------------------------------------------
  void SimHitAnalysis::AlgorithmProcess(
      const edm4hep::MCParticleCollection&    mc_parts,
      const edm4hep::SimTrackerHitCollection& sim_hits
      )
  {

    // get thrown momentum from a single MCParticle
    auto part = std::make_unique<ChargedParticle>(m_log);
    part->SetSingleParticle(mc_parts);
    auto thrown_momentum = part->GetMomentum();

    // fill 1D thrown momentum histogram `m_nphot_vs_p__transient` for each (pre-digitized) sensor hit
    for(const auto& sim_hit : sim_hits) {
      // FIXME: get thrown momentum from multi-track events; but in this attempt
      // below the parent momentum is not consistent; instead for now we use
      // `thrown_momentum` from truth above
      /*
      auto photon = sim_hit.getMCParticle();
      if(photon.parents_size()>0) thrown_momentum = edm4hep::utils::p(photon.getParents(0));
      */
      m_nphot_vs_p__transient->Fill(thrown_momentum);
    }

    // use `m_nphot_vs_p__transient` results to fill 2D hist `m_nphot_vs_p` for this event
    for(int b=1; b<=m_nphot_vs_p__transient->GetNbinsX(); b++) {
      auto nphot = m_nphot_vs_p__transient->GetBinContent(b);
      if(nphot>0) {
        auto momentum = m_nphot_vs_p__transient->GetBinCenter(b);
        m_nphot_vs_p->Fill(momentum,nphot);
      }
    }

    // clear `m_nphot_vs_p__transient` to be ready for the next event
    m_nphot_vs_p__transient->Reset();

  }


  // AlgorithmFinish
  //---------------------------------------------------------------------------
  void SimHitAnalysis::AlgorithmFinish() {
    // delete transient histograms, so they don't get written
    delete m_nphot_vs_p__transient;
  }

}
