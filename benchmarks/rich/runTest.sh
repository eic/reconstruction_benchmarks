#!/bin/bash
#
# - calls scripts/simulate.py, passing along your arguments
# - calls gaudirun.py
#

# main simulation script
simScript=scripts/simulate.py
sim=benchmarks/rich/$simScript

# TODO: add additional argument to control whether npsim AND/OR juggler are run
# arguments
if [ $# -lt 1 ]; then echo """
USAGE: $0 [test_name] [$simScript args]
- output file names will be based on [test_name] (overridable with -o [filename])
- all other arguments, given below, are passed to $simScript:
`$sim | grep -v "output file"`
"""; exit 1; fi
outName=$1
shift
simArgs=$@

# environment setup (cf. common benchmarks env.sh)
export DETECTOR_PATH="$DETECTOR_PATH"
export JUGGLER_FILE_NAME_TAG="$outName"
export JUGGLER_SIM_FILE="sim_${JUGGLER_FILE_NAME_TAG}.root"
export JUGGLER_REC_FILE="rec_${JUGGLER_FILE_NAME_TAG}.root"
echo "** environment **"
print_env.sh

# run npsim wrapper
$sim -o$JUGGLER_SIM_FILE $simArgs
if [[ "$?" -ne "0" ]] ; then echo "ERROR running $sim"; exit 1; fi
echo "contents of $JUGGLER_SIM_FILE:"
rootls -t $JUGGLER_SIM_FILE

exit 0 # STOP ----------------------

# run juggler
xenv -x ${JUGGLER_INSTALL_PREFIX}/Juggler.xenv gaudirun.py benchmarks/rich/options/testIRT.py
if [[ "$?" -ne "0" ]]; then echo "ERROR running juggler"; exit 1; fi
