//---------------------------------------------------//
// Draw RICH hits, and make some other related plots //
// Author: C. Dilks                                  //
//---------------------------------------------------//

// headers
#include <cstdlib>
#include <iostream>
#include "TStyle.h"
#include "TRegexp.h"
#include "TCanvas.h"
#include "ROOT/RDataFrame.hxx"
#include "dd4pod/Geant4ParticleCollection.h"
#include "dd4pod/TrackerHitCollection.h"
#include "dd4pod/PhotoMultiplierHitCollection.h"

// using
using std::cout;
using std::cerr;
using std::endl;
using namespace ROOT;
using namespace ROOT::VecOps;
using namespace dd4pod;

// subroutines
TCanvas *CreateCanvas(TString name, Bool_t logx=0, Bool_t logy=0, Bool_t logz=0);
void DrawHits();
void DrawYieldVsMomentum();
bool SetSpecifics();
void IgnoreSave(TString id);

// globals
RDataFrame *dfIn;
TString outfileN;
TString hitsBranch, detectorTitle;
Double_t richRadius;
Int_t zDirection;

/////////////////////////////////////////////////////////////////
/* main method
 */
void draw_histos(TString infileN="sim_basic.root", Int_t zDirection_=-1) {

  // setup
  dfIn = new RDataFrame("events",infileN.Data());
  gStyle->SetOptStat(0);
  outfileN = "results/rich/"+infileN;
  outfileN(TRegexp("\\.root$")) = "_";
  zDirection = zDirection_;
  if(!SetSpecifics()) return;

  // execution
  DrawHits();
  DrawYieldVsMomentum();

};

///////////////////////////////
/* set detector-specific settings
 * - return true if successful
 */
bool SetSpecifics() {
  if(zDirection<0) { hitsBranch="ERICHHits"; detectorTitle="eRICH"; richRadius=100; }
  else             { hitsBranch="DRICHHits"; detectorTitle="dRICH"; richRadius=230; }
  cout << "detectorTitle = " << detectorTitle << endl;
  return true;
};

///////////////////////////////
/* draw histogram of hits
 * - visualize what acceptance tests are doing
 * - artifact: hits histograms (iff enough entries)
 */
void DrawHits() {

  // lambdas
  // get positions for each hit (units=cm)
  auto hitPos = [](RVec<PhotoMultiplierHitData> hits){ return Map(hits,[](auto h){ return h.position; }); };
  auto hitPosX = [](RVec<VectorXYZ> v){ return Map(v,[](auto p){ return p.x/10; }); };
  auto hitPosY = [](RVec<VectorXYZ> v){ return Map(v,[](auto p){ return p.y/10; }); };
  auto hitPosZ = [](RVec<VectorXYZ> v){ return Map(v,[](auto p){ return p.z/10; }); };

  // transformations
  auto df1 = (*dfIn)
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

  // execution
  TCanvas *canv;
  canv = CreateCanvas("hits",0,0,1);
  hitPositionHist->Draw("colz");
  if(hitPositionHist->GetEntries()>10) canv->SaveAs(outfileN+"_hits.png");
  else IgnoreSave(hitPositionHist->GetTitle());
};

///////////////////////////////
/* draw photon yield vs. momentum
 * - artifact: histograms (iff enough entries)
 */
void DrawYieldVsMomentum() {

  // lambdas
  // calculate number of hits
  auto yield = [](RVec<PhotoMultiplierHitData> hits) { return hits.size(); };
  // calculate momentum magnitude for each particle (units=GeV)
  auto momentum = [](RVec<Geant4ParticleData> parts){ return Map(parts,[](auto p){ return p.ps.mag(); }); };
  // filter for thrown particles
  auto isThrown = [](RVec<Geant4ParticleData> parts){ return Filter(parts,[](auto p){ return p.ID==0; }); };

  // transformations
  auto df1 = (*dfIn)
    .Define("thrownParticles",isThrown,{"mcparticles"})
    .Define("thrownP",momentum,{"thrownParticles"})
    .Define("yield",yield,{hitsBranch.Data()})
    ;
  auto dfFinal = df1;

  // actions
  auto yieldVsThrownP = dfFinal.Histo2D(
      { "yieldVsThrownP","number of "+detectorTitle+" hits vs. thrown momentum", 
      65,0,65, 100,0,200 },
      "thrownP","yield"
      ); // TODO: cut opticalphotons (may not be needed, double check PID)

  // execution
  TCanvas *canv;
  // hits distribution
  // yield vs. p
  canv = CreateCanvas("photon_yield");
  yieldVsThrownP->Draw("box");
  TProfile * aveHitsVsP;
  aveHitsVsP = yieldVsThrownP->ProfileX("_pfx",1,-1,"i"); // TODO: maybe not the right errors, see TProfile::BuildOptions `i`
  aveHitsVsP->SetLineColor(kBlack);
  aveHitsVsP->SetLineWidth(3);
  aveHitsVsP->Draw("same");
  if(yieldVsThrownP->GetEntries()>10) canv->SaveAs(outfileN+"_yieldVsP.png");
  else IgnoreSave(yieldVsThrownP->GetTitle());
};

/////////////////////////////////////////
/* create a canvas with specified settings
 */
TCanvas *CreateCanvas(TString name, Bool_t logx, Bool_t logy, Bool_t logz) {
  TCanvas *c = new TCanvas("canv_"+name,"canv_"+name,800,600);
  c->SetGrid(1,1);
  if(logx) c->SetLogx(1);
  if(logy) c->SetLogy(1);
  if(logz) c->SetLogz(1);
  return c;
};

//////////////////////////////////////////
// miscellaneous helpers
void IgnoreSave(TString id) { cerr << "WARNING: not enough entries in \"" << id << "\"; not saving artifact" << endl; };
