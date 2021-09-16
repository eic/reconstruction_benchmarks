#include "ROOT/RDataFrame.hxx"
#include "TCanvas.h"
#include "TLegend.h"
#include "TH1D.h"
#include "TProfile.h"

#include <iostream>

R__LOAD_LIBRARY(libeicd.so)
R__LOAD_LIBRARY(libDD4pod.so)
#include "dd4pod/TrackerHitCollection.h"
#include "dd4pod/TrackerHitData.h"
#include "dd4pod/Geant4ParticleCollection.h"
#include "eicd/TrackParametersCollection.h"
#include "eicd/ClusterCollection.h"
#include "eicd/ClusterData.h"
#include "eicd/TrackerHitCollection.h"

using ROOT::RDataFrame;
using namespace ROOT::VecOps;


double local_x_offset_station_1 = -833.3878326;
double local_x_offset_station_2 = -924.342804;
double local_x_slope_offset = -0.00622147;
double local_y_slope_offset = -0.0451035;
double crossingAngle  = -0.025; //radians
double _NOM_MOMENTUM_ = 275.0; //GeV

double base = 2000.0; //2m distance between stations

//define transfer matrices here – two 2x2 matrices for x and y – only valid for the Roman Pots – NOT OMD!!

double aXRP[2][2] = {{2.102403743, 29.11067626}, {0.186640381, 0.192604619}}; 
double aYRP[2][2] = {{0.0000159900, 3.94082098}, {0.0000079946, -0.1402995}}; 
  


auto p_track = [](std::vector<eic::TrackParametersData> const& in) {
  std::vector<double> result;
  for (size_t i = 0; i < in.size(); ++i) {
    result.push_back(std::abs(1.0/(in[i].qOverP)));
  }
  return result;
};


std::vector<float> pt (std::vector<dd4pod::Geant4ParticleData> const& in){
  std::vector<float> result;
  for (size_t i = 0; i < in.size(); ++i) {
    result.push_back(std::sqrt(in[i].ps.x * in[i].ps.x + in[i].ps.y * in[i].ps.y));
  }
  return result;
}

auto momentum = [](std::vector<ROOT::Math::PxPyPzMVector> const& in) {
  std::vector<double> result;
  for (size_t i = 0; i < in.size(); ++i) {
   result.push_back(in[i].E());
  }
  return result;
};
auto theta = [](std::vector<ROOT::Math::PxPyPzMVector> const& in) {
  std::vector<double> result;
  ROOT::Math::PxPyPzMVector transFourVect;
  for (size_t i = 0; i < in.size(); ++i) {
    Double_t s = std::sin(-crossingAngle);
    Double_t c = std::cos(-crossingAngle);
    Double_t zz = in[i].Pz();
    Double_t xx = in[i].Px();
    Double_t pz = c*zz - s*xx;
    Double_t px = s*zz + c*xx;
    transFourVect.SetPxPyPzE(px, in[i].Py(), pz, in[i].E());

    result.push_back(transFourVect.Theta()*1000);
  }
  return result;
};
auto fourvec = [](ROOT::VecOps::RVec<dd4pod::Geant4ParticleData> const& in) {
  std::vector<ROOT::Math::PxPyPzMVector> result;
  ROOT::Math::PxPyPzMVector lv;
  for (size_t i = 0; i < in.size(); ++i) {
    lv.SetCoordinates(in[i].ps.x, in[i].ps.y, in[i].ps.z, in[i].mass);
    result.push_back(lv);
  }
  return result;
};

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
      res.push_back((p1 - p2)/p1);
    }
  }
  return res;
};

auto local_position = [](const std::vector<dd4pod::TrackerHitData>& hits) {
    std::vector<std::array<double, 2>> result;
    for (const auto& h : hits) {
      // The actual hit position:
      auto pos0 = (h.position);
      auto pidCode = h.g4ID;
      if(pidCode == 1){
        result.push_back({pos0.x - local_x_offset_station_1, pos0.y});
        break;  
      } //roughly isolate to first layer
    }
    return result;
  };

auto x_pos = [](const std::vector<std::array<double, 2>>& xypos) {
    std::vector<double> result;
    for (const auto& h : xypos) {
      result.push_back(h.at(0));
    }
    return result;
  };
  auto y_pos = [](const std::vector<std::array<double, 2>>& xypos) {
    std::vector<double> result;
    for (auto h : xypos) {
      result.push_back(h.at(1));
    }
    return result;
  };


auto delta_pT_RP = [](std::vector<ROOT::Math::PxPyPzMVector> const& in, const std::vector<dd4pod::TrackerHitData>& hits) {
    std::vector<double> result;

    bool hasHitLayer1 = false;
    bool hasHitLayer2 = false;
    double_t hit0x = 0.0; 
    double_t hit1x = 0.0; 
    double_t hit0y = 0.0; 
    double_t hit1y = 0.0;

    int eventReset = 0;
    double hitx[100];
    double hity[100];
    double hitz[100];

    for (const auto& h : hits) {
      // The actual hit position:
      auto pos0 = (h.position);
      auto mom0 = h.momentum;
      auto pidCode = h.g4ID;
      auto eDep = h.energyDeposit;
      
      //std::cout << "Hit Information: " << "x = " << pos0.x << "  y = " << pos0.y << " z = " << pos0.z << " PID = " << pidCode << endl;
      //std::cout << "Mom. Information: " << "Px = " << mom0.x << "  Py = " << mom0.y << " Pz = " << mom0.z << " E Dep. = " << eDep <<  endl;

      if(pidCode != 1){continue;}

      if(eventReset < 2) {hitx[eventReset] = pos0.x - local_x_offset_station_1;}
      else{hitx[eventReset] = pos0.x - local_x_offset_station_2;}
      
      hity[eventReset] = pos0.y;
      hitz[eventReset] = pos0.z;      

      
      cout << "good hit counter = " << eventReset << endl;
      std::cout << "Hit Information: " << "x = " << hitx[eventReset] << "  y = " << hity[eventReset] << " z = " << pos0.z << " PID = " << pidCode; 
      std::cout << " E Dep. = " << eDep <<  endl;
      eventReset++;
      
      
    }

    if(eventReset == 4){
      double aXRPinv[2][2];
      double aYRPinv[2][2];


      double det = aXRP[0][0]*aXRP[1][1] - aXRP[0][1]*aXRP[1][0];
      
      aXRPinv[0][0] =  aXRP[1][1]/det;
      aXRPinv[0][1] = -aXRP[0][1]/det;
      aXRPinv[1][0] = -aXRP[1][0]/det;
      aXRPinv[1][1] =  aXRP[0][0]/det;

      det = aYRP[0][0]*aYRP[1][1] - aYRP[0][1]*aYRP[1][0];
      aYRPinv[0][0] =  aYRP[1][1]/det;
      aYRPinv[0][1] = -aYRP[0][1]/det;
      aYRPinv[1][0] = -aYRP[1][0]/det;
      aYRPinv[1][1] =  aYRP[0][0]/det;

      //extract hit, subtract orbit offset – this is to get the hits in the coordinate system of the orbit trajectory
      double XL[2], YL[2];

      XL[0] = hitx[0]; YL[0] = hity[0];
      XL[1] = hitx[2]; YL[1] = hity[2];
      
      std::cout << "deltaZ(outer) = " << hitz[2] - hitz[0] << endl;

      double Xrp[2], Xip[2]; Xrp[0] = XL[1]; Xrp[1] = (1000*(XL[1] - XL[0])/(hitz[3] - hitz[0])) - local_x_slope_offset; //- _SX0RP_;
      double Yrp[2], Yip[2]; Yrp[0] = YL[1]; Yrp[1] = (1000*(YL[1] - YL[0])/(hitz[3] - hitz[0])) - local_y_slope_offset; //- _SY0RP_;

      Xip[0] = Xip[1] = 0.0;
      Yip[0] = Yip[1] = 0.0;

      //use the hit information and calculated slope at the RP + the transfer matrix inverse to calculate the Polar Angle and deltaP at the IP

      for(unsigned i0=0; i0<2; i0++){
          for(unsigned i1=0; i1<2; i1++){
              Xip[i0] += aXRPinv[i0][i1]*Xrp[i1];
              Yip[i0] += aYRPinv[i0][i1]*Yrp[i1];
          }
      }

      //convert polar angles to radians
      double rsx = Xip[1]/1000., rsy = Yip[1]/1000.; 

      //calculate momentum magnitude from measured deltaP – using thin lens optics.
      double p = _NOM_MOMENTUM_*(1 + 0.01*Xip[0]); 
      double norm = std::sqrt(1.0 + rsx*rsx + rsy*rsy);

      std::cout << "Momentum norm = " << norm << endl;

      double prec[3]; 
      prec[0] = p*rsx/norm; 
      prec[1] = p*rsy/norm; 
      prec[2] = p/norm;

      double pT_reco = std::sqrt(prec[0]*prec[0] + prec[1]*prec[1]);
      double p_reco = std::sqrt(prec[0]*prec[0] + prec[1]*prec[1] + prec[2]*prec[2]);

      //std:cout << "MC Momentum = " << in[i].P() << " Reco Momentum = " << p_reco << endl; 

      ROOT::Math::PxPyPzMVector transFourVect;
      for (size_t i = 0; i < in.size(); ++i) {
        Double_t s = std::sin(-crossingAngle);
        Double_t c = std::cos(-crossingAngle);
        Double_t zz = in[i].Pz();
        Double_t xx = in[i].Px();
        Double_t pz = c*zz - s*xx;
        Double_t px = s*zz + c*xx;
        transFourVect.SetPxPyPzE(px, in[i].Py(), pz, in[i].E());
        result.push_back(transFourVect.Pt() - pT_reco);
        std::cout << "MC Momentum = " << transFourVect.P() << " Reco Momentum = " << p_reco << endl;
        std::cout << "MC Px  = " << transFourVect.Px() << " Reco Px = " << prec[0] << endl;
        std::cout << "MC Py  = " << transFourVect.Py() << " Reco Py = " << prec[1] << endl;
      }
    }

    
    return result;
  };

int hits_far_forward_protons(const char* fname = "sim_far_forward_protons.root")
{

  

 

  ROOT::EnableImplicitMT();
  ROOT::RDataFrame df("events", fname);

  

  auto df0 = df.Define("isThrown", "mcparticles.genStatus == 1")
                 .Define("thrownParticles", "mcparticles[isThrown]")
                 .Define("thrownP", fourvec, {"thrownParticles"})
                 .Define("p_thrown", momentum, {"thrownP"})
                 .Define("theta_thrown", theta, {"thrownP"})
                 .Define("theta0", "theta_thrown[0]")
                 //.Define("nTracks", "outputTrackParameters.size()")
                 //.Define("p_track", p_track, {"outputTrackParameters"})
                 //.Define("p_track1", p_track, {"outputTrackParameters1"})
                 //.Define("p_track2", p_track, {"outputTrackParameters2"})
                 //.Define("delta_p0",delta_p, {"p_track", "p_thrown"})
                 //.Define("delta_p1",delta_p, {"p_track1", "p_thrown"})
                 ////.Define("delta_p2",delta_p, {"p_track2", "p_thrown"})
                 //.Define("delta_p_over_p0",delta_p_over_p, {"p_track", "p_thrown"})
                 //.Define("delta_p_over_p1",delta_p_over_p, {"p_track1", "p_thrown"})
                 //.Define("delta_p_over_p2",delta_p_over_p, {"p_track2", "p_thrown"})
                 //.Define("N_VtxBarrelHits",[](std::vector<eic::TrackerHitData> hits) { return hits.size();},{"VertexBarrelRecHits"})
                 .Define("N_BarrelHits", [](std::vector<dd4pod::TrackerHitData> hits) { return hits.size();}, {"TrackerBarrelHits"})
                 .Define("N_EndcapHits", [](std::vector<dd4pod::TrackerHitData> hits) { return hits.size();}, {"TrackerEndcapHits"})
                 //.Define("N_OMD_hits", [](std::vector<dd4pod::TrackerHitData> hits) { return hits.size();}, {"ForwardOffMTrackerHits"})
                 //.Define("N_RP_hits", [](std::vector<dd4pod::TrackerHitData> hits) { return hits.size();}, {"ForwardRomanPotsHits"})
                 .Define("xy_hit_pos", local_position, {"ForwardRomanPotHits"})
                 .Define("x_pos", x_pos, {"xy_hit_pos"})
                 .Define("y_pos", y_pos, {"xy_hit_pos"})
                 .Define("delta_pT_RP", delta_pT_RP, {"thrownP", "ForwardRomanPotHits"})
                 ;

  auto h_local_pos = df0.Histo2D({"h_local_pos", ";x [mm]; y [mm] ", 100, -140.0, 140.0, 100, -100.0, 100.0}, "x_pos", "y_pos");

  auto h_delta_pT_RP = df0.Histo1D({"abs_pt_smear_RP", "; #Delta p_{T} [GeV/c] ", 100, -1.0, 1.0}, "delta_pT_RP");               

  auto hBarrel_x_vs_y = df0.Histo2D({"hBarrel_x_vs_y", "; x ; y ",   100, -900, 900,100, -900, 900 }, "TrackerBarrelHits.position.x", "TrackerBarrelHits.position.y");

  auto hBarrel_N_vs_theta = df0.Histo1D({"hBarrel_N_vs_theta", "; #theta [deg.]",   20, 0, 180 }, "theta0", "N_BarrelHits");
  auto hEndcap_N_vs_theta = df0.Histo1D({"hEndcap_N_vs_theta", "; #theta [deg.]",   20, 0, 180 }, "theta0", "N_EndcapHits");
  //auto hVtxBarrel_N_vs_theta = df0.Histo1D({"hVtxBarrel_N_vs_theta", "; #theta [deg.]", 20, 0, 180 }, "theta0", "N_VtxBarrelHits");

  auto hBarrel_Nhits  = df0.Histo1D({"hBarrel_Nhits", "; #theta [deg.]",   20, 0, 20 }, "N_BarrelHits");
  auto hEndcap_Nhits  = df0.Histo1D({"hEndcap_Nhits", "; #theta [deg.]",   20, 0, 20 }, "N_EndcapHits");
  //auto hVtxBarrel_Nhits = df0.Histo1D({"hVtxBarrel_Nhits", "; #theta [deg.]", 20, 0, 20 },  "N_VtxBarrelHits");

  auto hB0_theta = df0.Histo1D({"theta_b0", "; #theta [mrad]",   100, 0, 21.0 }, "theta0");
  //auto hEndcap_Ntheta = df0.Histo1D({"hEndcap_Ntheta", "; #theta [deg.]",   20, 0, 180 }, "theta0");
  //auto hVtxBarrel_Ntheta = df0.Histo1D({"hVtxBarrel_Ntheta", "; #theta [deg.]", 20, 0, 180 }, "theta0");

  auto c = new TCanvas();
  auto hs = new THStack("n_hits","; #theta  ");
  auto h1 = (TH1D*) hBarrel_N_vs_theta->Clone();
  auto h2 = (TH1D*) hB0_theta->Clone();
  h1->Divide(h2);
  hs->Add(h1);
  //h1 = (TH1D*) hEndcap_N_vs_theta->Clone();
  //h2 = (TH1D*) hEndcap_Ntheta->Clone();
  //h1->Divide(h2);
  h1->SetLineColor(2);
  //hs->Add(h1);
  //h1 = (TH1D*) hVtxBarrel_vs_theta->Clone();
  //h1->SetLineColor(4);
  //h1->SetFillStyle(3001);
  //h1->SetFillColor(4);
  //hs->Add(h1);
  hs->Draw("nostack, hist");
  c->BuildLegend();
  c->SaveAs("results/far_forward/B0/hits_far_forward_protons_n_hits_vs_theta.png");
  c->SaveAs("results/far_forward/B0/hits_far_forward_protons_n_hits_vs_theta.pdf");

  c  = new TCanvas();
  hs = new THStack("theta","; #theta  ");
  //h1 = (TH1D*) hBarrel_N_vs_theta->Clone();
  h2 = (TH1D*) hB0_theta->Clone();
  //h1->Divide(h2);
  hs->Add(h2);
  //h1 = (TH1D*) hEndcap_N_vs_theta->Clone();
  //h2 = (TH1D*) hEndcap_Ntheta->Clone();
  //h1->Divide(h2);
  h1->SetLineColor(2);
  //h2->SetLineColor(2);
  //hs->Add(h2);
  //h1 = (TH1D*) hVtxBarrel_vs_theta->Clone();
  //h1->SetLineColor(4);
  //h1->SetFillStyle(3001);
  //h1->SetFillColor(4);
  //hs->Add(h1);
  hs->Draw("nostack hist");
  c->BuildLegend();
  c->SaveAs("results/far_forward/B0/hits_far_forward_protons_theta.png");
  c->SaveAs("results/far_forward/B0/hits_far_forward_protons_theta.pdf");

  c  = new TCanvas();
  hs = new THStack("hits","; hits  ");
  h1 = (TH1D*) hB0_theta->Clone();
  hs->Add(h1);
  //h1 = (TH1D*) hEndcap_Nhits->Clone();
  h1->SetLineColor(2);
  //h2->SetLineColor(2);
  //hs->Add(h2);
  //h1 = (TH1D*) hVtxBarrel_Nhits->Clone();
  //h1->SetLineColor(4);
  //h1->SetFillStyle(3001);
  //h1->SetFillColor(4);
  //hs->Add(h1);
  //hs->Draw("nostack hist");
  c->BuildLegend();
  c->SaveAs("results/far_forward/B0/hits_far_forward_protons_nhits.png");
  c->SaveAs("results/far_forward/B0/hits_far_forward_protons_nhits.pdf");

  c = new TCanvas();
  //hBarrel_x_vs_y->DrawCopy("colz");
  h_local_pos->DrawCopy("colz");
  c->SaveAs("results/far_forward/RomanPot/hits_far_forward_protons_xy.png");
  c->SaveAs("results/far_forward/RomanPot/hits_far_forward_protons_xy.pdf");

  c = new TCanvas();
  h_delta_pT_RP->DrawCopy();
  c->SaveAs("results/far_forward/RomanPot/hits_roman_pots_delta_pT.png");
  c->SaveAs("results/far_forward/RomanPot/hits_roman_pots_delta_pT.pdf");

  return 0;
}
