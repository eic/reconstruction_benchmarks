#!/bin/bash

# Common setup
source setup.sh

# Directory for results
mkdir -p results/profiling/igprofmem

export JUGGLER_LOG_FILE=results/profiling/igprofmem/${JUGGLER_REC_FILE/.root/.igprofmem.log.gz}

# Run Juggler in valgrind
gaudirun.py --profilerName=igprofMem --profilerOutput=${JUGGLER_LOG_FILE} \
  --pr
  ${OPTION_DIR}/full_reconstruction.py
if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running reconstruction (juggler)"
  exit 1
fi

igprof-analyse -d -v -g ${JUGGLER_LOG_FILE} >& igreport_perf.res
