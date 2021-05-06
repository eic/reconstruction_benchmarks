#!/bin/bash

while getopts n:p:e: flag
do
    case "${flag}" in
        n) nametag=${OPTARG};;
        p) particle=${OPTARG};;
        e) export CB_EMCAL_NUMEV=${OPTARG};;
    esac
done

if [[ ! -n  "${CB_EMCAL_NUMEV}" ]] ; then
    export CB_EMCAL_NUMEV=1000
fi

if [[ ! -n  "${CB_EMCAL_TEST_DETECTOR}" ]] ; then
    export CB_EMCAL_TEST_DETECTOR="barrel_ecal_test"
fi
# copy the compact files to detector path
cp benchmarks/sampling_ecal/compact/* ${DETECTOR_PATH}
export CB_EMCAL_COMPACT_PATH=${DETECTOR_PATH}/${CB_EMCAL_TEST_DETECTOR}.xml

if [[ ! -n "${CB_EMCAL_ENES}" ]] ; then
    export CB_EMCAL_ENES="0.1, 0.5, 1, 5, 10, 20"
fi

export CB_EMCAL_NAME_TAG="${nametag}"
export CB_EMCAL_GEN_FILE="${CB_EMCAL_NAME_TAG}.hepmc"

export CB_EMCAL_SIM_FILE="sim_${CB_EMCAL_NAME_TAG}.root"
export CB_EMCAL_REC_FILE="rec_${CB_EMCAL_NAME_TAG}.root"

echo "CB_EMCAL_NUMEV = ${CB_EMCAL_NUMEV}"
echo "CB_EMCAL_COMPACT_PATH = ${CB_EMCAL_COMPACT_PATH}"

# Directory for plots
mkdir -p results
CB_EMCAL_OPTION_DIR=benchmarks/sampling_ecal/options
CB_EMCAL_SCRIPT_DIR=benchmarks/sampling_ecal/scripts

# run simulation for different energies
IFS=',' read -ra ENES <<< "${CB_EMCAL_ENES}"
for i in "${ENES[@]}"; do
    # Generate the input events
    python benchmarks/sampling_ecal/scripts/gen_particles.py ${CB_EMCAL_GEN_FILE} \
        --angmin 70 --angmax 110 --pmin $i --pmax $i --particles="${particle}" -n ${CB_EMCAL_NUMEV}
    if [[ "$?" -ne "0" ]] ; then
        echo "ERROR running script: generating input events"
        exit 1
    fi
    ls -lh ${CB_EMCAL_GEN_FILE}
    # Run geant4 simulations
    npsim --runType batch \
          -v WARNING \
          --numberOfEvents ${CB_EMCAL_NUMEV} \
          --compactFile ${CB_EMCAL_COMPACT_PATH} \
          --inputFiles ${CB_EMCAL_GEN_FILE} \
          --outputFile ${CB_EMCAL_SIM_FILE}

    if [[ "$?" -ne "0" ]] ; then
        echo "ERROR running npdet"
        exit 1
    fi
    rootls -t "${CB_EMCAL_SIM_FILE}"

    gaudirun.py ${CB_EMCAL_OPTION_DIR}/sampling_cluster3d.py
    if [[ "$?" -ne "0" ]] ; then
        echo "ERROR running juggler"
        exit 1
    fi
    python ${CB_EMCAL_SCRIPT_DIR}/resolutions.py ${CB_EMCAL_REC_FILE} -o results \
        --save "results/eres_fit_{energy:d}.csv"
done


