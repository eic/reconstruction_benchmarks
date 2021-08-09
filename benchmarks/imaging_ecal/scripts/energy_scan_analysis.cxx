////////////////////////////////////////
// Read reconstruction ROOT output file
// Plot variables
////////////////////////////////////////

#include "ROOT/RDataFrame.hxx"
#include <iostream>

#include "dd4pod/CalorimeterHitCollection.h"
#include "dd4pod/Geant4ParticleCollection.h"
#include "eicd/CalorimeterHitCollection.h"
#include "eicd/CalorimeterHitData.h"
#include "eicd/ClusterCollection.h"
#include "eicd/ClusterData.h"
#include "eicd/RawCalorimeterHitCollection.h"
#include "eicd/RawCalorimeterHitData.h"

#include "TCanvas.h"
#include "TF1.h"
#include "TH1.h"
#include "TH1D.h"
#include "TMath.h"
#include "TStyle.h"

using ROOT::RDataFrame;
using namespace ROOT::VecOps;

void energy_scan_analysis(const char* input_fname = "sim_output/rec_emcal_barrel_photon_5.root")
{
  // Setting for graphs
  gROOT->SetStyle("Plain");
  gStyle->SetOptFit(1);
  gStyle->SetLineWidth(2);
  gStyle->SetPadTickX(1);
  gStyle->SetPadTickY(1);
  gStyle->SetPadGridX(1);
  gStyle->SetPadGridY(1);
  gStyle->SetPadLeftMargin(0.14);
  gStyle->SetPadRightMargin(0.14);

  ROOT::EnableImplicitMT();
  ROOT::RDataFrame d0("events", input_fname);

  // Thrown Energy [GeV]
  auto Ethr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    auto energy = TMath::Sqrt(p.psx * p.psx + p.psy * p.psy + p.psz * p.psz + p.mass * p.mass);
    return energy;
  };

  // Reconstructed Energy [GeV]
  auto Erec = [](const std::vector<eic::CalorimeterHitData>& evt) {
    auto total_edep = 0.0;
    for (const auto& i: evt)
      total_edep += i.energy;
    return total_edep;
  };

  // Number of Clusters
  auto ncluster = [](const std::vector<eic::ClusterData>& evt) { return (int)evt.size(); };

  // Cluster Energy [GeV]
  auto Ecluster = [](const std::vector<eic::ClusterData>& evt) {
   auto total_edep = 0.0;
    for (const auto& i: evt)
      total_edep += i.energy;
    return total_edep;
  };

  // Sampling fraction = Esampling / Ethrown
  auto fsam = [](const double sampled, const double thrown) {
    return sampled / thrown;
  };

  // Define variables
  auto d1 = d0.Define("Ethr", Ethr, {"mcparticles2"})
                .Define("ErecImg", Erec, {"RecoEcalBarrelHits"})
                .Define("ErecScFi", Erec, {"EcalBarrelScFiHitsReco"})
                .Define("NClusterImg", ncluster, {"EcalBarrelClusters"})
                .Define("NClusterScFi", ncluster, {"EcalBarrelScFiClusters"})
                .Define("EClusterImg", Ecluster, {"EcalBarrelClusters"})
                .Define("EClusterScFi", Ecluster, {"EcalBarrelScFiClusters"})
                .Define("fsamImg", fsam, {"EclusterImg", "Ethr"})
                .Define("fsamScFi", fsam, {"EclusterScFi", "Ethr"});

  // Define Histograms
  auto hEthr = d1.Histo1D({"hEthr", "Thrown Energy; Thrown Energy [GeV]; Events", 100, 0.0, 25.0},"Ethr");
  //auto hNhits =d1.Histo1D({"hNhits", "Number of hits per events; Number of hits; Events", 100, 0.0, 2000.0},"nhits");
  auto hErecImg = d1.Histo1D({"hErecImg", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 0.5},"ErecImg");
  auto hEClusterImg = d1.Histo1D({"hEClusterImg", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 25.0},"EClusterImg");
  auto hNClusterImg = d1.Histo1D({"hNClusterImg", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterImg");
  auto hfsamImg = d1.Histo1D({"hfsamImg", "Sampling Fraction; Sampling Fraction; Events", 800, 0.0, 0.2},"fsamImg");
  auto hErecScFi = d1.Histo1D({"hErecScFi", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 0.5},"ErecScFi");
  auto hEClusterScFi = d1.Histo1D({"hEClusterScFi", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 25.0},"EClusterScFi");
  auto hNClusterScFi = d1.Histo1D({"hNClusterScFi", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterScFi");
  auto hfsamScFi = d1.Histo1D({"hfsamScFi", "Sampling Fraction; Sampling Fraction; Events", 800, 0.0, 0.2},"fsamScFi");


  // Event Counts
  auto nevents_thrown = d1.Count();
  std::cout << "Number of Thrown Events: " << (*nevents_thrown) << "\n";

  // Draw Histograms
  TCanvas* c1 = new TCanvas("c1", "c1", 700, 500);
  c1->SetLogy(1);
  hEthr->GetYaxis()->SetTitleOffset(1.4);
  hEthr->SetLineWidth(2);
  hEthr->SetLineColor(kBlue);
  hEthr->DrawClone();
  c1->SaveAs("results/emcal_barrel_electrons_Ethr.png");
  c1->SaveAs("results/emcal_barrel_electrons_Ethr.pdf");

  TCanvas* c2 = new TCanvas("c2", "c2", 700, 500);
  c2->SetLogy(1);
  hErecImg->GetYaxis()->SetTitleOffset(1.4);
  hErecImg->SetLineWidth(2);
  hErecImg->SetLineColor(kBlue);
  hErecImg->DrawClone();
  c2->SaveAs("results/emcal_barrel_electrons_ErecImg.png");
  c2->SaveAs("results/emcal_barrel_electrons_ErecImg.pdf");

  // TCanvas* c3 = new TCanvas("c3", "c3", 700, 500);
  // c3->SetLogy(1);
  // hErecZ->GetYaxis()->SetTitleOffset(1.4);
  // hErecZ->SetLineWidth(2);
  // hErecZ->SetLineColor(kBlue);
  // hErecZ->DrawClone();
  // c3->SaveAs("results/emcal_electrons_ErecZ.png");
  // c3->SaveAs("results/emcal_electrons_ErecZ.pdf");

  // TCanvas* c4 = new TCanvas("c4", "c4", 700, 500);
  // c4->SetLogy(1);
  // hNCluster->GetYaxis()->SetTitleOffset(1.6);
  // hNCluster->SetLineWidth(2);
  // hNCluster->SetLineColor(kBlue);
  // hNCluster->DrawClone();
  // c4->SaveAs("results/emcal_barrel_electrons_ncluster.png");
  // c4->SaveAs("results/emcal_barrel_electrons_ncluster.pdf");

  TCanvas* c5 = new TCanvas("c5", "c5", 700, 500);
  c5->SetLogy(1);
  hEclusterScFi->GetYaxis()->SetTitleOffset(1.4);
  hEclusterScFi->SetLineWidth(2);
  hEclusterScFi->SetLineColor(kBlue);
  hEclusterScFi->DrawClone();
  c5->SaveAs("results/emcal_barrel_electrons_EclusterScFi.png");
  c5->SaveAs("results/emcal_barrel_electrons_EclusterScFi.pdf");

  // TCanvas* c6 = new TCanvas("c6", "c6", 700, 500);
  // c6->SetLogy(1);
  // hfsam->GetYaxis()->SetTitleOffset(1.4);
  // hfsam->SetLineWidth(2);
  // hfsam->SetLineColor(kBlue);
  // hfsam->Fit("gaus", "", "", 0.01, 0.1);
  // // From emcal_barrel_pions_analysis.cxx
  // // Commented out for now as giving issues with new container (S. Joosten)
  // // hfsam->GetFunction("gaus")->SetLineWidth(2);
  // // hfsam->GetFunction("gaus")->SetLineColor(kRed);
  // hfsam->DrawClone();
  // c6->SaveAs("results/emcal_barrel_electrons_fsam.png");
  // c6->SaveAs("results/emcal_barrel_electrons_fsam.pdf");
}
