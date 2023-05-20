// Copyright 2023, Christopher Dilks
// Subject to the terms in the LICENSE file found in the top-level directory.

#pragma once

// general
#include <map>
#include <spdlog/spdlog.h>

// ROOT
#include <TVector3.h>

// IRT
#include <IRT/ParametricSurface.h>

// DD4hep
#include <Evaluator/DD4hepUnits.h>

// data model
#include <edm4eic/CherenkovParticleIDCollection.h>
#include <edm4hep/ParticleIDCollection.h>

namespace benchmarks {

  // Tools class, filled with miscellanous helper functions
  class Tools {
    public:

      // -------------------------------------------------------------------------------------
      // physics constants

      // h*c constant, for wavelength <=> energy conversion [GeV*nm]
      // obtained from `dd4hep::h_Planck * dd4hep::c_light / (dd4hep::GeV * dd4hep::nm)`
      static constexpr double HC = 1.239841875e-06;

      // -------------------------------------------------------------------------------------
      // PDG mass lookup

      // local PDG mass database
      // FIXME: cannot use `TDatabasePDG` since it is not thread safe; until we
      // have a proper PDG database service, we hard-code the masses we need;
      // use Tools::GetPDGMass for access
      static std::unordered_map<int,double> GetPDGMasses() {
        return std::unordered_map<int,double>{
          { 11,   0.000510999 },
          { 211,  0.13957     },
          { 321,  0.493677    },
          { 2212, 0.938272    }
        };
      }

      static double GetPDGMass(int pdg) {
        double mass;
        try { mass = GetPDGMasses().at(std::abs(pdg)); }
        catch(const std::out_of_range& e) {
          throw std::runtime_error(fmt::format("RUNTIME ERROR: unknown PDG={} in algorithms/pid/Tools::GetPDGMass",pdg));
        }
        return mass;
      }

      static int GetNumPDGs() { return GetPDGMasses().size(); };

      // -------------------------------------------------------------------------------------
      // binning
      static constexpr int    n_bins         = 100;
      static constexpr int    momentum_bins  = 500;
      static constexpr int    momentum_max   = 70;
      static constexpr int    npe_bins       = 100;
      static constexpr double npe_max        = 100;
      static constexpr int    nphot_max      = 400;
      static constexpr int    theta_bins     = 1500;
      static constexpr double theta_max      = 300;
      static constexpr double thetaResid_max = 100;
      static constexpr int    phi_bins       = 100;

  }; // class Tools
} // namespace benchmarks
