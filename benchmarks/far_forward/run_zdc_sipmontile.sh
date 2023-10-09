#!/bin/bash

function print_the_help {
  echo "USAGE: ${0} [--rec-only] [--ana-only] [--particle=neutron] "
  echo "  OPTIONS: "
  echo "            --rec-only   only run gaudi reconstruction part"
  echo "            --ana-only   only run analysis macros part"
  exit 
}

PARTICLE="neutron"
REC_ONLY=
ANALYSIS_ONLY=

POSITIONAL=()
while [[ $# -gt 0 ]]
do
  key="$1"

  case $key in
    -h|--help)
      shift # past argument
      print_the_help
      ;;
    --rec-only)
      REC_ONLY=1
      shift # past value
      ;;
    --ana-only)
      ANALYSIS_ONLY=1
      shift # past value
      ;;
    --particle)
      PARTICLE="$2"
      shift # past argument
      shift # past value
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


print_env.sh

## To run the reconstruction, we need the following global variables:
## - DETECTOR:         the detector package we want to use for this benchmark
## - DETECTOR_VERSION: the detector package we want to use for this benchmark
## - DETECTOR_PATH:            full path to the detector definitions
##
## You can ready options/env.sh for more in-depth explanations of the variables
## and how they can be controlled.
export DETECTOR_PATH=${DETECTOR_PATH}

if [[ ! -n  "${JUGGLER_N_EVENTS}" ]] ; then 
  export JUGGLER_N_EVENTS=100
fi

if [[ ! -n  "${E_start}" ]] ; then
  export E_start=20.0
fi

if [[ ! -n  "${E_end}" ]] ; then
  export E_end=20.0
fi

#if [[ ! -n "${ZDC_SCI_SAMP_FRAC}" ]] ; then
#  export ZDC_PbSCI_SAMP_FRAC=1.0
#fi

export DETECTOR_CONFIG="epic_zdc_sipm_on_tile_only"
echo "DETECTOR_CONFIG is set to "$DETECTOR_CONFIG

export DETECTOR_COMPACT_PATH=${DETECTOR_PATH}/${DETECTOR_CONFIG}.xml

export JUGGLER_FILE_NAME_TAG="zdc_sipmontile_${PARTICLE}"
export JUGGLER_GEN_FILE="${JUGGLER_FILE_NAME_TAG}.hepmc"

export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.edm4hep.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"

export RESULTS_PATH="results/far_forward/zdc_sipmontile/${PARTICLE}"
export PHYSICS_LIST="FTFP_BERT"
mkdir -p ${RESULTS_PATH}

echo "JUGGLER_N_EVENTS = ${JUGGLER_N_EVENTS}"
echo "DETECTOR = ${DETECTOR}"

if [[ -z "${REC_ONLY}" && -z "${ANALYSIS_ONLY}" ]] ;
then
  echo "Generating input events"
  root -b -q "benchmarks/far_forward/analysis/gen_zdc_sipmontile_particles.cxx(${JUGGLER_N_EVENTS}, \"${PARTICLE}\", ${E_start}, ${E_end}, \"${JUGGLER_FILE_NAME_TAG}.hepmc\")"
  if [[ "$?" -ne "0" ]] ; then
    echo "ERROR running script: generating input events"
    exit 1
  fi

  echo "Running Geant4 simulation"
  npsim  \
    --numberOfEvents ${JUGGLER_N_EVENTS} \
    --physicsList ${PHYSICS_LIST} \
    --compactFile ${DETECTOR_PATH}/${DETECTOR_CONFIG}.xml \
    --inputFiles  ${JUGGLER_FILE_NAME_TAG}.hepmc \
    --outputFile  ${JUGGLER_SIM_FILE}
  if [[ "$?" -ne "0" ]] ; then
    echo "ERROR running npdet: Geant4 simulation"
    exit 1
  fi
fi

rootls -t ${JUGGLER_SIM_FILE}

if [[ -z "${ANALYSIS_ONLY}" ]] ;
then
  gaudirun.py benchmarks/far_forward/options/zdc_sipmontile_reconstruction.py
  status=$?
  if [[ "$status" -ne "0" && "$status" -ne "4" ]] ; then
    echo "ERROR running juggler, got $status"
    exit 1
  fi
fi

rootls -t ${JUGGLER_REC_FILE}

HEXPLIT_OUT_FILE=${JUGGLER_REC_FILE}_hexplit.csv

python benchmarks/far_forward/hexplit/hexplit.py ${JUGGLER_REC_FILE} ${HEXPLIT_OUT_FILE} --prefix HcalFarForwardZDC --w0_rw 5 --w0_nrw 5 --H4

ls $HEXPLIT_OUT_FILE

echo "running inference.py"
mkdir testdir
cp ${JUGGLER_REC_FILE} testdir/

conda env create -f benchmarks/far_forward/pointcloud/tensorflow.yml
conda activate tensorflow

python benchmarks/far_forward/pointcloud/
python inference.py --results model/ --test_dir ../../../testdir/ --num_test_files 1
cd -


echo "Running analysis root scripts"
root -b -q "benchmarks/far_forward/analysis/analysis_zdc_sipmontile_particles.cxx+(\"${JUGGLER_REC_FILE}\", \"${RESULTS_PATH}\")"
if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running root analysis script"
  exit 1
fi

echo "making plots of position residuals (hexplit)"
python benchmarks/far_forward/analysis/make_plots_zdc_sipmontile_hexplit.py $HEXPLIT_OUT_FILE ${RESULTS_PATH}


echo "making plots of energy residuals (AI)"
python benchmarks/far_forward/analysis/make_plots_zdc_sipmontile_ai.py benchmarks/far_forward/pointcloud/model/predictions_appended_model.npz results/far_forward/zdc_sipmontile/${PARTICLE}/

root_filesize=$(stat --format=%s "${JUGGLER_REC_FILE}")
if [[ "${JUGGLER_N_EVENTS}" -lt "500" ]] ; then
  # file must be less than 10 MB to upload
  if [[ "${root_filesize}" -lt "10000000" ]] ; then
    cp ${JUGGLER_SIM_FILE} results/far_forward/zdc_sipmontile/.
    cp ${JUGGLER_REC_FILE} results/far_forward/zdc_sipmontile/.
  fi
fi
