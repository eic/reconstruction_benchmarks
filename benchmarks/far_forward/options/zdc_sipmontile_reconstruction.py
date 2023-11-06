import os
import ROOT
from Gaudi.Configuration import *
from GaudiKernel.SystemOfUnits import mm, MeV, rad, ns
from Configurables import ApplicationMgr, EICDataSvc, PodioOutput, GeoSvc

from Configurables import PodioInput
from Configurables import Jug__Digi__CalorimeterHitDigi as CalHitDigi
from Configurables import Jug__Reco__CalorimeterHitReco as CalHitReco
from Configurables import Jug__Reco__CalorimeterHitsMerger as CalHitsMerge
from Configurables import Jug__Reco__CalorimeterIslandCluster as IslandCluster
from Configurables import Jug__Reco__ClusterRecoCoG as RecoCoG

kwargs = dict()

# input arguments through environment variables
kwargs['input'] = os.environ.get('JUGGLER_SIM_FILE', '../epic/zdc_sipmontile_neutrons.edm4hep.root')
kwargs['output'] = os.environ.get('JUGGLER_REC_FILE', 'rec_zdc_sipmontile_neutrons.root')
kwargs['compact'] = os.environ.get('DETECTOR_COMPACT_PATH', '../epic/epic.xml')
kwargs['nev'] = int(os.environ.get('JUGGLER_N_EVENTS', 100))
kwargs['PbSci_sf'] = float(os.environ.get('ZDC_PbSCI_SAMP_FRAC', 1.0))

if kwargs['nev'] < 1:
    f = ROOT.TFile(kwargs['input'])
    kwargs['nev'] = f.events.GetEntries()

print(kwargs)

geo_service = GeoSvc('GeoSvc', detectors=kwargs['compact'].split(','), OutputLevel=INFO)
podioevent = EICDataSvc('EventDataSvc', inputs=kwargs['input'].split(','), OutputLevel=DEBUG)

sim_colls = [
    'MCParticles',
    'HcalFarForwardZDCHits',
    'HcalFarForwardZDCHitsContributions',

]

podin = PodioInput('PodioReader', collections=sim_colls, OutputLevel=DEBUG)
podout = PodioOutput('out', filename=kwargs['output'])

# Digitization

ci_zdc_daq = dict(\
         dynamicRangeADC=800.*MeV,
         capacityADC=32768,
         pedestalMean=400,
         pedestalSigma=10)

SiPMonTile_digi = CalHitDigi('SiPMonTile_digi',
        inputHitCollection='HcalFarForwardZDCHits',
                             outputHitCollection='HcalFarForwardZDCRawHits',
                             **ci_zdc_daq)

# Reconstruction
SiPMonTile_reco = CalHitReco('SiPMonTile_reco',
        inputHitCollection=SiPMonTile_digi.outputHitCollection,
        outputHitCollection='HcalFarForwardZDCHitsReco',
                             readoutClass='HcalFarForwardZDCHits',**ci_zdc_daq,
                             thresholdFactor=0.0,
                             samplingFraction="1.0")
#        localDetFields=['system'])

# Clustering
'''SiPMonTile_cl = IslandCluster('SiPMonTile_cl',
        inputHitCollection=SiPMonTile_reco.outputHitCollection,
        outputProtoClusterCollection='HcalFarForwardZDCProtoClusters',
        minClusterCenterEdep=3.*MeV,
        minClusterHitEdep=0.1*MeV,
        localDistXY=[50*mm, 50*mm],
        splitCluster=True)

SiPMonTile_clreco = RecoCoG('SiPMonTile_clreco',
        inputProtoClusterCollection = SiPMonTile_cl.outputProtoClusterCollection,
        outputClusterCollection='HcalFarForwardZDCClusters',
        logWeightBase=3.6)
'''
podout.outputCommands = ['keep *']

ApplicationMgr(
    TopAlg=[podin,
        SiPMonTile_digi, 
        SiPMonTile_reco, 
#        SiPMonTile_cl, SiPMonTile_clreco, 
        podout],
    EvtSel='NONE',
    EvtMax=kwargs['nev'],
    ExtSvc=[podioevent],
    OutputLevel=DEBUG
)

