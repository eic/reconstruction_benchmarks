#!/bin/bash

# Common setup
source $(dirname ${0})/setup.sh

# Directory for results
mkdir -p results/profiling/igprofmem

export JUGGLER_LOG_FILE=results/profiling/igprofmem/$(basename ${JUGGLER_REC_FILE/.root/.igprofmem.log.gz})
export JUGGLER_REP_FILE=results/profiling/igprofmem/$(basename ${JUGGLER_REC_FILE/.root/.igprofmem.report.txt})

# Run Juggler in valgrind
gaudirun.py --profilerName=igprofMem --profilerOutput=${JUGGLER_LOG_FILE} \
  ${OPTION_DIR}/full_reconstruction.py
if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running reconstruction (juggler)"
  exit 1
fi

igprof-analyse -d -v -g ${JUGGLER_LOG_FILE} >& ${JUGGLER_REP_FILE}
