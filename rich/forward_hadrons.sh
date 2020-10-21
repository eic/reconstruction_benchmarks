#!/bin/bash

if [[ ! -n  "${JUGGLER_DETECTOR}" ]] ; then
  export JUGGLER_DETECTOR="topside"
fi

if [[ ! -n  "${JUGGLER_N_EVENTS}" ]] ; then
  export JUGGLER_N_EVENTS=100
fi

if [[ ! -n  "${P_start}" ]] ; then
  export P_start=5.0
fi

if [[ ! -n  "${P_end}" ]] ; then
  export P_end=100.0
fi

if [[ ! -n  "${Angle_start}" ]] ; then
  export Angle_start=3.0
fi

if [[ ! -n  "${Angle_end}" ]] ; then
  export Angle_end=8.0
fi

export JUGGLER_FILE_NAME_TAG="emcal_uniform_electrons"
export JUGGLER_GEN_FILE="${JUGGLER_FILE_NAME_TAG}.hepmc"

export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"

echo "JUGGLER_N_EVENTS = ${JUGGLER_N_EVENTS}"
echo "JUGGLER_DETECTOR = ${JUGGLER_DETECTOR}"


# Build the detector constructors.
git clone https://eicweb.phy.anl.gov/EIC/detectors/${JUGGLER_DETECTOR}.git
mkdir ${JUGGLER_DETECTOR}/build
pushd ${JUGGLER_DETECTOR}/build
cmake ../. -DCMAKE_INSTALL_PREFIX=/usr/local && make -j30 install
popd

# generate the input events
# note datasets is now only used to develop datasets.
#git clone https://eicweb.phy.anl.gov/EIC/datasets.git datasets
python rich/scripts/rich_data_gen.py \
       ${JUGGLER_FILE_NAME_TAG}.hepmc \
       -n ${JUGGLER_N_EVENTS} \
       --pmin ${P_start} \
       --pmax ${P_end} \
       --angmin ${Angle_start} \
       --angmax ${Angle_end}

pushd ${JUGGLER_DETECTOR}
ls -l
# run geant4 simulations
python options/ForwardRICH/simu.py \
       --compact=${JUGGLER_DETECTOR}.xml \
       -i ../${JUGGLER_FILE_NAME_TAG} \
       -o ${JUGGLER_SIM_FILE}
       -n ${JUGGLER_N_EVENTS}

# @TODO changeable simulation file name and detector xml file name
xenv -x /usr/local/Juggler.xenv gaudirun.py ../rich/options/rich_reco.py
ls -l
popd

# @TODO add analysis scripts

