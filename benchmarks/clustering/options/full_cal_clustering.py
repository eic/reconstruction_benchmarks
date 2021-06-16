from Gaudi.Configuration import *
import os
import ROOT

from GaudiKernel.DataObjectHandleBase import DataObjectHandleBase
from Configurables import ApplicationMgr, EICDataSvc, PodioInput, PodioOutput, GeoSvc
from GaudiKernel.SystemOfUnits import MeV, GeV, mm, cm, mrad

detector_name = str(os.environ.get("JUGGLER_DETECTOR", "athena"))
detector_path = str(os.environ.get("DETECTOR_PATH", "."))
compact_path = os.path.join(detector_path, detector_name)

# get sampling fractions from system environment variable, 1.0 by default
ce_ecal_sf = float(os.environ.get("CE_ECAL_SAMP_FRAC", 0.253))
cb_ecal_sf = float(os.environ.get("CB_ECAL_SAMP_FRAC", 0.01324))
cb_hcal_sf = float(os.environ.get("CB_HCAL_SAMP_FRAC", 0.038))
hcal_hadronendcap_sf = float(os.environ.get("CE_HCAL_HADRONENDCAP_SAMP_FRAC", 0.025))
hcal_electronendcap_sf = float(os.environ.get("CE_HCAL_ELECTRONENDCAP_SAMP_FRAC", 0.025))

# input and output
input_sims = [f.strip() for f in str.split(os.environ["FULL_CAL_SIM_FILE"], ",") if f.strip()]
output_rec = str(os.environ["FULL_CAL_REC_FILE"])
n_events = int(os.environ["FULL_CAL_NUMEV"])

# geometry service
geo_service = GeoSvc("GeoSvc", detectors=["{}.xml".format(compact_path)])
# data service
podioevent = EICDataSvc("EventDataSvc", inputs=input_sims)


# juggler components
from Configurables import Jug__Base__InputCopier_dd4pod__Geant4ParticleCollection_dd4pod__Geant4ParticleCollection_ as MCCopier
from Configurables import Jug__Digi__CalorimeterHitDigi as CalHitDigi
from Configurables import Jug__Reco__CalorimeterHitReco as CalHitReco
from Configurables import Jug__Reco__CalorimeterHitsMerger as CalHitsMerger
from Configurables import Jug__Reco__CalorimeterIslandCluster as IslandCluster

from Configurables import Jug__Reco__ImagingPixelReco as ImCalPixelReco
from Configurables import Jug__Reco__ImagingTopoCluster as ImagingCluster

from Configurables import Jug__Reco__ClusterRecoCoG as RecoCoG
from Configurables import Jug__Reco__ImagingClusterReco as ImagingClusterReco

# branches needed from simulation root file
sim_coll = [
    "mcparticles",
    "CrystalEcalHits",
    "EcalEndcapHits",
    "EcalBarrelHits",
    "HcalBarrelHits",
    "HcalHadronEndcapHits",
    "HcalElectronEndcapHits",
]

# input and output
podin = PodioInput("PodioReader", collections=sim_coll)
podout = PodioOutput("out", filename=output_rec)
# copier needed to get around input --> output copy bug. So truth (mcparticles) can be saved in output file
copier = MCCopier("MCCopier", inputCollection="mcparticles", outputCollection="mcparticles2")


# Crystal Endcap Ecal
ce_ecal_digi = CalHitDigi("ce_ecal_digi",
        inputHitCollection="CrystalEcalHits",
        outputHitCollection="CrystalEcalHitsDigi",
        energyResolutions=[0., 0.02, 0.],
        dynamicRangeADC=5.*GeV,     # digi settings must match with reco
        capacityADC=32768,
        pedestalMean=400,
        pedestalSigma=3)

ce_ecal_reco = CalHitReco("ce_ecal_reco",
        inputHitCollection="CrystalEcalHitsDigi",
        outputHitCollection="CrystalEcalHitsReco",
        dynamicRangeADC=5.*GeV,
        capacityADC=32768,
        pedestalMean=400,
        pedestalSigma=3,
        thresholdFactor=4,          # 4 sigma
        minimumHitEdep=1.0*MeV)     # discard low energy hits

ce_ecal_cl = IslandCluster("ce_ecal_cl",
        # OutputLevel=DEBUG,
        inputHitCollection="CrystalEcalHitsReco",
        outputClusterCollection="CrystalEcalClusters",
        splitHitCollection="CrystalEcalHitsSplit",
        splitCluster=False,
        minClusterCenterEdep=30*MeV,
        groupRanges=[2.2*cm, 2.2*cm])

ce_ecal_clreco = RecoCoG("ce_ecal_clreco",
        clusterCollection="CrystalEcalClusters",
        samplingFraction=0.998,      # this accounts for a small fraction of leakage
        logWeightBase=4.6)


# Endcap Sampling Ecal
ce_ecal2_digi = CalHitDigi("ce_ecal2_digi",
         inputHitCollection="EcalEndcapHits",
         outputHitCollection="EcalEndcapHitsDigi",
         dynamicRangeADC=50.*MeV,
         capacityADC=32768,
         pedestalMean=400,
         pedestalSigma=10)

ce_ecal2_reco = CalHitReco("ce_ecal2_reco",
        inputHitCollection="EcalEndcapHitsDigi",
        outputHitCollection="EcalEndcapHitsReco",
        dynamicRangeADC=50.*MeV,
        capacityADC=32768,
        pedestalMean=400,
        pedestalSigma=10,
        thresholdFactor=5.0)

# merge hits in different layer (projection to local x-y plane)
ce_ecal2_merger = CalHitsMerger("ce_ecal2_merger",
        inputHitCollection="EcalEndcapHitsReco",
        outputHitCollection="EcalEndcapHitsRecoXY",
        fields=["layer", "slice"],
        fieldRefNumbers=[1, 0],
        readoutClass="EcalEndcapHits")

ce_ecal2_cl = IslandCluster("ce_ecal2_cl",
        inputHitCollection="EcalEndcapHitsRecoXY",
        outputClusterCollection="EcalEndcapClusters",
        splitHitCollection="EcalEndcapHitsSplit",
        splitCluster=False,
        minClusterCenterEdep=30.*MeV,
        groupRanges=[5*mm, 5*mm])

ce_ecal2_clreco = RecoCoG("ce_ecal2_clreco",
        clusterCollection="EcalEndcapClusters",
        logWeightBase=6.2,
        samplingFraction=ce_ecal_sf)


# Central Barrel Ecal (Imaging Cal.)
cb_ecal_digi = CalHitDigi("cb_ecal_digi",
        inputHitCollection="EcalBarrelHits",
        outputHitCollection="EcalBarrelHitsDigi",
        energyResolutions=[0., 0.02, 0.],   # 2% flat resolution
        dynamicRangeADC=3*MeV,
        capacityADC=8192,
        pedestalMean=400,
        pedestalSigma=20)   # about 6 keV
cb_ecal_reco = ImCalPixelReco("cb_ecal_reco",
        inputHitCollection="EcalBarrelHitsDigi",
        outputHitCollection="EcalBarrelHitsReco",
        dynamicRangeADC=3.*MeV,
        capacityADC=8192,
        pedestalMean=400,
        pedestalSigma=20,
        thresholdFactor=3,  # about 20 keV
        readoutClass="EcalBarrelHits",  # readout class
        layerField="layer",             # field to get layer id
        sectorField="module")           # field to get sector id
cb_ecal_cl = ImagingCluster("cb_ecal_cl",
        inputHitCollection="EcalBarrelHitsReco",
        outputClusterCollection="EcalBarrelClusters",
        localRanges=[2.*mm, 2*mm],              # same layer
        adjLayerRanges=[10*mrad, 10*mrad],      # adjacent layer
        adjLayerDiff=2,                         # id diff for adjacent layer
        adjSectorDist=3.*cm)                    # different sector
cb_ecal_clreco = ImagingClusterReco("cb_ecal_clreco",
        samplingFraction=cb_ecal_sf,
        inputClusterCollection="EcalBarrelClusters",
        outputLayerCollection="EcalBarrelLayers")


# Central Barrel Hcal
cb_hcal_digi = CalHitDigi("cb_hcal_digi",
         inputHitCollection="HcalBarrelHits",
         outputHitCollection="HcalBarrelHitsDigi",
         dynamicRangeADC=50.*MeV,
         capacityADC=32768,
         pedestalMean=400,
         pedestalSigma=10)

cb_hcal_reco = CalHitReco("cb_hcal_reco",
        inputHitCollection="HcalBarrelHitsDigi",
        outputHitCollection="HcalBarrelHitsReco",
        dynamicRangeADC=50.*MeV,
        capacityADC=32768,
        pedestalMean=400,
        pedestalSigma=10,
        thresholdFactor=5.0)

# merge hits in different layer (projection to local x-y plane)
cb_hcal_merger = CalHitsMerger("cb_hcal_merger",
        inputHitCollection="HcalBarrelHitsReco",
        outputHitCollection="HcalBarrelHitsRecoXY",
        readoutClass="HcalBarrelHits",
        fields=["layer", "slice"],
        fieldRefNumbers=[1, 0])

cb_hcal_cl = IslandCluster("cb_hcal_cl",
        inputHitCollection="HcalBarrelHitsRecoXY",
        outputClusterCollection="HcalBarrelClusters",
        splitHitCollection="HcalBarrelHitsSplit",
        splitCluster=False,
        minClusterCenterEdep=30.*MeV,
        groupRanges=[15.*cm, 15.*cm])

cb_hcal_clreco = RecoCoG("cb_hcal_clreco",
        clusterCollection="HcalBarrelClusters",
        logWeightBase=6.2,
        samplingFraction=cb_hcal_sf)


##Hadron Endcap HCal                                                                                       
hcal_hadronendcap_digi = CalHitDigi("hcal_hadronendcap_digi",
         inputHitCollection="HcalHadronEndcapHits",
         outputHitCollection="HcalHadronEndcapHitsDigi",
         dynamicRangeADC=50.*MeV,
	 capacityADC=32768,
	 pedestalMean=400,
         pedestalSigma=10)

hcal_hadronendcap_reco = CalHitReco("hcal_hadronendcap_reco",
        inputHitCollection="HcalHadronEndcapHitsDigi",
        outputHitCollection="HcalHadronEndcapHitsReco",
        dynamicRangeADC=50.*MeV,
        capacityADC=32768,
	pedestalMean=400,
        pedestalSigma=10,
        thresholdFactor=5.0)

hcal_hadronendcap_merger = CalHitsMerger("hcal_hadronendcap_merger",
        inputHitCollection="HcalHadronEndcapHitsReco",
	outputHitCollection="HcalHadronEndcapHitsRecoXY",
	readoutClass="HcalHadronEndcapHits",
        fields=["layer", "slice"],
	fieldRefNumbers=[1, 0])

hcal_hadronendcap_cl = IslandCluster("hcal_hadronendcap_cl",
        inputHitCollection="HcalHadronEndcapHitsRecoXY",
        outputClusterCollection="HcalHadronEndcapClusters",
        splitHitCollection="HcalHadronEndcapHitsSplit",
	splitCluster=False,
        minClusterCenterEdep=30.*MeV,
        groupRanges=[15.*cm, 15.*cm])

hcal_hadronendcap_clreco = RecoCoG("hcal_hadronendcap_clreco",
        clusterCollection="HcalHadronEndcapClusters",
	logWeightBase=6.2,
	samplingFraction=hcal_hadronendcap_sf)

#Hcal Electron Endcap
hcal_electronendcap_digi = CalHitDigi("hcal_electronendcap_digi",
	 inputHitCollection="HcalElectronEndcapHits",
         outputHitCollection="HcalElectronEndcapHitsDigi",
         dynamicRangeADC=50.*MeV,
         capacityADC=32768,
         pedestalMean=400,
         pedestalSigma=10)

hcal_electronendcap_reco = CalHitReco("hcal_electronendcap_reco",#
	inputHitCollection="HcalElectronEndcapHitsDigi",
        outputHitCollection="HcalElectronEndcapHitsReco",#
	dynamicRangeADC=50.*MeV,#
	capacityADC=32768,
	pedestalMean=400,
        pedestalSigma=10,
	thresholdFactor=5.0)
hcal_electronendcap_merger = CalHitsMerger("hcal_electronendcap_merger",
        inputHitCollection="HcalElectronEndcapHitsReco",
        outputHitCollection="HcalElectronEndcapHitsRecoXY",
        readoutClass="HcalElectronEndcapHits",
        fields=["layer", "slice"],
        fieldRefNumbers=[1, 0])

hcal_electronendcap_cl = IslandCluster("hcal_electronendcap_cl",
        inputHitCollection="HcalElectronEndcapHitsRecoXY",
        outputClusterCollection="HcalElectronEndcapClusters",
        splitHitCollection="HcalElectronEndcapHitsSplit",
        splitCluster=False,
        minClusterCenterEdep=30.*MeV,
	groupRanges=[15.*cm, 15.*cm])

hcal_electronendcap_clreco = RecoCoG("hcal_electronendcap_clreco",
        clusterCollection="HcalElectronEndcapClusters",
	logWeightBase=6.2,
        samplingFraction=hcal_electronendcap_sf)


podout.outputCommands = ["keep *"]

ApplicationMgr(
    TopAlg = [podin, copier,
              ce_ecal_digi, ce_ecal_reco, ce_ecal_cl, ce_ecal_clreco,
              ce_ecal2_digi, ce_ecal2_reco, ce_ecal2_merger, ce_ecal2_cl, ce_ecal2_clreco,
              cb_ecal_digi, cb_ecal_reco, cb_ecal_cl, cb_ecal_clreco,
              cb_hcal_digi, cb_hcal_reco, cb_hcal_merger, cb_hcal_cl, cb_hcal_clreco,
              hcal_hadronendcap_digi, hcal_hadronendcap_reco, hcal_hadronendcap_merger,
              hcal_hadronendcap_cl, hcal_hadronendcap_clreco,
              hcal_electronendcap_digi,
              hcal_electronendcap_reco,
              hcal_electronendcap_merger,
              hcal_electronendcap_cl,
              #hcal_electronendcap_clreco,
              podout],
    EvtSel = 'NONE',
    EvtMax   = n_events,
    ExtSvc = [podioevent],
    OutputLevel=DEBUG
)

