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
                .Define("fsamImg", fsam, {"EClusterImg", "Ethr"})
                .Define("fsamScFi", fsam, {"EClusterScFi", "Ethr"});

  // Define Histograms
  auto hEthr = d1.Histo1D({"hEthr", "Thrown Energy; Thrown Energy [GeV]; Events", 100, 0.0, 25.0},"Ethr");
  //auto hNhits =d1.Histo1D({"hNhits", "Number of hits per events; Number of hits; Events", 100, 0.0, 2000.0},"nhits");
  auto hErecImg = d1.Histo1D({"hErecImg", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 0.5},"ErecImg");
  auto hEClusterImg = d1.Histo1D({"hEClusterImg", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 25.0},"EClusterImg");
  auto hNClusterImg = d1.Histo1D({"hNClusterImg", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterImg");
  auto hfsamImg = d1.Histo1D({"hfsamImg", "Sampling Fraction; Sampling Fraction; Events", 800, 0.5, 1.5},"fsamImg");
  auto hErecScFi = d1.Histo1D({"hErecScFi", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 10.0},"ErecScFi");
  auto hEClusterScFi = d1.Histo1D({"hEClusterScFi", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 25.0},"EClusterScFi");
  auto hNClusterScFi = d1.Histo1D({"hNClusterScFi", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterScFi");
  auto hfsamScFi = d1.Histo1D({"hfsamScFi", "Sampling Fraction; Sampling Fraction; Events", 800, 0.8, 1.2},"fsamScFi");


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

  TCanvas* c2 = new TCanvas("c2", "c2", 700, 500);
  c2->SetLogy(1);
  hErecImg->GetYaxis()->SetTitleOffset(1.4);
  hErecImg->SetLineWidth(2);
  hErecImg->SetLineColor(kBlue);
  hErecImg->DrawClone();
  c2->SaveAs("results/emcal_barrel_electrons_ErecImg.png");

  TCanvas* c3 = new TCanvas("c3", "c3", 700, 500);
  c3->SetLogy(1);
  hErecScFi->GetYaxis()->SetTitleOffset(1.4);
  hErecScFi->SetLineWidth(2);
  hErecScFi->SetLineColor(kBlue);
  hErecScFi->DrawClone();
  c3->SaveAs("results/emcal_barrel_electrons_ErecScFi.png");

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
  hEClusterScFi->GetYaxis()->SetTitleOffset(1.4);
  hEClusterScFi->SetLineWidth(2);
  hEClusterScFi->SetLineColor(kBlue);
  hEClusterScFi->DrawClone();
  c5->SaveAs("results/emcal_barrel_electrons_EclusterScFi.png");

  TCanvas* c6 = new TCanvas("c6", "c6", 700, 500);
  c6->SetLogy(1);
  hEClusterImg->GetYaxis()->SetTitleOffset(1.4);
  hEClusterImg->SetLineWidth(2);
  hEClusterImg->SetLineColor(kBlue);
  hEClusterImg->DrawClone();
  c6->SaveAs("results/emcal_barrel_electrons_EclusterImg.png");

{ 
  TCanvas* c7 = new TCanvas("c7", "c7", 700, 500);
  c7->SetLogy(1);
  hfsamScFi->DrawClone();
  hfsamScFi->GetYaxis()->SetTitleOffset(1.4);
  hfsamScFi->SetLineWidth(2);
  hfsamScFi->SetLineColor(kBlue);
  hfsamScFi->Fit("gaus", "", "", 0.01, 0.1);
  double up_fit = hfsamScFi->GetMean() + 5*hfsamScFi->GetStdDev();
  double down_fit = hfsamScFi->GetMean() - 5*hfsamScFi->GetStdDev();
  if(down_fit <=0 ) down_fit = hfsamScFi->GetXaxis()->GetBinUpEdge(1);
  hfsamScFi->Fit("gaus", "", "", down_fit, up_fit);
  hfsamScFi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  TF1 *gaus = hfsamScFi->GetFunction("gaus");
  gaus->SetLineWidth(2);
  gaus->SetLineColor(kRed);    
  double mean = gaus->GetParameter(1);
  double sigma = gaus->GetParameter(2);
  double mean_err = gaus->GetParError(1);
  double sigma_err = gaus->GetParError(2);
  c7->SaveAs("results/emcal_barrel_electrons_fsamScFi.png");
}

{
  TCanvas* c8 = new TCanvas("c8", "c8", 700, 500);
  c8->SetLogy(1);
  hfsamImg->DrawClone();
  hfsamImg->GetYaxis()->SetTitleOffset(1.4);
  hfsamImg->SetLineWidth(2);
  hfsamImg->SetLineColor(kBlue);
  double up_fit = hfsamImg->GetMean() + 5*hfsamImg->GetStdDev();
  double down_fit = hfsamImg->GetMean() - 5*hfsamImg->GetStdDev();
  if(down_fit <=0 ) down_fit = hfsamImg->GetXaxis()->GetBinUpEdge(1);
  hfsamImg->Fit("gaus", "", "", down_fit, up_fit);
  hfsamImg->GetXaxis()->SetRangeUser(down_fit,up_fit);
  TF1 *gaus = hfsamImg->GetFunction("gaus");
  gaus->SetLineWidth(2);
  gaus->SetLineColor(kRed);    
  double mean = gaus->GetParameter(1);
  double sigma = gaus->GetParameter(2);
  double mean_err = gaus->GetParError(1);
  double sigma_err = gaus->GetParError(2);
  c8->SaveAs("results/emcal_barrel_electrons_fsamImg.png");
}
}
