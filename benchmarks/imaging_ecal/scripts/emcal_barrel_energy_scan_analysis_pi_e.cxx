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
#include "TRandom.h"
#include "TGraphErrors.h"

#include "DD4hep/Detector.h"
#include "DDG4/Geant4Data.h"
#include "DDRec/CellIDPositionConverter.h"


using ROOT::RDataFrame;
using namespace ROOT::VecOps;

struct infoHist1D {
  string name; // histo name
  string column; // column name
  string titles; // histo and axis titles
  int nbins; // Nb of bins
  double x0; // Lower hist limit                        
  double x1; // Upper hist limit                         
};

struct infoHist2D {
  string name; // Plot variable name
  int nbinsx; // Nb of bins in x
  double x0; // Lower hist limit in x                       
  double x1; // Upper hist limit in x
  int nbinsy; // Nb of bins in y
  double y0; // Lower hist limit in y                       
  double y1; // Upper hist limit in y                      
};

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

std::tuple <double, double> extract_sampling_fraction_parameters(std::string E_label)
{
  std::string input_fname_electron = fmt::format("sim_output/rec_emcal_barrel_{}_{}.root", "electron", E_label);
  std::string input_fname_pionm = fmt::format("sim_output/rec_emcal_barrel_{}_{}.root", "pion-", E_label);

  ROOT::EnableImplicitMT();
  ROOT::RDataFrame d0("events", {input_fname_electron, input_fname_pionm});


  auto isElectron = [](std::vector<dd4pod::Geant4ParticleData> const& input){
    return (input[2].pdgID == 11 ? true : false);
  };

  auto isPion = [](std::vector<dd4pod::Geant4ParticleData> const& input){
    return (input[2].pdgID == -211 ? true : false);
  };

  // Thrown Energy [GeV]
  auto Ethr = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    auto energy = TMath::Sqrt(p.ps.x * p.ps.x + p.ps.y * p.ps.y + p.ps.z * p.ps.z + p.mass * p.mass);
    return energy;
  };

  // Thrown Momentum [GeV/c]
  auto momentum = [](std::vector<dd4pod::Geant4ParticleData> const& input) {
    auto p = input[2];
    auto momentum = TMath::Sqrt(p.ps.x * p.ps.x + p.ps.y * p.ps.y + p.ps.z * p.ps.z);
    return momentum;
  };

  // Smeared Momentum [GeV/c]
  auto momentum_smeared = [](const double momentum) {
    TRandom *smear = new TRandom();
    auto sigma_relative = 0.005;
    auto sigma = smear->Gaus(0, sigma_relative*momentum);
    return momentum + sigma;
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

  // E/p
  auto E_over_mom = [](const double E, const double momentum) {
    return E / momentum;
  };

  // Define variables
  auto d1 = d0.Define("Ethr", Ethr, {"mcparticles2"})
              .Define("Mom", momentum, {"mcparticles2"})
              .Define("MomSmeared", momentum_smeared, {"Mom"})
              .Define("ErecImg", Erec, {"RecoEcalBarrelImagingHits"})
              .Define("ErecScFi", Erec, {"EcalBarrelScFiHitsReco"})
              .Define("NClusterImg", ncluster, {"EcalBarrelImagingClusters"})
              .Define("NClusterScFi", ncluster, {"EcalBarrelScFiClusters"})
              .Define("EClusterImg", Ecluster, {"EcalBarrelImagingClusters"})
              .Define("EClusterScFi", Ecluster, {"EcalBarrelScFiClusters"})
              .Define("EoverPClusterScFi", E_over_mom, {"EClusterScFi", "MomSmeared"})
              .Define("EoverPRecoScFi", E_over_mom, {"ErecScFi", "MomSmeared"});

  auto dpions = d1.Filter(isPion, {"mcparticles2"});      
  auto delectrons = d1.Filter(isElectron, {"mcparticles2"});

  enum typeColumns {ethr, mom, momSmeared, eClusterScFi, nClusterScFi, eoverPScFi, eoverPRecScFi, nColumnsToPlot};

  infoHist1D infoHists[nColumnsToPlot];
  infoHists[ethr] = {"hEthr", "Ethr", "Thrown Energy; Thrown Energy [GeV]; Events", 500, 0.0, 11.0};
  infoHists[mom] = {"hMom", "Mom", "Thrown Momentum; Thrown Momentum [GeV/c]; Events", 500, 0.0, 11.0};
  infoHists[momSmeared] = {"hMomSmeared", "MomSmeared", "Thrown Momentum Smeared; Thrown Momentum Smeared [GeV/c]; Events", 500, 0.0, 11.0};
  infoHists[eClusterScFi] = {"hEClusterScFi", "EClusterScFi", "Cluster Energy; Cluster Energy [GeV]; Events", 500, 0.0, 11.0};
  infoHists[nClusterScFi] = {"hNClusterScFi", "NClusterScFi", "Number of Clusters; # of Clusters; Events", 10, 0, 10};
  infoHists[eoverPScFi] = {"hEoverPScFi", "EoverPClusterScFi", "Cluster Energy/Momentum; Cluster Energy/Momentum; Events", 480, 0., 1.2};
  infoHists[eoverPRecScFi] = {"hEoverPScFi", "EoverPRecoScFi", "Reco Hits Energy/Momentum; Reco Hits Energy/Momentum; Events", 500, 0.0, 0.25};

  // Define and draw Histograms
  for(int col=0; col<nColumnsToPlot; col++){
    auto infoHist = infoHists[col];
    auto helectron = delectrons.Histo1D({fmt::format("{}_electron",infoHist.name).c_str(), infoHist.titles.c_str(), infoHist.nbins, infoHist.x0, infoHist.x1},infoHist.column.c_str());
    auto hpion = dpions.Histo1D({fmt::format("{}_pion",infoHist.name).c_str(), infoHist.titles.c_str(), infoHist.nbins, infoHist.x0, infoHist.x1},infoHist.column.c_str());

    auto c = new TCanvas(fmt::format("c{}",infoHist.column).c_str(), fmt::format("c{}",infoHist.column).c_str(), 700, 500);
    helectron->GetYaxis()->SetTitleOffset(1.4);
    helectron->SetLineWidth(2);
    helectron->SetLineColor(kBlue);
    helectron->DrawClone();
    hpion->SetLineColor(kRed);
    hpion->DrawClone("same");
    save_canvas(c, infoHist.column.c_str(), E_label, "electron_pion");

    // Define efficiency cut
    auto requested_efficiency = 0.95;
    if(col == eoverPScFi || col == eoverPRecScFi) {
      auto nbins = helectron->GetXaxis()->GetNbins();
      auto integral_helectron = helectron->Integral();
      auto ngen_helectron = delectrons.Count();
      std::cout << infoHists[col].name << ": Thrown electron events: " << (*ngen_helectron) << " Histo integral: " << integral_helectron << std::endl;
      auto efficiency_cut_bin = 0;
      for(int bin=1; bin<=nbins;bin++){
        auto inegral_helectron_bin = helectron->Integral(1,bin);
        auto efficiency = 1. - inegral_helectron_bin/(*ngen_helectron); 
        if(efficiency > requested_efficiency) continue;
        else{
          efficiency_cut_bin = bin-1;
          break;
        }
      }
      std::cout << "efficiency cut bin: " << efficiency_cut_bin << " cut value: " << helectron->GetXaxis()->GetBinCenter(efficiency_cut_bin)
      << " efficiency: " << 1. - (helectron->Integral(1,efficiency_cut_bin))/(*ngen_helectron) << std::endl;
      auto ngen_hpion = dpions.Count();
      auto pion_suppresion = (*ngen_hpion)/hpion->Integral(efficiency_cut_bin, nbins);
      std::cout << "pion supression: " << pion_suppresion << " gen pions: " << (*ngen_hpion) << " after cut: " << hpion->Integral(efficiency_cut_bin, nbins) << std::endl;
    }

  }

  auto nlayers = 20;
  enum typeLayerColumns {erecScFi, erecImg, nhitsScFi, nhitsImg, nLayerColumnsToPlot};
  std::string cname[nLayerColumnsToPlot] = {"ErecScFi_layer", "ErecImg_layer", "nhitsScFi_layer", "nhitsImg_layer"}; 
  TCanvas *clayer[nLayerColumnsToPlot];
  for(int col=0; col<nLayerColumnsToPlot; col++){
    clayer[col] = new TCanvas(fmt::format("clayer{}",col).c_str(),fmt::format("clayer{}",col).c_str(),1250, 1000);
    clayer[col]->Divide(4,5);
  }

  for(int layer = 1; layer < nlayers + 1; layer++) {

    std::cout << "Layer to process: " << layer << std::endl;  

    // Energy reconstructed per layer
    auto ERecInLayer = [=](const std::vector<eic::CalorimeterHitData>& evt) {
      auto layer_edep = 0.0;
      for (const auto& i: evt) {
        if (i.layer == layer) {
          layer_edep += i.energy;
        }
      }
      return layer_edep;
    };

    // Hits reconstructed per layer
    auto nhitsInLayer = [=](const std::vector<eic::CalorimeterHitData>& evt) {
      auto nhits = 0;
      for (const auto& i: evt) {
        if (i.layer == layer) {
          nhits++;
        }
      }
      return nhits;
    };

    // dE up to the layer
    auto ERecUpToLayer = [=](const std::vector<eic::CalorimeterHitData>& evt) {
      double edep = 0.0;
      for (const auto& i: evt){
        if (i.layer < layer+1){edep += i.energy;}
      }
      return edep;
    };  

    auto d2 = d0.Define(fmt::format("ErecImg_layer_{}",layer).c_str(), ERecInLayer, {"RecoEcalBarrelImagingHits"})
                .Define(fmt::format("ErecScFi_layer_{}",layer).c_str(), ERecInLayer, {"EcalBarrelScFiHitsReco"})
                .Define(fmt::format("Erec_layer_{}",layer).c_str(), fmt::format("ErecImg_layer_{}+ErecScFi_layer_{}",layer,layer).c_str())
                .Define(fmt::format("nhitsImg_layer_{}",layer).c_str(), nhitsInLayer, {"RecoEcalBarrelImagingHits"})
                .Define(fmt::format("nhitsScFi_layer_{}",layer).c_str(), nhitsInLayer, {"EcalBarrelScFiHitsReco"})
                .Define(fmt::format("ErecSumImg_layer_{}",layer).c_str(), ERecUpToLayer, {"RecoEcalBarrelImagingHits"})
                .Define(fmt::format("ErecSumScFi_layer_{}",layer).c_str(), ERecUpToLayer, {"EcalBarrelScFiHitsReco"});

    auto dpionslayer = d2.Filter(isPion,{"mcparticles2"});      
    auto delectronslayer = d2.Filter(isElectron,{"mcparticles2"});

    infoHist1D infoLayerHists[nLayerColumnsToPlot];

    infoLayerHists[erecImg] = {fmt::format("hErecImg_layer_{}",layer), fmt::format("ErecImg_layer_{}",layer), fmt::format("Energy Deposit in layer {}; Energy Deposit [Gev]; Events",layer), 200, 0.0, 0.04};
    infoLayerHists[erecScFi] = {fmt::format("hErecScFi_layer_{}",layer), fmt::format("ErecScFi_layer_{}",layer), fmt::format("Energy Deposit in layer {}; Energy Deposit [Gev]; Events",layer), 200, 0.0, 0.1};
    infoLayerHists[nhitsImg] = {fmt::format("hnhitsImg_layer_{}_el",layer), fmt::format("nhitsImg_layer_{}",layer), fmt::format("Number of Reconstructed Hits in layer (); Number of hits; Events",layer), 500, 0, 500};
    infoLayerHists[nhitsScFi] = {fmt::format("hnhitsScFi_layer_{}_el",layer), fmt::format("nhitsScFi_layer_{}",layer), fmt::format("Number of Reconstructed Hits in layer (); Number of hits; Events",layer), 500, 0, 500};
    
    for(int col=0; col<nLayerColumnsToPlot; col++){
      auto infoHist = infoLayerHists[col];
      auto helectron = delectronslayer.Histo1D({fmt::format("{}_electron",infoHist.name).c_str(), infoHist.titles.c_str(), infoHist.nbins, infoHist.x0, infoHist.x1},infoHist.column.c_str());
      auto hpion = dpionslayer.Histo1D({fmt::format("{}_pion",infoHist.name).c_str(), infoHist.titles.c_str(), infoHist.nbins, infoHist.x0, infoHist.x1},infoHist.column.c_str());
    
      clayer[col]->cd(layer);
      gPad->SetLogy();
      helectron->GetYaxis()->SetTitleOffset(1.4);
      helectron->SetLineWidth(2);
      helectron->SetLineColor(kBlue);
      helectron->DrawClone();
      auto up_range = helectron->GetMean() + 3*helectron->GetStdDev();
      auto down_range = helectron->GetMean() - 3*helectron->GetStdDev();
      // h->SetLineWidth(2);
      // h->SetLineColor(kBlue);
    
      helectron->GetXaxis()->SetRange(helectron->GetXaxis()->GetBinUpEdge(1), up_range); // skip 0th bin 
      hpion->SetLineColor(kRed);
      hpion->DrawClone("same");

      // auto h = hEsim_layer->DrawCopy();


      // auto mean_layer = h->GetMean();
      // auto rms_layer = h->GetStdDev();
      // h->GetXaxis()->SetRange(); // reset the range
      // h->GetXaxis()->SetRangeUser(0.,up_range);

      // auto no_edep = (h->GetBinContent(1)/h->GetEntries())*100;  
      // gr_no_edep.SetPoint(gr_no_edep.GetN(),layer,no_edep);
      // gr_edep_mean.SetPoint(gr_edep_mean.GetN(),layer, mean_layer);
      // gr_edep_mean.SetPointError(gr_edep_mean.GetN()-1,0, rms_layer);
    }
  }
  for(int col=0; col<nLayerColumnsToPlot; col++) save_canvas(clayer[col], cname[col] , E_label, "electron_pion");
  
  
  // Event Counts
  auto nevents_thrown = delectrons.Count();
  std::cout << "Number of Thrown Electron Events: " << (*nevents_thrown) << "\n";

  return std::make_tuple(0., 0.);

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

void emcal_barrel_energy_scan_analysis_pi_e(std::string particle_label = "electron")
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
    
  // TGraphErrors gr_fsamImg(scanned_energies.size()-1);
  // TGraphErrors gr_fsamImg_res(scanned_energies.size()-1);
  // TGraphErrors gr_fsamScFi(scanned_energies.size()-1);
  // TGraphErrors gr_fsamScFi_res(scanned_energies.size()-1);

  for (const auto& E_label : scanned_energies) {
      auto [pi_sup, pi_sum_rec] = extract_sampling_fraction_parameters(E_label);
      auto E = std::stod(E_label);

      // fill_graph_error(gr_fsamScFi, gr_fsamScFi_res, fsamScFi, fsamScFi_res, fsamScFi_err, fsamScFi_res_err, E);
      // fill_graph_error(gr_fsamImg, gr_fsamImg_res, fsamImg, fsamImg_res, fsamImg_err, fsamImg_res_err, E);
  }
    
  // TCanvas* c10 = new TCanvas("c10", "c10", 1400, 500);
  // c10->cd(1);
  // gr_fsamScFi.SetTitle("ScFi Cluster Energy/E true Scan;True Energy [GeV];Cluster Energy/E true [%]");
  // gr_fsamScFi.SetMarkerStyle(20);
  // gr_fsamScFi.Fit("pol0", "", "", 2., 20.);
  // gr_fsamScFi.Draw("APE");
  // c10->cd(2);
  // TF1* func_res = new TF1("func_res", "[0]/sqrt(x) + [1]", 0.25, 20.);
  // func_res->SetLineWidth(2);
  // func_res->SetLineColor(kRed);
  // gr_fsamScFi_res.SetTitle("ScFi Energy Resolution;True Energy [GeV];#Delta E/E [%]");
  // gr_fsamScFi_res.SetMarkerStyle(20);
  // gr_fsamScFi_res.Fit(func_res,"R");
  // gr_fsamScFi_res.Draw("APE");
  // save_canvas(c10, fmt::format("emcal_barrel_{}_fsamScFi_scan", particle_label));

  // TCanvas* c11 = new TCanvas("c11", "c11", 1400, 500);
  // c11->cd(1);
  // gr_fsamImg.SetTitle("Img Cluster Energy/E true Scan;True Energy [GeV];Cluster Energy/E true [%]");
  // gr_fsamImg.SetMarkerStyle(20);
  // gr_fsamImg.Fit("pol0", "", "", 2., 20.);
  // gr_fsamImg.Draw("APE");
  // c11->cd(2);
  // TF1* funcImg_res = new TF1("funcImg_res", "[0]/sqrt(x) + [1]", 0.25, 20.);
  // funcImg_res->SetLineWidth(2);
  // funcImg_res->SetLineColor(kRed);
  // gr_fsamImg_res.SetTitle("Energy Resolution;True Energy [GeV];#Delta E/E [%]");
  // gr_fsamImg_res.SetMarkerStyle(20);
  // gr_fsamImg_res.Fit(funcImg_res,"R");
  // gr_fsamImg_res.Draw("APE");
  // save_canvas(c11, fmt::format("emcal_barrel_{}_fsamImg_scan", particle_label));

}

