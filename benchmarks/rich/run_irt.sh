#!/bin/bash

#---------------------------------------------------#
# Run IRT algorithm benchmarks                      #
# - calls scripts/simulate.py (which wraps npsim)   #
# - calls gaudirun.py to run Juggler IRT algorithm  #
# Author: C. Dilks                                  #
#---------------------------------------------------#

# main simulation script
sim=simulate.py
scriptDir=benchmarks/rich/scripts

# arguments
if [ $# -lt 2 ]; then echo """
USAGE: $0 [test_name] [control_mode] [$sim args]
- the first two arguments are required:
  - [test_name]: output file names will be based on [test_name]
  - [control_mode]: integer specifying what to run:
    - 0: run npsim and juggler
    - 1: run npsim only
    - 2: run juggler only
- additional arguments are passed to $sim; usage guide:
`$scriptDir/$sim`
"""; exit 1; fi
outName=$1
controlMode=$2
shift; shift
simArgs=$@

# check arguments
err() { echo "ERROR: $@" >&2; }
case $controlMode in
  0) echo "control mode: run npsim and juggler";;
  1) echo "control mode: run npsim only";;
  2) echo "control mode: run juggler only";;
  *) err "unknown control mode $controlMode"; exit 1;;
esac

# environment setup (cf. common benchmarks env.sh)
export DETECTOR_PATH="$DETECTOR_PATH"
export JUGGLER_FILE_NAME_TAG="$outName"
export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"
echo "** environment **"
print_env.sh

# CI artifacts directory
mkdir -p results/rich

# run npsim wrapper, and draw hits
if [[ "$controlMode" -ne "2" ]]; then
  $scriptDir/$sim -o $JUGGLER_SIM_FILE $simArgs
  if [[ "$?" -ne "0" ]]; then err "errors in $sim"; exit 1; fi
  root -b -q -l $scriptDir/draw_histos.C'("'$JUGGLER_SIM_FILE'")'
  if [[ "$?" -ne "0" ]]; then err "errors in drawing RICH histograms"; exit 1; fi
fi

echo "stop before Juggler"; exit 0; ### STOP

# run juggler
if [ "$controlMode" -ne "1" ]; then
  xenv -x ${JUGGLER_INSTALL_PREFIX}/Juggler.xenv gaudirun.py benchmarks/rich/options/irt.py
  if [[ "$?" -ne "0" ]]; then err "errors in Juggler"; exit 1; fi
  # TODO: move any output files, histograms, etc. to results/rich for artifacts collection
fi
