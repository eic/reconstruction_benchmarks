//---------------------------------------------------//
// Draw RICH hits, and make some other related plots //
// Author: C. Dilks                                  //
//---------------------------------------------------//

#include <cstdlib>
#include <iostream>

// ROOT
#include "TSystem.h"
#include "TStyle.h"
#include "TRegexp.h"
#include "TCanvas.h"
#include "TApplication.h"
#include "TBox.h"
#include "ROOT/RDataFrame.hxx"

// NPdet
#include "dd4pod/Geant4ParticleCollection.h"
#include "dd4pod/TrackerHitCollection.h"
#include "dd4pod/PhotoMultiplierHitCollection.h"

using std::cout;
using std::cerr;
using std::endl;

using namespace ROOT;
using namespace ROOT::VecOps;
using namespace dd4pod;

TCanvas *CreateCanvas(TString name, Bool_t logx=0, Bool_t logy=0, Bool_t logz=0);

///////////////////////////////

void draw_hits(TString infileN="sim_basic.root", TString detector="erich") {

  // setup
  RDataFrame dfIn("events",infileN.Data());
  gStyle->SetOptStat(0);

  // output file name
  TString outfileN = infileN;
  outfileN(TRegexp("\\.root$")) = "";

  // detector-specific settings
  TString hitsBranch, detectorTitle;
  Double_t richRadius;
  if(detector.CompareTo("drich",TString::kIgnoreCase)==0) {
    hitsBranch="DRICHHits";
    detectorTitle="dRICH";
    richRadius=230;
  } else if(detector.CompareTo("erich",TString::kIgnoreCase)==0) {
    hitsBranch="ERICHHits";
    detectorTitle="eRICH";
    richRadius=100;
  } else {
    cerr << "ERROR: unknown detector" << endl;
    return;
  };

  // lambdas
  // calculate number of hits
  auto numHits = [](RVec<PhotoMultiplierHitData> hits) { return hits.size(); };
  // calculate momentum magnitude for each particle (units=GeV)
  auto momentum = [](RVec<Geant4ParticleData> parts){ return Map(parts,[](auto p){ return p.ps.mag(); }); };
  // filter for thrown particles
  auto isThrown = [](RVec<Geant4ParticleData> parts){ return Filter(parts,[](auto p){ return p.ID==0; }); };
  // get positions for each hit (units=cm)
  auto hitPos = [](RVec<PhotoMultiplierHitData> hits){ return Map(hits,[](auto h){ return h.position; }); };
  auto hitPosX = [](RVec<VectorXYZ> v){ return Map(v,[](auto p){ return p.x/10; }); };
  auto hitPosY = [](RVec<VectorXYZ> v){ return Map(v,[](auto p){ return p.y/10; }); };
  auto hitPosZ = [](RVec<VectorXYZ> v){ return Map(v,[](auto p){ return p.z/10; }); };

  // transformations
  auto df1 = dfIn
    .Define("thrownParticles",isThrown,{"mcparticles"})
    .Define("thrownP",momentum,{"thrownParticles"})
    .Define("numHits",numHits,{hitsBranch.Data()})
    .Define("hitPos",hitPos,{hitsBranch.Data()})
    .Define("hitX",hitPosX,{"hitPos"})
    .Define("hitY",hitPosY,{"hitPos"})
    ;
  auto dfFinal = df1;

  // actions
  auto hitPositionHist = dfFinal.Histo2D(
      { "hitPositions",detectorTitle+" hit positions (units=cm)",
      1000,-richRadius,richRadius, 1000,-richRadius,richRadius },
      "hitX","hitY"
      );
  /* // disabled, for now
  auto numHitsVsThrownP = dfFinal.Histo2D(
      { "numHitsVsThrownP","number of "+detectorTitle+" hits vs. thrown momentum", 
      65,0,65, 100,0,200 },
      "thrownP","numHits"
      ); // TODO: cut opticalphotons (may not be needed, double check PID)
      */


  // execution
  TCanvas *canv;
  canv = CreateCanvas("hits",0,0,1);
  hitPositionHist->Draw("colz");
  canv->Print(outfileN+"_"+hitsBranch+".png");
  //canv->Write();
  //
  /* // disabled, for now
  canv = CreateCanvas("photon_yield");
  numHitsVsThrownP->Draw("box");
  TProfile * aveHitsVsP;
  aveHitsVsP = numHitsVsThrownP->ProfileX("_pfx",1,-1,"i"); // TODO: maybe not the right errors, see TProfile::BuildOptions `i`
  aveHitsVsP->SetLineColor(kBlack);
  aveHitsVsP->SetLineWidth(3);
  aveHitsVsP->Draw("same");
  canv->Print(outfileN+"photon_count.png");
  canv->Write();
  aveHitsVsP->Write("aveHitsVsP");
  */
};

/////////////////////////////////////////


TCanvas *CreateCanvas(TString name, Bool_t logx, Bool_t logy, Bool_t logz) {
  TCanvas *c = new TCanvas("canv_"+name,"canv_"+name,800,600);
  c->SetGrid(1,1);
  if(logx) c->SetLogx(1);
  if(logy) c->SetLogy(1);
  if(logz) c->SetLogz(1);
  return c;
};

