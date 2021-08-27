#include "ROOT/RDataFrame.hxx"
#include "TCanvas.h"
#include "TH1D.h"
#include "TLegend.h"
#include "TProfile.h"
#include <Math/Vector4D.h>

R__LOAD_LIBRARY(fmt)
#include <fmt/format.h>

#include <iostream>

R__LOAD_LIBRARY(libeicd)
R__LOAD_LIBRARY(libDD4pod)
#include "dd4pod/Geant4ParticleCollection.h"
#include "eicd/ReconstructedParticleCollection.h"

using ROOT::RDataFrame;
using namespace ROOT::VecOps;

std::vector<float> pt(std::vector<dd4pod::Geant4ParticleData> const& in)
{
  std::vector<float> result;
  for (size_t i = 0; i < in.size(); ++i) {
    result.push_back(std::sqrt(in[i].ps.x * in[i].ps.x + in[i].ps.y * in[i].ps.y));
  }
  return result;
}

auto momentum = [](std::vector<ROOT::Math::PxPyPzMVector> const& in) {
  std::vector<double> result;
  for (size_t i = 0; i < in.size(); ++i) {
    result.push_back(in[i].P());
  }
  return result;
};
auto theta = [](std::vector<ROOT::Math::PxPyPzMVector> const& in) {
  std::vector<double> result;
  for (size_t i = 0; i < in.size(); ++i) {
    result.push_back(in[i].Theta() * 180 / M_PI);
  }
  return result;
};
auto fourvec = [](ROOT::VecOps::RVec<dd4pod::Geant4ParticleData> const& in) {
  std::vector<ROOT::Math::PxPyPzMVector> result;
  ROOT::Math::PxPyPzMVector              lv;
  for (size_t i = 0; i < in.size(); ++i) {
    lv.SetCoordinates(in[i].ps.x, in[i].ps.y, in[i].ps.z, in[i].mass);
    result.push_back(lv);
  }
  return result;
};

std::vector<double> p_rec(const std::vector<eic::ReconstructedParticleData>& parts)
{
  std::vector<double> result;
  for (const auto& part : parts) {
    result.push_back(part.momentum);
  }
  return result;
}
std::vector<double> thx(const std::vector<eic::ReconstructedParticleData>& parts)
{
  std::vector<double> result;
  for (const auto& part : parts) {
    result.push_back(atan(part.p.x / part.p.z) * 1000);
  }
  return result;
}
std::vector<double> thy(const std::vector<eic::ReconstructedParticleData>& parts)
{
  std::vector<double> result;
  for (const auto& part : parts) {
    result.push_back(atan(part.p.y / part.p.z) * 1000);
  }
  return result;
}
std::vector<double> theta_colinear(const std::vector<eic::ReconstructedParticleData>& parts, const double xangle)
{
  std::vector<double> result;
  for (const auto& part : parts) {
    // undo the crossing angle for this one so things make more sense
    const double ca = cos(-xangle);
    const double sa = sin(-xangle);
    const double pz = -part.p.x * sa + part.p.z * ca;
    result.push_back(acos(pz / part.momentum) * 1000);
  }
  return result;
}

auto delta_p = [](const std::vector<double>& tracks, const std::vector<double>& thrown) {
  std::vector<double> res;
  for (const auto& p1 : thrown) {
    for (const auto& p2 : tracks) {
      res.push_back(p1 - p2);
    }
  }
  return res;
};

auto delta_p_over_p = [](const std::vector<double>& tracks, const std::vector<double>& thrown) {
  std::vector<double> res;
  for (const auto& p1 : thrown) {
    for (const auto& p2 : tracks) {
      res.push_back((p1 - p2) / p1);
    }
  }
  return res;
};

int rec_ff(const std::string& fname = "athena/rec_ff.root", const std::string& particle = "proton",
           const double xangle = -0.25)
{

  ROOT::EnableImplicitMT();
  ROOT::RDataFrame df("events", fname);

  auto df0 = df.Define("isThrown", "mcparticles2.genStatus == 1")
                 .Define("thrownParticles", "mcparticles2[isThrown]")
                 .Define("xangle", fmt::format("{}", xangle))
                 .Define("thrownP", fourvec, {"thrownParticles"})
                 .Define("p_thrown", momentum, {"thrownP"})
                 .Define("p_rec", p_rec, {"ReconstructedParticles"})
                 .Define("delta_p", delta_p, {"p_rec", "p_thrown"})
                 .Define("delta_p_over_p0", delta_p_over_p, {"p_rec", "p_thrown"})
                 .Define("thx_mrad", thx, {"ReconstructedParticles"})
                 .Define("thy_mrad", thy, {"ReconstructedParticles"})
                 .Define("theta_mrad", theta_colinear, {"ReconstructedParticles", "xangle"});

  auto h_angular = df0.Histo2D({"h_angular", ";#theta_{x} (mrad);#theta_{y} (mrad);", 60, -60, 60, 60, -60, 60},
                               "thx_mrad", "thy_mrad");
  auto h_thetap =
      df0.Histo2D({"h_thetap", ";P (GeV);#theta_{with ion} (mrad);", 60, 0, 100, 60, -60, 60}, "p_rec", "theta_mrad");

  auto c = new TCanvas();

  h_angular->DrawCopy("colz");
  c->SaveAs(fmt::format("results/far_forward/far_forward_angular_{}.png", particle).c_str());
  c->SaveAs(fmt::format("results/far_forward/far_forward_angular_{}.pdf", particle).c_str());

  // -----------------------------------------------
  h_thetap->DrawCopy("colz");
  c->SaveAs(fmt::format("results/far_forward/far_forward_thetap_{}.png", particle).c_str());
  c->SaveAs(fmt::format("results/far_forward/far_forward_thetap_{}.pdf", particle).c_str());

  return 0;
}
