// Copyright 2023, Christopher Dilks
// Subject to the terms in the LICENSE file found in the top-level directory.

#pragma once

#include <spdlog/spdlog.h>

#include <edm4hep/MCParticleCollection.h>
#include <edm4hep/utils/kinematics.h>

namespace benchmarks {

  class ChargedParticle {

    public:

      ChargedParticle(std::shared_ptr<spdlog::logger> log) : m_log(log) {};
      ~ChargedParticle() {}

      // accessors
      float GetMomentum() { return m_momentum; };
      int GetPDG()      { return m_pdg;      };
      int GetGeneratorStatus() {return m_generatorstatus;};
      int GetThrown(){return m_thrown;}; 
      // set info from a single MCParticle
      void SetSingleParticle(const edm4hep::MCParticle& mc_part);
      // set info from a (thrown) MCParticle of a collection
      void SetSingleParticle(const edm4hep::MCParticleCollection& mc_parts);

    private:

      // members
      float m_momentum = 0.0;
      int   m_pdg      = 0;
      int   m_generatorstatus=0;
      int   m_thrown  = 0; 
      // logger
      std::shared_ptr<spdlog::logger> m_log;

  };

}
