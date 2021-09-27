////////////////////////////////////////
// Read ROOT output file
// Plot variables
// Jihee Kim 09/2021
////////////////////////////////////////

#include "ROOT/RDataFrame.hxx"
#include <iostream>
#include <vector>

#include "dd4pod/Geant4ParticleCollection.h"
#include "dd4pod/CalorimeterHitCollection.h"

#include "TCanvas.h"
#include "TStyle.h"
#include "TGaxis.h"
#include "TPaveStats.h"
#include "TMath.h"
#include "TH1.h"
#include "TF1.h"
#include "TH1D.h"
#include "TVector3.h"

#include "DD4hep/Detector.h"
#include "DDG4/Geant4Data.h"
#include "DDRec/CellIDPositionConverter.h"

using ROOT::RDataFrame;

void analysis_zdc_neutrons(const char* input_fname = "sim_zdc_uniform_neutron.root")
{
  // Setting for graphs
  TStyle* kStyle = new TStyle("kStyle","Kim's Style");
  kStyle->SetOptStat("emr");
  kStyle->SetOptTitle(0);
  kStyle->SetOptFit(1101);
  kStyle->SetStatColor(0);
  kStyle->SetStatW(0.15);
  kStyle->SetStatH(0.10);
  kStyle->SetStatX(0.9);
  kStyle->SetStatY(0.9);
  kStyle->SetStatBorderSize(1);
  kStyle->SetLabelSize(0.045,"xyz");
  kStyle->SetTitleSize(0.045,"xyz");
  kStyle->SetTitleOffset(1.2,"y");
  kStyle->SetLineWidth(2);
  kStyle->SetTitleFont(42,"xyz");
  kStyle->SetLabelFont(42,"xyz");
  kStyle->SetCanvasDefW(700);
  kStyle->SetCanvasDefH(500);
  kStyle->SetCanvasColor(0);
  kStyle->SetPadTickX(1);
  kStyle->SetPadTickY(1);
  kStyle->SetPadGridX(1);
  kStyle->SetPadGridY(1);
  kStyle->SetPadLeftMargin(0.1);
  kStyle->SetPadRightMargin(0.1);
  kStyle->SetPadTopMargin(0.1);
  kStyle->SetPadBottomMargin(0.1);
  TGaxis::SetMaxDigits(3);
  gROOT->SetStyle("kStyle");

  ROOT::EnableImplicitMT();
  ROOT::RDataFrame d0("events", input_fname);

  // Thrown Energy [GeV]
  auto Ethr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    auto energy = TMath::Sqrt(p.ps.x * p.ps.x + p.ps.y * p.ps.y + p.ps.z * p.ps.z + p.mass * p.mass);
    return energy;
  };

  // Theta [mrad]
  auto Thetathr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    TVector3 mom(p.ps.x, p.ps.y, p.ps.z);
    // removing crossing angle
    auto crossing_angle = -0.025; // unit [rad]
    auto sin_term = std::sin(-crossing_angle);
    auto cos_term = std::cos(-crossing_angle);
    auto pz = cos_term * mom.Z() - sin_term * mom.X();
    auto px = sin_term * mom.Z() + cos_term * mom.X();
    TVector3 org_mom(px, mom.Y(), pz);
    return org_mom.Theta()*1000.0;
  };

  // Phi [rad]
  auto Phithr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    TVector3 mom(p.ps.x, p.ps.y, p.ps.z);
    // removing crossing angle
    auto crossing_angle = -0.025; // unit [rad]
    auto s = std::sin(-crossing_angle);
    auto c = std::cos(-crossing_angle);
    auto pz = c*mom.Z() - s*mom.X();
    auto px = s*mom.Z() + c*mom.X();
    TVector3 transmom(px, mom.Y(), pz);
    return transmom.Phi();
  };
  
  // Eta
  auto Etathr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    TVector3 mom(p.ps.x, p.ps.y, p.ps.z);
    // removing crossing angle
    auto crossing_angle = -0.025; // unit [rad]
    auto sin_term = std::sin(-crossing_angle);
    auto cos_term = std::cos(-crossing_angle);
    auto pz = cos_term * mom.Z() - sin_term * mom.X();
    auto px = sin_term * mom.Z() + cos_term * mom.X();
    TVector3 org_mom(px, mom.Y(), pz);
    return org_mom.Eta();
  };  

  // Energy deposition [GeV]
  auto Esim = [](const std::vector<dd4pod::CalorimeterHitData>& evt) {
    auto total_edep = 0.0;
    for (const auto& i: evt)
      total_edep += i.energyDeposit;
    return total_edep;
  };

  // Sampling fraction = Esampling / Ethrown
  auto fsam = [](const double sampled, const double thrown) {
    return sampled / thrown;
  };

  // Define variables
  auto d1 = d0.Define("Ethr",      Ethr,     {"mcparticles"})
              .Define("Thetathr",  Thetathr, {"mcparticles"})
              .Define("Phithr",    Phithr,   {"mcparticles"})
	      .Define("Etathr",    Etathr,   {"mcparticles"})
	      .Define("EsimPbWO4", Esim,     {"ffiZDCPbWO4Hits"})
	      .Define("EsimSiPb",  Esim,     {"ffiZDCSiPbHits"})
	      .Define("EsimSciPb", Esim,     {"ffiZDCScintHits"})
	      .Define("fsamSiPb",  fsam,     {"EsimSiPb","Ethr"})
	      .Define("fsamSciPb", fsam,     {"EsimSciPb","Ethr"})
	      ;

  // Contents in ROOT file
  // Print all available columns' names of the dataset
  std::cout << "columns names: " << std::endl;
  auto colNames = d0.GetColumnNames();
  // Print columns' names
  for (auto &&colName : colNames)
    std::cout << colName << std::endl;
  std::cout << "finished listing columns names!" << std::endl;

  // Define Histograms
  auto hEthr        = d1.Histo1D({"hEthr",        "Thrown Energy; E_{thr} [GeV]; Events",                100, 0.0, 0.3},  "Ethr");
  auto hThetathr    = d1.Histo1D({"hThetathr",    "Thrown Theta; #theta_{thr} [mrad]; Events",           100, 0.0, 5.0},  "Thetathr");
  auto hPhithr      = d1.Histo1D({"hPhithr",      "Thrown Phi; #phi_{thr} [rad]; Events",                100, 0.0, 5.0},  "Phithr");
  auto hEtathr      = d1.Histo1D({"hEtathr",      "Thrown Eta; #eta_{thr}; Events",                      100, 6.0, 15.0}, "Etathr");
  auto hEsimPbWO4   = d1.Histo1D({"hEsimPbWO4",   "Simulated Energy; E_{sim} [GeV]; Events",             100, 0.0, 0.25}, "EsimPbWO4");
  auto hfsamSciPb   = d1.Histo1D({"hfsamSciPb",   "Sampling Fraction; Sampling Fraction; Events",        100, 0.0, 0.1},  "fsamSciPb");
  auto hPhiThetathr = d1.Histo2D({"hPhiThetathr", "Thrown Phi vs Theta; #theta_{thr} [mrad]; #phi_{thr}", 20, 0.0, 5.0, 20, 0.0, 5.0}, 
                  "Thetathr", "Phithr");

  // Event Counts
  auto nevents_thrown = d1.Count();
  std::cout << "Number of Thrown Events: " << (*nevents_thrown) << "\n"; 

  // Draw Histograms
  {
    TCanvas* c1 = new TCanvas("c1", "c1");
    auto h = hEthr->DrawCopy();
    h->SetLineWidth(3);
    h->SetLineColor(kBlue);
    c1->SaveAs("results/far_forward/zdc/zdc_neutron_Ethr.png");
    c1->SaveAs("results/far_forward/zdc/zdc_neutron_Ethr.pdf");
  }
  {
    TCanvas* c2 = new TCanvas("c2", "c2");
    auto h = hThetathr->DrawCopy();
    h->SetLineWidth(3);
    h->SetLineColor(kBlue);
    c2->SaveAs("results/far_forward/zdc/zdc_neutron_Thetathr.png");
    c2->SaveAs("results/far_forward/zdc/zdc_neutron_Thetathr.pdf");
  }
  {
    TCanvas* c3 = new TCanvas("c3", "c3");
    auto h = hPhithr->DrawCopy();
    h->SetLineWidth(3);
    h->SetLineColor(kBlue);
    c3->SaveAs("results/far_forward/zdc/zdc_neutron_Phithr.png");
    c3->SaveAs("results/far_forward/zdc/zdc_neutron_Phithr.pdf");
  }
  {
    TCanvas* c4 = new TCanvas("c4", "c4");
    auto h = hEtathr->DrawCopy();
    h->SetLineWidth(3);
    h->SetLineColor(kBlue);
    c4->SaveAs("results/far_forward/zdc/zdc_neutron_Etathr.png");
    c4->SaveAs("results/far_forward/zdc/zdc_neutron_Etathr.pdf");
  }
  {
    TCanvas* c5 = new TCanvas("c5", "c5");
    c5->SetLogy(1);
    auto h = hEsimPbWO4->DrawCopy();
    h->SetLineColor(kBlue);
    h->SetLineWidth(2);
    c5->SaveAs("results/far_forward/zdc/zdc_neutron_EsimPbWO4.png");
    c5->SaveAs("results/far_forward/zdc/zdc_neutron_EsimPbWO4.pdf");
  }
  {
    TCanvas* c6 = new TCanvas("c6", "c6");
    c6->SetLogy(1);
    auto h = hfsamSciPb->DrawCopy();
    h->SetLineColor(kBlue);
    h->SetLineWidth(2);
    double up_fit   = h->GetMean() + 5*h->GetStdDev();
    double down_fit = h->GetMean() - 5*h->GetStdDev();
    h->Fit("gaus", "", "", down_fit, up_fit);
    h->GetXaxis()->SetRangeUser(0.,up_fit * 1.2);
    TF1 *gaus = h->GetFunction("gaus");
    gaus->SetLineWidth(2);
    gaus->SetLineColor(kRed);
    c6->SaveAs("results/far_forward/zdc/zdc_neutron_fsamSciPb.png");
    c6->SaveAs("results/far_forward/zdc/zdc_neutron_fsamSciPb.pdf");
  }
  {
    TCanvas* c7 = new TCanvas("c7", "c7");
    auto h = hPhiThetathr->DrawCopy("COLZ");
    c7->SaveAs("results/far_forward/zdc/zdc_neutron_PhiThetathr.png");
    c7->SaveAs("results/far_forward/zdc/zdc_neutron_PhiThetathr.pdf");
  }  
}
