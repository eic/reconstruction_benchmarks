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
#include "eicd/ClusterLayerData.h"
#include "eicd/Cluster3DInfoData.h"
#include "eicd/Cluster2DInfoData.h"

#include "TCanvas.h"
#include "TVector3.h"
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

void set_histo_range(TH1D* h)
{
  double up_fit = h->GetMean() + 5*h->GetStdDev();
  double down_fit = h->GetMean() - 5*h->GetStdDev();
  h->GetXaxis()->SetRangeUser(down_fit,up_fit);
}

std::tuple <double, double, double, double, double, double, double, double> extract_sampling_fraction_parameters(std::string particle_label, std::string E_label)
{
  std::string input_fname = fmt::format("sim_output/rec_emcal_barrel_{}_{}.root", particle_label, E_label);
  ROOT::EnableImplicitMT();
  ROOT::RDataFrame d0("events", input_fname);

  // Thrown Energy [GeV]
  auto Ethr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    auto energy = TMath::Sqrt(p.ps.x * p.ps.x + p.ps.y * p.ps.y + p.ps.z * p.ps.z + p.mass * p.mass);
    return energy;
  };

  // Phi
  auto Phithr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    TVector3 mom(p.ps.x, p.ps.y, p.ps.z);
    return mom.Phi();
  };

  // Theta
  auto Thetathr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    TVector3 mom(p.ps.x, p.ps.y, p.ps.z);
    return mom.Theta();
  };

  // Eta
  auto Etathr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    TVector3 mom(p.ps.x, p.ps.y, p.ps.z);
    return mom.Eta();
  };

  // Reconstructed Energy [GeV]
  auto Erec = [](const std::vector<eic::CalorimeterHitData>& evt) {
    auto total_edep = 0.0;
    for (const auto& i: evt)
      total_edep += i.energy;
    return total_edep;
  };

  // Digitized Energy [GeV]
  auto Edigi = [](const std::vector<eic::RawCalorimeterHitData>& evt) {
    auto amplitude = 0.0;
    for (const auto& i: evt)
      amplitude += i.amplitude;
    return amplitude;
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

  // Avarage theta
  auto EClusInfoImgTheta = [](const std::vector<eic::Cluster3DInfoData>& evt) {
    double THETA = 0;
    int count = 0;
    for (const auto& i: evt){
     THETA += i.polar.theta;
     count++;
    }
    return THETA / count;
  };

  // Avarage Phi
  auto EClusInfoImgPhi = [](const std::vector<eic::Cluster3DInfoData>& evt) {
    double PHI = 0;
    int count = 0;
    for (const auto& i: evt){
     PHI += i.polar.phi;
     count++;
    }
    return PHI / count;
  };

  // Avarage Eta
  auto EClusInfoImgEta = [](const std::vector<eic::Cluster3DInfoData>& evt) {
    double ETA = 0;
    int count = 0;
    for (const auto& i: evt){
     ETA += i.eta;
     count++;
    }
    return ETA / count;
  };

  // Sampling fraction = Esampling / Ethrown
  auto fsam = [](const double sampled, const double thrown) {
    return sampled / thrown;
  };

  // Delta Theta
  auto deltaTheta = [](const double Thetathr, const double Thetarec) {
    return (Thetathr-Thetarec)/Thetathr;
  };

  // Delta Phi
  auto deltaPhi = [](const double Phithr, const double Phirec) {
    return (Phithr-Phirec)/Phithr;
  };

  // Delta Eta
  auto deltaEta = [](const double Etathr, const double Etarec) {
    return (Etathr-Etarec)/Etathr;
  };

  // Define variables
  auto d1 = d0.Define("Ethr", Ethr, {"mcparticles2"})
              .Define("Thetathr", Thetathr, {"mcparticles2"})
              .Define("Phithr", Phithr, {"mcparticles2"})
              .Define("Etathr", Etathr, {"mcparticles2"})
              .Define("ErecImg", Erec, {"RecoEcalBarrelImagingHits"})
              .Define("ErecScFi", Erec, {"EcalBarrelScFiHitsReco"})
              .Define("EdigiImg", Edigi, {"DigiEcalBarrelImagingHits"})
              .Define("EdigiScFi", Edigi, {"EcalBarrelScFiHitsDigi"})
              .Define("NClusterImg", ncluster, {"EcalBarrelImagingClusters"})
              .Define("NClusterScFi", ncluster, {"EcalBarrelScFiClusters"})
              .Define("EClusterImg", Ecluster, {"EcalBarrelImagingClusters"})
              .Define("EClusterScFi", Ecluster, {"EcalBarrelScFiClusters"})
              .Define("fsamRecImg", fsam, {"ErecImg", "Ethr"})
              .Define("fsamRecScFi", fsam, {"ErecScFi", "Ethr"})
              .Define("fsamClusterImg", fsam, {"EClusterImg", "Ethr"})
              .Define("fsamClusterScFi", fsam, {"EClusterScFi", "Ethr"})
              .Define("EClusInfoImgTheta", EClusInfoImgTheta, {"EcalBarrelImagingClustersInfo"})
              .Define("EClusInfoImgPhi", EClusInfoImgPhi, {"EcalBarrelImagingClustersInfo"})
              .Define("EClusInfoImgEta", EClusInfoImgEta, {"EcalBarrelImagingClustersInfo"})
              .Define("DeltaTheta",deltaTheta,{"Thetathr","EClusInfoImgTheta"})
              .Define("DeltaPhi",deltaPhi,{"Phithr","EClusInfoImgPhi"})
              .Define("DeltaEta",deltaEta,{"Etathr","EClusInfoImgEta"});

  // Define Histograms
  auto hEthr = d1.Histo1D({"hEthr", "Thrown Energy; Thrown Energy [GeV]; Events", 100, 0.0, 25.0},"Ethr");
  auto hEdigiImg = d1.Histo1D({"hEdigiImg", "Digi energy deposit; Amplitude [QCD]; Events", 500, 0, 10000000},"EdigiImg");
  auto hErecImg = d1.Histo1D({"hErecImg", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 0.5},"ErecImg");
  auto hEClusterImg = d1.Histo1D({"hEClusterImg", "Cluster Energy; Cluster Energy [GeV]; Events", 200, 0.0, 25.0},"EClusterImg");
  auto hNClusterImg = d1.Histo1D({"hNClusterImg", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterImg");
  auto hfsamImg = d1.Histo1D({"hfsamImg", "Cluster Energy/E true; Cluster Energy/E true; Events", 100, 0.0, 1.5},"fsamClusterImg");
  auto hfsamRecImg = d1.Histo1D({"hfsamRecImg", "Reco Hits Energy/E true; Reco Hits Energy/E true; Events", 50, 0.0, 0.1},"fsamRecImg");

  auto hErecScFi = d1.Histo1D({"hErecScFi", "Reconstructed energy deposit; Energy Deposit [GeV]; Events", 500, 0.0, 15.0},"ErecScFi");
  auto hEdigiScFi = d1.Histo1D({"hEdigiScFi", "Digi energy deposit; Amplitude [QCD]; Events", 1000, 0, 10000000},"EdigiScFi");
  auto hEClusterScFi = d1.Histo1D({"hEClusterScFi", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 25.0},"EClusterScFi");
  auto hNClusterScFi = d1.Histo1D({"hNClusterScFi", "Number of Clusters; # of Clusters; Events", 100, 0.0, 100.0}, "NClusterScFi");
  auto hfsamScFi = d1.Histo1D({"hfsamScFi", "Cluster Energy/E true; Cluster Energy/E true; Events", 100, 0.8, 1.2},"fsamClusterScFi");
  auto hfsamRecScFi = d1.Histo1D({"hfsamRecScFi", "Reco Hits Energy/E true; Reco Hits Energy/E true; Events", 50, 0.0, 0.25},"fsamRecScFi");

  auto d2 = d1.Filter("NClusterImg==1");
  auto hDeltaPhi = d2.Histo1D({"hDeltaPhi", "Phi resolution; (Phi true - Phi reco)/Phi true; Events", 700, -0.1, 0.1},"DeltaPhi");
  auto hDeltaTheta = d2.Histo1D({"hDeltaTheta", "Theta resolution; (Theta true - Theta reco)/Theta true; Events", 700, -0.1, 0.1},"DeltaTheta");
  auto hDeltaEta = d2.Histo1D({"hDeltaEta", "Eta resolution; (Eta true - Eta reco)/Eta true; Events", 700, -3.5, 3.5},"DeltaEta");
  
  // Event Counts
  auto nevents_thrown = d1.Count();
  auto nevents_1cluster = d2.Count();

  std::cout << "Number of Thrown Events: " << (*nevents_thrown) << "\n";
  std::cout << "Number of Events with 1 Cluster: " << (*nevents_1cluster) << "\n";

  // Draw Histograms
  TCanvas* c1 = new TCanvas("c1", "c1", 700, 500);
  c1->SetLogy(1);
  hEthr->GetYaxis()->SetTitleOffset(1.4);
  hEthr->SetLineWidth(2);
  hEthr->SetLineColor(kBlue);
  hEthr->DrawClone();
  save_canvas(c1, "E_thr", E_label, particle_label);

  TCanvas* c2 = new TCanvas("c2", "c2", 1400, 1000);
  c2->Divide(2,2);
  c2->cd(1);
  hEdigiImg->GetYaxis()->SetTitleOffset(1.4);
  hEdigiImg->SetLineWidth(2);
  hEdigiImg->SetLineColor(kBlue);
  hEdigiImg->DrawClone();
  hEdigiImg->SetLineColor(kBlue);
  auto up_fit = hEdigiImg->GetMean() + 5*hEdigiImg->GetStdDev();
  auto down_fit = hEdigiImg->GetMean() - 5*hEdigiImg->GetStdDev();
  hEdigiImg->GetXaxis()->SetRangeUser(0,up_fit);
  c2->cd(2);
  hEdigiScFi->GetYaxis()->SetTitleOffset(1.4);
  hEdigiScFi->SetLineWidth(2);
  hEdigiScFi->SetLineColor(kBlue);
  up_fit = hEdigiScFi->GetMean() + 5*hEdigiScFi->GetStdDev();
  down_fit = hEdigiScFi->GetMean() - 5*hEdigiScFi->GetStdDev();
  hEdigiScFi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hEdigiScFi->DrawClone();
  c2->cd(3);
  hErecImg->GetYaxis()->SetTitleOffset(1.4);
  hErecImg->SetLineWidth(2);
  hErecImg->SetLineColor(kBlue);
  hErecImg->DrawClone();
  up_fit = hErecImg->GetMean() + 5*hErecImg->GetStdDev();
  down_fit = hErecImg->GetMean() - 5*hErecImg->GetStdDev();
  hErecImg->GetXaxis()->SetRangeUser(0,up_fit);
  c2->cd(4);
  hErecScFi->GetYaxis()->SetTitleOffset(1.4);
  hErecScFi->SetLineWidth(2);
  hErecScFi->SetLineColor(kBlue);
  up_fit = hErecScFi->GetMean() + 5*hErecScFi->GetStdDev();
  down_fit = hErecScFi->GetMean() - 5*hErecScFi->GetStdDev();
  hErecScFi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hErecScFi->DrawClone();
  save_canvas(c2, "E_digi_rec", E_label, particle_label);


  TCanvas* c2R = new TCanvas("c2R", "c2R", 1400, 1000);
  c2R->Divide(2,2);
  c2R->cd(1);
  hDeltaPhi->GetYaxis()->SetTitleOffset(1.4);
  hDeltaPhi->SetLineWidth(2);
  hDeltaPhi->SetLineColor(kBlue);
  hDeltaPhi->DrawClone();
  //up_fit = hDeltaPhi->GetMean() + 5*hDeltaPhi->GetStdDev();
  //down_fit = hDeltaPhi->GetMean() - 5*hDeltaPhi->GetStdDev();
  //hDeltaPhi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  c2R->cd(2);
  hDeltaTheta->GetYaxis()->SetTitleOffset(1.4);
  hDeltaTheta->SetLineWidth(2);
  hDeltaTheta->SetLineColor(kBlue);
  //up_fit = hDeltaTheta->GetMean() + 5*hDeltaTheta->GetStdDev();
  //down_fit = hDeltaTheta->GetMean() - 5*hDeltaTheta->GetStdDev();
  //hDeltaTheta->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hDeltaTheta->DrawClone();
  c2R->cd(3);
  hDeltaEta->GetYaxis()->SetTitleOffset(1.4);
  hDeltaEta->SetLineWidth(2);
  hDeltaEta->SetLineColor(kBlue);
  hDeltaEta->DrawClone();
  //up_fit = hDeltaEta->GetMean() + 5*hDeltaEta->GetStdDev();
  //down_fit = hDeltaEta->GetMean() - 5*hDeltaEta->GetStdDev();
  //hDeltaEta->GetXaxis()->SetRangeUser(down_fit,up_fit);
  save_canvas(c2R, "spatial_res", E_label, particle_label);

{
  TCanvas* c3 = new TCanvas("c3", "c3", 1400, 500);
  c3->Divide(2,1);
  c3->cd(1);
  hfsamRecImg->GetYaxis()->SetTitleOffset(1.4);
  hfsamRecImg->SetLineWidth(2);
  hfsamRecImg->SetLineColor(kBlue);
  auto up_fit = hfsamRecImg->GetMean() + 5*hfsamRecImg->GetStdDev();
  auto down_fit = hfsamRecImg->GetMean() - 5*hfsamRecImg->GetStdDev();
  hfsamRecImg->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hfsamRecImg->DrawClone();
  
  c3->cd(2);
  hfsamRecScFi->GetYaxis()->SetTitleOffset(1.4);
  hfsamRecScFi->SetLineWidth(2);
  hfsamRecScFi->SetLineColor(kBlue);
  up_fit = hfsamRecScFi->GetMean() + 5*hfsamRecScFi->GetStdDev();
  down_fit = hfsamRecScFi->GetMean() - 5*hfsamRecScFi->GetStdDev();
  hfsamRecScFi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hfsamRecScFi->DrawClone();
  
  save_canvas(c3, "fsam_digi_rec", E_label, particle_label);
}  
{
  TCanvas* c5 = new TCanvas("c5", "c5", 700, 500);
  hEClusterScFi->GetYaxis()->SetTitleOffset(1.4);
  hEClusterScFi->SetLineWidth(2);
  hEClusterScFi->SetLineColor(kBlue);
  auto up_fit = hEClusterScFi->GetMean() + 5*hEClusterScFi->GetStdDev();
  auto down_fit = hEClusterScFi->GetMean() - 5*hEClusterScFi->GetStdDev();
  hEClusterScFi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hEClusterScFi->DrawClone();
  
  save_canvas(c5, "EClusterSCFi", E_label, particle_label);
}
{
  TCanvas* c6 = new TCanvas("c6", "c6", 700, 500);
  c6->SetLogy(1);
  hEClusterImg->GetYaxis()->SetTitleOffset(1.4);
  hEClusterImg->SetLineWidth(2);
  hEClusterImg->SetLineColor(kBlue);
  auto up_fit = hEClusterImg->GetMean() + 5*hEClusterImg->GetStdDev();
  auto down_fit = hEClusterImg->GetMean() - 5*hEClusterImg->GetStdDev();
  hEClusterImg->GetXaxis()->SetRangeUser(down_fit,up_fit);
  hEClusterImg->DrawClone();
   
  save_canvas(c6, "EClusterImg", E_label, particle_label);
}

  TCanvas* c8 = new TCanvas("c8", "c8", 700, 500);
  hfsamImg->GetYaxis()->SetTitleOffset(1.4);
  hfsamImg->SetLineWidth(2);
  hfsamImg->SetLineColor(kBlue);
  hfsamImg->DrawClone();
  up_fit = hfsamImg->GetMean() + 5*hfsamImg->GetStdDev();
  down_fit = hfsamImg->GetMean() - 5*hfsamImg->GetStdDev();
  if(down_fit <=0 ) down_fit = hfsamImg->GetXaxis()->GetBinUpEdge(1);
  hfsamImg->Fit("gaus", "", "", down_fit, up_fit);
  hfsamImg->GetXaxis()->SetRangeUser(down_fit,up_fit);
  TF1 *gausImg = hfsamImg->GetFunction("gaus");
  gausImg->SetLineWidth(2);
  gausImg->SetLineColor(kRed);    
  double meanImg = gausImg->GetParameter(1);
  double sigmaImg = gausImg->GetParameter(2);
  double meanImg_err = gausImg->GetParError(1);
  double sigmaImg_err = gausImg->GetParError(2);
  save_canvas(c8, "fsamClusterImg", E_label, particle_label);


  TCanvas* c7 = new TCanvas("c7", "c7", 700, 500);
  hfsamScFi->GetYaxis()->SetTitleOffset(1.4);
  hfsamScFi->SetLineWidth(2);
  hfsamScFi->SetLineColor(kBlue);
  hfsamScFi->DrawClone();
  up_fit = hfsamScFi->GetMean() + 5*hfsamScFi->GetStdDev();
  down_fit = hfsamScFi->GetMean() - 5*hfsamScFi->GetStdDev();
  if(down_fit <=0 ) down_fit = hfsamScFi->GetXaxis()->GetBinUpEdge(1);
  hfsamScFi->Fit("gaus", "", "", down_fit, up_fit);
  hfsamScFi->GetXaxis()->SetRangeUser(down_fit,up_fit);
  TF1 *gaus = hfsamScFi->GetFunction("gaus");
  gaus->SetLineWidth(2);
  gaus->SetLineColor(kRed);    
  double meanScFi = gaus->GetParameter(1);
  double sigmaScFi = gaus->GetParameter(2);
  double meanScFi_err = gaus->GetParError(1);
  double sigmaScFi_err = gaus->GetParError(2);
  
  save_canvas(c7, "fsamClusterScFi", E_label, particle_label);
  return std::make_tuple(meanScFi, sigmaScFi, meanScFi_err, sigmaScFi_err, meanImg, sigmaImg, meanImg_err, sigmaImg_err);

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

void fill_graph_error(TGraphErrors gr_fsam, TGraphErrors gr_fsam_res, double fsam, double fsam_res, double fsam_err, double fsam_res_err, double E) {
    gr_fsam.SetPoint(gr_fsam.GetN(),E,100*fsam);
    gr_fsam.SetPointError(gr_fsam.GetN()-1,0., 100*fsam_err);
    gr_fsam_res.SetPoint(gr_fsam_res.GetN(),E,100.0*(fsam_res/fsam));
    auto fsam_res_rel_err = 100.0*(sqrt(pow((fsam_res_err/fsam),2)+pow((fsam_err*fsam_res)/(fsam*fsam),2)));
    gr_fsam_res.SetPointError(gr_fsam_res.GetN()-1,0.,fsam_res_rel_err);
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
    
  TGraphErrors gr_fsamImg(scanned_energies.size());
  TGraphErrors gr_fsamImg_res(scanned_energies.size());
  TGraphErrors gr_fsamScFi(scanned_energies.size());
  TGraphErrors gr_fsamScFi_res(scanned_energies.size());

  for (const auto& E_label : scanned_energies) {
      auto [fsamScFi, fsamScFi_res, fsamScFi_err, fsamScFi_res_err, fsamImg, fsamImg_res, fsamImg_err, fsamImg_res_err] = extract_sampling_fraction_parameters(particle_label, E_label);
      auto E = std::stod(E_label);
      cout << E << " fSam ScFi: " << fsamScFi << " +/- " << fsamScFi_err << endl;

      fill_graph_error(gr_fsamScFi, gr_fsamScFi_res, fsamScFi, fsamScFi_res, fsamScFi_err, fsamScFi_res_err, E);
      fill_graph_error(gr_fsamImg, gr_fsamImg_res, fsamImg, fsamImg_res, fsamImg_err, fsamImg_res_err, E);
  }
    
  TCanvas* c10 = new TCanvas("c10", "c10", 1400, 500);
  c10->Divide(2,1);
  c10->cd(1);
  gr_fsamScFi.SetTitle("ScFi Cluster Energy/E true Scan;True Energy [GeV];Cluster Energy/E true [%]");
  gr_fsamScFi.SetMarkerStyle(20);
  gr_fsamScFi.Fit("pol0", "", "", 2., 10.);
  gr_fsamScFi.Draw("APE");
  c10->cd(2);
  TF1* func_res = new TF1("func_res", "[0]/sqrt(x) + [1]", 0.25, 20.);
  func_res->SetLineWidth(2);
  func_res->SetLineColor(kRed);
  gr_fsamScFi_res.SetTitle("ScFi Energy Resolution;True Energy [GeV];#Delta E/E [%]");
  gr_fsamScFi_res.SetMarkerStyle(20);
  gr_fsamScFi_res.Fit(func_res,"R");
  gr_fsamScFi_res.Draw("APE");
  save_canvas(c10, fmt::format("emcal_barrel_{}_fsamScFi_scan", particle_label));

  TCanvas* c11 = new TCanvas("c11", "c11", 1400, 500);
  c11->Divide(2,1);
  c11->cd(1);
  gr_fsamImg.SetTitle("Img Cluster Energy/E true Scan;True Energy [GeV];Cluster Energy/E true [%]");
  gr_fsamImg.SetMarkerStyle(20);
  gr_fsamImg.Fit("pol0", "", "", 2., 10.);
  gr_fsamImg.Draw("APE");
  c11->cd(2);
  TF1* funcImg_res = new TF1("funcImg_res", "[0]/sqrt(x) + [1]", 0.25, 10.);
  funcImg_res->SetLineWidth(2);
  funcImg_res->SetLineColor(kRed);
  gr_fsamImg_res.SetTitle("Energy Resolution;True Energy [GeV];#Delta E/E [%]");
  gr_fsamImg_res.SetMarkerStyle(20);
  gr_fsamImg_res.Fit(funcImg_res,"R");
  gr_fsamImg_res.Draw("APE");
  save_canvas(c11, fmt::format("emcal_barrel_{}_fsamImg_scan", particle_label));

}

