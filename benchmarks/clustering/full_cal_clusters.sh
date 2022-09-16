#!/bin/bash
print_env.sh

EIC_DIR=../

#example hardcoded path for batch-scripting
# EIC_DIR=/p/lustre2/ftorales/generate_data/eic/

function print_the_help {
  echo "USAGE: ${0} -n <nevents> -t <nametag> -p <particle> "
  echo "  OPTIONS: "
  echo "    -n,--nevents     Number of events"
  echo "    -t,--nametag     name tag"
  echo "    -p,--particle    particle type"
  echo "    -o,--outputdir   output directory for reco,gen, and hepmc files"
  echo "    --pmin           minimum particle momentum (GeV)"
  echo "    --pmax           maximum particle momentum (GeV)"
  echo "                     allowed types: pion0, pion+, pion-, kaon0, kaon+, kaon-, proton, neutron, electron, positron, photon"
  exit
}

POSITIONAL=()
while [[ $# -gt 0 ]]
do
  key="$1"

  case $key in
    -h|--help)
      shift # past argument
      print_the_help
      ;;
    -t|--nametag)
      nametag="$2"
      shift # past argument
      shift # past value
      ;;
    -p|--particle)
      particle="$2"
      shift # past argument
      shift # past value
      ;;
    -o|--outputdir)
      outputdir="$2"
      shift # past argument
      shift # past value
      ;;
    -n|--nevents)
      export JUGGLER_N_EVENTS="$2"
      shift # past argument
      shift # past value
      ;;
    --pmin)
      export FULL_CAL_PMIN="$2"
      shift
      shift
      ;;
    --pmax)
      export FULL_CAL_PMAX="$2"
      shift
      shift
      ;;
    *)    # unknown option
      #POSITIONAL+=("$1") # save it in an array for later
      echo "unknown option $1"
      print_the_help
      shift # past argument
      ;;
  esac
done
set -- "${POSITIONAL[@]}" # restore positional parameters

if [[ ! -n  "${JUGGLER_N_EVENTS}" ]] ; then
  export JUGGLER_N_EVENTS=1000
fi

if [[ ! -n  "${FULL_CAL_PMIN}" ]] ; then
  export FULL_CAL_PMIN=1.0
fi

if [[ ! -n  "${FULL_CAL_PMAX}" ]] ; then
  export FULL_CAL_PMIN=10.0
fi

if [[ ! -n "${DETECTOR_PATH}" ]] ; then
  export DETECTOR_PATH=${DETECTOR_PATH}
fi

compact_path=${DETECTOR_PATH}/${JUGGLER_DETECTOR}.xml
export JUGGLER_FILE_NAME_TAG="${nametag}"
export JUGGLER_GEN_FILE="gen_${JUGGLER_FILE_NAME_TAG}.hepmc"

export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.edm4hep.root"
export JUGGLER_DIGI_FILE="digi_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"

echo "JUGGLER_N_EVENTS = ${JUGGLER_N_EVENTS}"
echo "DETECTOR_PATH = ${DETECTOR_PATH}"
echo "JUGGLER_DETECTOR = ${JUGGLER_DETECTOR}"

# Generate the input events
python $EIC_DIR/reconstruction_benchmarks/benchmarks/imaging_ecal/scripts/gen_particles.py ${JUGGLER_GEN_FILE} -n ${JUGGLER_N_EVENTS}\
    --angmin 5.0 --angmax 30.0 --phmin 0.0 --phmax 360.0 --pmin ${FULL_CAL_PMIN} --pmax ${FULL_CAL_PMAX}\
    --particles="${particle}"

if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running script: generating input events"
  exit 1
fi

ls -lh ${JUGGLER_GEN_FILE}

# Run geant4 simulations
ddsim --runType batch \
      -v WARNING \
      --part.minimalKineticEnergy "1*TeV" \
      --filter.tracker edep0 \
      --numberOfEvents ${JUGGLER_N_EVENTS} \
      --compactFile ${compact_path} \
      --inputFiles ${JUGGLER_GEN_FILE} \
      --outputFile ${JUGGLER_SIM_FILE}

if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running npdet"
  exit 1
fi

rootls -t "${JUGGLER_SIM_FILE}"

# Directory for results
mkdir -p results

# Run Juggler
FULL_CAL_OPTION_DIR=benchmarks/clustering/options
gaudirun.py ${FULL_CAL_OPTION_DIR}/full_cal_reco.py
if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running digitization (juggler)"
  exit 1
fi

# Run analysis scripts
FULL_CAL_SCRIPT_DIR=benchmarks/clustering/scripts
#python ${FULL_CAL_SCRIPT_DIR}/cluster_plots.py ${JUGGLER_SIM_FILE} ${JUGGLER_REC_FILE} -o results \
#    --collections "EcalEndcapNClusters, EcalEndcapPClusters, EcalBarrelImagingClusters,
#                   HcalEndcapNClusters, HcalEndcapPClusters, HcalBarrelClusters"

root_filesize=$(stat --format=%s "${JUGGLER_REC_FILE}")
if [[ "${JUGGLER_N_EVENTS}" -lt "500" ]] ; then
  # file must be less than 10 MB to upload
  if [[ "${root_filesize}" -lt "10000000" ]] ; then
    cp ${JUGGLER_REC_FILE} results/.
  fi
fi
