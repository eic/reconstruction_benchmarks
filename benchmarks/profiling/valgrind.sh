#!/bin/bash

# Common setup
source $(dirname ${0})/setup.sh

# Directory for results
mkdir -p results/profiling/valgrind

export JUGGLER_LOG_FILE=results/profiling/valgrind/$(basename ${JUGGLER_REC_FILE/.root/.valgrind.log})

# Run only 10 events
export JUGGLER_N_EVENTS=10

# Run Juggler in valgrind
gaudirun.py --profilerName=valgrindmemcheck --profilerOutput=${JUGGLER_LOG_FILE} \
  --profilerExtraOptions=__suppressions=$ROOTSYS/etc/valgrind-root.supp \
  ${OPTION_DIR}/full_reconstruction.py
if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running reconstruction (juggler)"
  exit 1
fi

tail -n 18 ${JUGGLER_LOG_FILE}
