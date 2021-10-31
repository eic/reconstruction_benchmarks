from Gaudi.Configuration import *
from GaudiKernel import SystemOfUnits as units

from Configurables import ApplicationMgr, EICDataSvc, GeoSvc
from Configurables import PodioInput, PodioOutput
from Configurables import Jug__PID__IRTAlgorithm as IRTAlgorithm

detector_name = "athena"
if "JUGGLER_DETECTOR" in os.environ:
  detector_name = str(os.environ["JUGGLER_DETECTOR"])
if "DETECTOR_PATH" in os.environ:
  detector_name = str(os.environ["DETECTOR_PATH"])+"/"+detector_name

# TODO: check for arguments, and catch errors on unset env vars
input_sim_file  = str(os.environ["JUGGLER_SIM_FILE"])
output_rec_file = str(os.environ["JUGGLER_REC_FILE"])
n_events = str(os.environ["JUGGLER_N_EVENTS"])

geo_service = GeoSvc("GeoSvc", detectors=["{}.xml".format(detector_name)])
podioevent = EICDataSvc("EventDataSvc", inputs=[input_sim_file], OutputLevel=DEBUG)

from Configurables import PodioInput
from Configurables import Jug__Digi__PhotoMultiplierDigi as PhotoMultiplierDigi
from Configurables import Jug__Reco__PhotoMultiplierReco as PhotoMultiplierReco
from Configurables import Jug__PID__IRTAlgorithm as IRTAlgorithm

# S13660-3050AE-08 SiPM quantum efficiency [(wavelength [nm], q.e.)]
# Note: this is consistent with S13361-3050AE-08 (for eRICH)
qe_data = [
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

# TODO: currently focusing on eRICH; will add dRICH soon

podioinput = PodioInput( "PodioReader",
        # Input collections: MC truth tracks and RICH raw hits (photons)
        collections=["mcparticles", "ERICHHits"],
        OutputLevel=DEBUG
        )

irtrec = IRTAlgorithm( "IRTAlgorithm",
        # Input collections: MC truth tracks and RICH raw hits (photons)
        inputMCParticles="mcparticles",
        inputHitCollection="ERICHHits",

        # Output collection: eRICH PID decisions
        outputCherenkovPID="ERICHPID",

        # SiPM QE and geometric efficiency; FIXME: units.eV coefficient gives extra x1000 (?);
        QEcurve=[ ((1239.84/a), b) for a, b in qe_data ],
        GeometricEfficiency="0.85",
        # Rebin the QE in that many equidistant bins
        QEbins="100",

        # RICH optics configuration backdoor (e.g., from ERich_geo.cpp code with IRT calls)
        # - do not specify a file if you will use the geometry service (preferred)
        #ConfigFile="erich-config.root"
        )


# Output ROOT file; keep the input collections as well, append eRICH PID tables
out = PodioOutput("out", filename=output_rec_file)
out.outputCommands = ["keep *"]

ApplicationMgr(
        TopAlg = [podioinput, irtrec, out],
        EvtSel = 'NONE',
        EvtMax = n_events,
        ExtSvc = [podioevent],
        #OutputLevel = DEBUG,
        #PluginDebugLevel = 2
        )
