from sys import argv, exit
from Gaudi.Configuration import *
from GaudiKernel import SystemOfUnits as units
from Configurables import ApplicationMgr, EICDataSvc, GeoSvc
from Configurables import PodioInput, PodioOutput
from Configurables import Jug__PID__IRTAlgorithm as IRTAlgorithm
#from Configurables import Jug__Digi__PhotoMultiplierDigi as PhotoMultiplierDigi
#from Configurables import Jug__Reco__PhotoMultiplierReco as PhotoMultiplierReco

# setup
#--------------

# env vars
try:
    mainDetName = "athena"
    if "JUGGLER_DETECTOR" in os.environ:  mainDetName = str(os.environ["JUGGLER_DETECTOR"])
    if "DETECTOR_PATH"    in os.environ:  mainDetName = str(os.environ["DETECTOR_PATH"])+"/"+mainDetName
    simFile    =  str(os.environ["JUGGLER_SIM_FILE"])
    recFile    =  str(os.environ["JUGGLER_REC_FILE"])
    numEvents  =  str(os.environ["JUGGLER_N_EVENTS"])
    detName    =  str(os.environ["RICH_DETECTOR"])
except KeyError:
    print("ERROR: incomplete environment variables for options file",file=sys.stderr)
    exit(1)

# services
geo_service = GeoSvc("GeoSvc", detectors=["{}.xml".format(mainDetName)])
podioevent = EICDataSvc("EventDataSvc", inputs=[simFile], OutputLevel=DEBUG)


# attributes
#------------------------

# S13660-3050AE-08 SiPM quantum efficiency [(wavelength [nm], q.e.)]
# Note: this is consistent with S13361-3050AE-08 (for pfRICH)
if(detName=="PFRICH" or detName=="DRICH"): # TODO: quantum efficiency for dRICH
    qeData = [
        (325, 0.04),
        (340, 0.10),
        (350, 0.20),
        (370, 0.30),
        (400, 0.35),
        (450, 0.40),
        (500, 0.38),
        (550, 0.35),
        (600, 0.27),
        (650, 0.20),
        (700, 0.15),
        (750, 0.12),
        (800, 0.08),
        (850, 0.06),
        (900, 0.04)
    ]
else: qeData = [(165, 0.25), (1240, 0.25)] # default

radiators = [
    "Aerogel zbins=5 smearing=uniform 3mrad"
]


# algorithms
#-----------------

podioinput = PodioInput( "PodioReader",
        # Input collections: MC truth tracks and RICH raw hits (photons)
        collections = ["mcparticles", f"{detName}Hits"],
        OutputLevel = DEBUG
        )

irtrec = IRTAlgorithm( "IRTAlgorithm",
        # which RICH detector
        Detector = detName,
        # Input collections: MC truth tracks and RICH raw hits (photons)
        inputMCParticles = "mcparticles",
        #inputHitCollection = f"{detName}Hits", # TODO: remove
        # Output collection: pfRICH PID decisions
        #outputCherenkovPID = f"{detName}PID", # TODO: remove
        # SiPM QE and geometric efficiency; FIXME: units.eV coefficient gives extra x1000 (?);
        QEcurve = [ ((1239.84/a), b) for a, b in qeData ],
        GeometricEfficiency = "0.85",
        # Rebin the QE in that many equidistant bins
        QEbins = "100",
        # RICH optics configuration backdoor (e.g., from PFRICH_geo.cpp code with IRT calls)
        # - do not specify a file if you will use the geometry service (preferred)
        #ConfigFile = "pfrich-config.root"
        Radiators=[ (r) for r in radiators ]
        )


# Output ROOT file; keep the input collections as well, append pfRICH PID tables
out = PodioOutput("out", filename=recFile)
out.outputCommands = ["keep *"]

ApplicationMgr(
        TopAlg = [podioinput, irtrec, out],
        EvtSel = 'NONE',
        EvtMax = numEvents,
        ExtSvc = [podioevent],
        #OutputLevel = DEBUG,
        #PluginDebugLevel = 2
        )
