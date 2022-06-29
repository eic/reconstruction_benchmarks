import json
import os
import ROOT
from Gaudi.Configuration import *
from GaudiKernel.SystemOfUnits import MeV, mm, cm, mrad, rad, ns
from Configurables import ApplicationMgr, EICDataSvc, PodioOutput, GeoSvc

from Configurables import PodioInput
from Configurables import Jug__Digi__CalorimeterHitDigi as CalHitDigi
from Configurables import Jug__Reco__CalorimeterHitReco as CalHitReco
from Configurables import Jug__Reco__CalorimeterHitsMerger as CalHitsMerger
from Configurables import Jug__Reco__CalorimeterIslandCluster as IslandCluster
from Configurables import Jug__Reco__ClusterRecoCoG as RecoCoG
from Configurables import Jug__Reco__ImagingPixelReco as ImagingPixelReco
from Configurables import Jug__Reco__ImagingTopoCluster as ImagingTopoCluster
from Configurables import Jug__Reco__ImagingClusterReco as ImagingClusterReco

detector_path = str(os.environ.get("DETECTOR_PATH", "."))

# input arguments from calibration file
with open(f'{detector_path}/calibrations/emcal_barrel_calibration.json') as f:
    calib_data = json.load(f)['electron']

#print(calib_data)

kwargs = dict()
kwargs['img_sf'] = float(calib_data['sampling_fraction_img'])
kwargs['scfi_sf'] = float(calib_data['sampling_fraction_scfi'])
#kwargs['img_sf'] = 0.0060795
#kwargs['scfi_sf'] = 0.10343

# input arguments through environment variables
kwargs['input'] = os.environ['CB_EMCAL_SIM_FILE']
kwargs['output'] = os.environ['CB_EMCAL_REC_FILE']
kwargs['compact'] = os.environ['CB_EMCAL_COMPACT_PATH']
kwargs['nev'] = int(os.environ['CB_EMCAL_NUMEV'])

if kwargs['nev'] < 1:
    f = ROOT.TFile(kwargs['input'])
    kwargs['nev'] = f.events.GetEntries()

print(kwargs)

# get sampling fraction from system environment variable, 1.0 by default
geo_service = GeoSvc('GeoSvc', detectors=kwargs['compact'].split(','), OutputLevel=INFO)
podioevent = EICDataSvc('EventDataSvc', inputs=kwargs['input'].split(','), OutputLevel=DEBUG)

sim_colls = [
    'MCParticles',
    'EcalBarrelHits',
    'EcalBarrelHitsContributions',
    'EcalBarrelScFiHits',
    'EcalBarrelScFiHitsContributions',
]
podin = PodioInput('PodioReader', collections=sim_colls, OutputLevel=DEBUG)
podout = PodioOutput('podout', filename=kwargs['output'])

# use the same daq_setting for digi/reco pair
imcaldaq = dict(
        dynamicRangeADC=3*MeV,
        capacityADC=32767,
        pedestalMean=400,
        pedestalSigma=50)   # 50/32767*3 MeV ~ 5 keV


imcaldigi = CalHitDigi('imcal_digi',
        OutputLevel=DEBUG,
        inputHitCollection='EcalBarrelHits',
        outputHitCollection='DigiEcalBarrelImagingHits',
        energyResolutions=[0., 0.02, 0.],
        **imcaldaq)
imcalreco = ImagingPixelReco('imcal_reco',
        #OutputLevel=DEBUG,
        inputHitCollection=imcaldigi.outputHitCollection,
        outputHitCollection='RecoEcalBarrelImagingHits',
        readoutClass='EcalBarrelHits',
        layerField='layer',
        sectorField='module',
        samplingFraction=kwargs['img_sf'],
        **imcaldaq)

imcalcluster = ImagingTopoCluster('imcal_cluster',
        #OutputLevel=DEBUG,
        inputHitCollection=imcalreco.outputHitCollection,
        outputProtoClusterCollection='EcalBarrelImagingProtoClusters',
        localDistXY=[2.*mm, 2*mm],
        layerDistEtaPhi=[10*mrad, 10*mrad],
        neighbourLayersRange=2,
        minClusterEdep= 0.5*MeV/kwargs['img_sf'],
        sectorDist=3.*cm)
clusterreco = ImagingClusterReco('imcal_clreco',
        #OutputLevel=DEBUG,
        inputProtoClusters=imcalcluster.outputProtoClusterCollection,
        outputLayers='EcalBarrelImagingClustersLayers',
        outputClusters='EcalBarrelImagingClusters',
        mcHits="EcalBarrelHits")

# scfi layers
scfi_barrel_daq = dict(
        dynamicRangeADC=50.*MeV,
        capacityADC=32768,
        pedestalMean=400,
        pedestalSigma=10)

scfi_barrel_digi = CalHitDigi("scfi_barrel_digi",
        inputHitCollection="EcalBarrelScFiHits",
        outputHitCollection="EcalBarrelScFiHitsDigi",
        **scfi_barrel_daq)

scfi_barrel_reco = CalHitReco("scfi_barrel_reco",
        inputHitCollection=scfi_barrel_digi.outputHitCollection,
        outputHitCollection="EcalBarrelScFiHitsReco",
        thresholdFactor=5.0,
        readoutClass="EcalBarrelScFiHits",
        layerField="layer",
        sectorField="module",
        localDetFields=["system", "module"], # use local coordinates in each module (stave)
        samplingFraction=kwargs['scfi_sf'],
        **scfi_barrel_daq)

# merge hits in different layer (projection to local x-y plane)
scfi_barrel_merger = CalHitsMerger("scfi_barrel_merger",
        #OutputLevel=DEBUG,
        inputHitCollection=scfi_barrel_reco.outputHitCollection,
        outputHitCollection="EcalBarrelScFiGridReco",
        fields=["fiber"],
        fieldRefNumbers=[1],
        readoutClass="EcalBarrelScFiHits")

scfi_barrel_cl = IslandCluster("scfi_barrel_cl",
        #OutputLevel=DEBUG,
        inputHitCollection=scfi_barrel_merger.outputHitCollection,
        outputProtoClusterCollection="EcalBarrelScFiProtoClusters",
        splitCluster=False,
        minClusterCenterEdep=10.*MeV,
        localDistXZ=[30*mm, 30*mm],
        sectorDist=5.*cm)

scfi_barrel_clreco = RecoCoG("scfi_barrel_clreco",
       inputProtoClusterCollection=scfi_barrel_cl.outputProtoClusterCollection,
       outputClusterCollection="EcalBarrelScFiClusters",
       logWeightBase=6.2)

# TODO: merge two types of clusters

podout.outputCommands = ['drop *',
        'keep MCParticles',
        'keep *Reco*',
        'keep *Digi*',
        'keep *Cluster*',
        'keep *Layer*',
        ]

ApplicationMgr(
    TopAlg=[podin,
        imcaldigi, imcalreco, imcalcluster, clusterreco,
        scfi_barrel_digi, scfi_barrel_reco, scfi_barrel_merger, scfi_barrel_cl, scfi_barrel_clreco,
        podout],
    EvtSel='NONE',
    EvtMax=kwargs['nev'],
    ExtSvc=[podioevent],
    OutputLevel=DEBUG
)
