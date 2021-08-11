#!/bin/bash

# Common setup
source $(dirname ${0})/setup.sh

# Run geant4 simulations
if [ ! -f ${JUGGLER_SIM_FILE} ] ; then
  npsim --runType batch \
        -v WARNING \
        --part.minimalKineticEnergy "1*TeV" \
        --numberOfEvents ${JUGGLER_N_EVENTS} \
        --compactFile ${DETECTOR_PATH}/${JUGGLER_DETECTOR}.xml \
        --enableGun \
        --gun.energy "10*GeV" --gun.particle "e-" \
        --gun.thetaMin "3*deg" --gun.thetaMax "177*deg" \
        --gun.distribution "cos(theta)" \
        --outputFile ${JUGGLER_SIM_FILE}
fi
if [[ "$?" -ne "0" ]] ; then
  echo "ERROR running npdet"
  exit 1
fi
