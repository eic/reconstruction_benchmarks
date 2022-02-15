#!/bin/bash

#---------------------------------------------------#
# Run IRT algorithm benchmarks                      #
# - calls scripts/simulate.py (which wraps npsim)   #
# - calls gaudirun.py to run Juggler IRT algorithm  #
# Author: C. Dilks                                  #
#---------------------------------------------------#

# settings
set -e
sim=simulate.py
scriptDir=benchmarks/rich/scripts

# print help
usage() { echo """
USAGE: $0 [test_name] [control_mode] [$sim args]
- these arguments are required:
  - [test_name]: output file names will be based on [test_name]
  - [control_mode]: integer specifying what to run:
    - 0: run npsim and juggler
    - 1: run npsim only
    - 2: run juggler only
- additional arguments are passed to $sim, the npsim wrapper:
  - pass no arguments if running juggler only
  - some $sim arguments may override other arguments, such as
    output file name
  - usage guide is below:
`$scriptDir/$sim`
"""
}
err() { echo "ERROR: $@" >&2; }

# read arguments
if [ $# -lt 2 ]; then usage; exit 1; fi
outName=$1
controlMode=$2
shift; shift
simArgs=$@
case $controlMode in
  0) echo "control mode: run npsim and juggler";;
  1) echo "control mode: run npsim only";;
  2) echo "control mode: run juggler only";;
  *) err "unknown control mode $controlMode"; exit 1;;
esac

# parse some simulate.py options that are needed herein
zDirection=-1
nEvents=10
while getopts ":d:n:" simOpt $simArgs; do
  case $simOpt in
    d) zDirection=$OPTARG;;
    n) nEvents=$OPTARG;;
  esac
done


#################################################################
# setup

# environment setup (cf. common benchmarks env.sh)
# - we use an additional variable, $RICH_DETECTOR, to determine which RICH to use
export DETECTOR_PATH="$DETECTOR_PATH"
export JUGGLER_FILE_NAME_TAG="$outName"
export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_N_EVENTS=$nEvents
export RICH_DETECTOR=$([ $zDirection -lt 0 ] && echo "PFRICH" || echo "DRICH" )
echo "** environment **"
print_env.sh
echo "RICH_DETECTOR:              $RICH_DETECTOR"

# CI artifacts directory
artifactsDir="results/rich"
mkdir -p $artifactsDir


#################################################################
# functions

# print info in a box
function printBox {
  sep="=================================================="
  printf "%s\n%s\n%s\n" $sep "$*" $sep
}

# execution function: prints the command, runs the command, prints exit code
function exe {
  printBox "RUNNING $*"
  $*
  printBox "EXIT CODE: $?"
}

# finalize function: print out some info at the end, no matter the exit condition
function finalize {
  exeExit=$? # get the exit code (must be the first line of this function)
  echo ""
  printBox "FINISHED, with exit code $exeExit"
  echo ""
  wd=$(pwd)
  if [[ "$controlMode" -ne "2" ]]; then printf "%25s: %s\n" "Simulation Output"     "$wd/$JUGGLER_SIM_FILE"; fi
  if [[ "$controlMode" -ne "1" ]]; then printf "%25s: %s\n" "Reconstruction Output" "$wd/$JUGGLER_REC_FILE"; fi
  printf "%25s: %s\n" "Artifacts Directory" "$wd/$artifactsDir"
  echo ""
}
trap finalize EXIT


#################################################################
# simulation

# run npsim wrapper, and draw hits
if [[ "$controlMode" -ne "2" ]]; then
  exe $scriptDir/$sim -o $(pwd)/$JUGGLER_SIM_FILE $simArgs
  exe root -b -q -l $scriptDir/draw_histos.C'("'$JUGGLER_SIM_FILE'","'$RICH_DETECTOR'")'
fi


#################################################################
# reconstruction

# run juggler
if [ "$controlMode" -ne "1" ]; then
  exe gaudirun.py benchmarks/rich/options/${RICH_DETECTOR}_irt.py
  # TODO: call post-IRT analysis scripts here, and produce artifacts (performance plots!)
fi
