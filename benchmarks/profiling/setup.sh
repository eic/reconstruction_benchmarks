if [[ ! -n  "${JUGGLER_N_EVENTS}" ]] ; then
  export JUGGLER_N_EVENTS=1000
fi

if [[ ! -n "${JUGGLER_DETECTOR}" ]] ; then
  export JUGGLER_DETECTOR="athena"
fi

if [[ ! -n "${JUGGLER_INSTALL_PREFIX}" ]] ; then
  export JUGGLER_INSTALL_PREFIX="/usr/local"
fi

if [[ ! -n "${DETECTOR_PATH}" ]] ; then
  export DETECTOR_PATH="/opt/detector/share/${JUGGLER_DETECTOR}"
fi

export JUGGLER_FILE_NAME_TAG="profiling"
export JUGGLER_GEN_FILE="gen_${JUGGLER_FILE_NAME_TAG}.hepmc"
export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"

# Using 'full' reconstructions for profiling
export OPTION_DIR=benchmarks/full/options
