////////////////////////////////////////
// Read reconstruction ROOT output file
// Plot variables
////////////////////////////////////////

#include "ROOT/RDataFrame.hxx"
#include <iostream>
#include <fmt/core.h>

#include "dd4pod/CalorimeterHitCollection.h"
#include "dd4pod/Geant4ParticleCollection.h"
#include "eicd/CalorimeterHitCollection.h"
#include "eicd/CalorimeterHitData.h"
#include "eicd/ClusterCollection.h"
#include "eicd/ClusterData.h"
#include "eicd/RawCalorimeterHitCollection.h"
#include "eicd/RawCalorimeterHitData.h"

#include "TCanvas.h"
#include "TStyle.h"
#include "TMath.h"
#include "TH1.h"
#include "TF1.h"
#include "TH1D.h"
#include "TGraphErrors.h"

#include "DD4hep/Detector.h"
#include "DDG4/Geant4Data.h"
#include "DDRec/CellIDPositionConverter.h"


using ROOT::RDataFrame;
using namespace ROOT::VecOps;

void save_canvas(TCanvas* c, std::string label)
{
  c->SaveAs(fmt::format("results/{}.png",label).c_str());
}

void save_canvas(TCanvas* c, std::string label, double E)
{
  std::string label_with_E = fmt::format("{}_{}", E, label); 
  save_canvas(c, label_with_E);
}
void save_canvas(TCanvas* c, std::string label, std::string E_label)
{
  std::string label_with_E = fmt::format("{}_{}", E_label, label); 
  save_canvas(c, label_with_E);
}
void save_canvas(TCanvas* c, std::string var_label, std::string E_label, std::string particle_label)
{
  std::string label_with_E = fmt::format("{}_emcal_barrel_{}_{}", E_label, particle_label, var_label); 
  save_canvas(c, label_with_E);
}

std::tuple <double, double, double, double> extract_sampling_fraction_parameters(std::string particle_label, std::string E_label)
{
  std::string input_fname = fmt::format("sim_output/rec_emcal_barrel_{}_{}.root", particle_label, E_label);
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
  auto hEClusterImg = d1.Histo1D({"hEClusterImg", "Cluster Energy; Cluster Energy [GeV]; Events", 200, 0.0, 25.0},"EClusterImg");
  auto hNClusterImg = d1.Histo1D({"hNClusterImg", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterImg");
  auto hfsamImg = d1.Histo1D({"hfsamImg", "Cluster Energy/E true; Cluster Energy/E true; Events", 100, 0.0, 1.5},"fsamImg");
  auto hErecScFi = d1.Histo1D({"hErecScFi", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 10.0},"ErecScFi");
  auto hEClusterScFi = d1.Histo1D({"hEClusterScFi", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 25.0},"EClusterScFi");
  auto hNClusterScFi = d1.Histo1D({"hNClusterScFi", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterScFi");
  auto hfsamScFi = d1.Histo1D({"hfsamScFi", "Cluster Energy/E true; Cluster Energy/E true; Events", 100, 0.8, 1.2},"fsamScFi");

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
  TCanvas* c8 = new TCanvas("c8", "c8", 700, 500);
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

{ 
  TCanvas* c7 = new TCanvas("c7", "c7", 700, 500);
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
  save_canvas(c7, "fsamScFi", E_label, particle_label);
  return std::make_tuple(mean, sigma, mean_err, sigma_err);
}

}

std::vector<std::string> read_scanned_energies(std::string input_energies_fname)
{
    std::vector<std::string> scanned_energies;
    std::string E_label;
    ifstream E_file (input_energies_fname);
    if (E_file.is_open())
    {
        while (E_file >> E_label)
        {
            scanned_energies.push_back(E_label);
        }
        E_file.close();
        return scanned_energies;
    }
    else
    {
        std::cout << "Unable to open file " << input_energies_fname << std::endl;
        abort();
    }
}

void emcal_barrel_energy_scan_analysis(std::string particle_label = "electron")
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

  auto scanned_energies = read_scanned_energies(fmt::format("sim_output/emcal_barrel_energy_scan_points_{}.txt", particle_label));
    
  TGraphErrors gr_fsam(scanned_energies.size()-1);
  TGraphErrors gr_fsam_res(scanned_energies.size()-1);

  for (const auto& E_label : scanned_energies) {
      auto [fsam, fsam_res, fsam_err, fsam_res_err] = extract_sampling_fraction_parameters(particle_label, E_label);
      auto E = std::stod(E_label);

      gr_fsam.SetPoint(gr_fsam.GetN(),E,100*fsam);
      gr_fsam.SetPointError(gr_fsam.GetN()-1,0., 100*fsam_err);
      gr_fsam_res.SetPoint(gr_fsam_res.GetN(),E,100.0*(fsam_res/fsam));
      auto fsam_res_rel_err = 100.0*(sqrt(pow((fsam_res_err/fsam),2)+pow((fsam_err*fsam_res)/(fsam*fsam),2)));
      gr_fsam_res.SetPointError(gr_fsam_res.GetN()-1,0.,fsam_res_rel_err);
  }
    
  TCanvas* c10 = new TCanvas("c10", "c10", 700, 500);
  c10->cd();
  gr_fsam.SetTitle("Cluster Energy/E true Scan;True Energy [GeV];Cluster Energy/E true [%]");
  gr_fsam.SetMarkerStyle(20);
  gr_fsam.Fit("pol0", "", "", 2., 20.);
  gr_fsam.Draw("APE");
  save_canvas(c10, fmt::format("emcal_barrel_{}_fsamScFi_scan", particle_label));

  TCanvas* c11 = new TCanvas("c11", "c11", 700, 500);
  c11->cd();
  TF1* func_res = new TF1("func_res", "[0]/sqrt(x) + [1]", 0.25, 20.);
  func_res->SetLineWidth(2);
  func_res->SetLineColor(kRed);
  gr_fsam_res.SetTitle("Energy Resolution;True Energy [GeV];#Delta E/E [%]");
  gr_fsam_res.SetMarkerStyle(20);
  gr_fsam_res.Fit(func_res,"R");
  gr_fsam_res.Draw("APE");
  save_canvas(c11,fmt::format("emcal_barrel_{}_fsamScFi_scan_res", particle_label));

}

