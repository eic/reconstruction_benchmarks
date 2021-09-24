//////////////////////////////////////////////////////////////
// ZDC detector
// Single Photon dataset
// J. Kim 09/2021
//////////////////////////////////////////////////////////////
#include "HepMC3/GenEvent.h"
#include "HepMC3/Print.h"
#include "HepMC3/ReaderAscii.h"
#include "HepMC3/WriterAscii.h"

#include <TMath.h>
#include <cmath>
#include <iostream>
#include <math.h>
#include <random>
#include <Vector3D.h>
#include <Math/GenVector/RotationY.h>

using namespace HepMC3;
using namespace ROOT::Math;

void gen_zdc_photons(int n_events = 1e6, double e_start = 0.0, double e_end = 30.0, const char* out_fname = "zdc_photon.hepmc") {
  WriterAscii hepmc_output(out_fname);
  int events_parsed = 0;
  GenEvent evt(Units::GEV, Units::MM);

  // Random number generator
  TRandom* r1 = new TRandom();

  // Set polar angle range [rad]
  double theta_min = 0.0;
  double theta_max = 0.004;

  for (events_parsed = 0; events_parsed < n_events; events_parsed++) {
    // FourVector(px,py,pz,e,pdgid,status)
    // status - type 4 is beam
    // pdgid 11 - electron
    // pdgid 2212 - proton
    GenParticlePtr p1 = std::make_shared<GenParticle>(FourVector(0.0, 0.0, 10.0, 10.0), 11, 4);
    GenParticlePtr p2 = std::make_shared<GenParticle>(FourVector(0.0, 0.0, 0.0, 0.938), 2212, 4);

    // Define momentum
    Double_t p        = r1->Uniform(e_start, e_end);
    Double_t phi      = r1->Uniform(0.0, 2.0 * M_PI);
    Double_t theta    = r1->Uniform(theta_min, theta_max);
    Double_t px       = p * std::cos(phi) * std::sin(theta);
    Double_t py       = p * std::sin(phi) * std::sin(theta);
    Double_t pz       = p * std::cos(theta);

    // Rotate the vector in Y by crossing angle -25 mrad when particles are being generated
    ROOT::Math::XYZVector p0 = {px,py,pz};
    ROOT::Math::RotationY r(-0.025);
    auto p_rot = r*p0;

    // FourVector(px,py,pz,e,pdgid,status)
    // status - type 1 is final state
    // pdgid 22 - photon
    GenParticlePtr p3 = std::make_shared<GenParticle>(FourVector(p_rot.x(), p_rot.y(), p_rot.z(), sqrt(p * p)), 22, 1);

    // Create vertex
    GenVertexPtr v1 = std::make_shared<GenVertex>();
    v1->add_particle_in(p1);
    v1->add_particle_in(p2);
    v1->add_particle_out(p3);
    evt.add_vertex(v1);

    if (events_parsed == 0) {
      std::cout << "First event: " << std::endl;
      Print::listing(evt);
    }

    hepmc_output.write_event(evt);
    if (events_parsed % 100 == 0) {
      std::cout << "Event: " << events_parsed << std::endl;
    }
    evt.clear();
  }
  hepmc_output.close();
  std::cout << "Events parsed and written: " << events_parsed << std::endl;
}
