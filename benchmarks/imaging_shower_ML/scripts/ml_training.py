'''
    Script for supervised training of a simple ML model using Tensorflow 2.
    ML e/pi separation for imaging barrel ecal.

    Chao Peng (ANL)
    2022/11/11
'''
import os
import sys
import json
import argparse
import pandas as pd
import numpy as np
import ROOT
from collections import OrderedDict

import matplotlib as mpl
import matplotlib.pyplot as plt
from matplotlib.ticker import MultipleLocator, FixedLocator, MaxNLocator
from matplotlib.colors import LogNorm

import tensorflow as tf
from tensorflow import keras
from tensorflow.keras import layers

from utils import imcal_info


# default color cycle of matplotlib
prop_cycle = plt.rcParams['axes.prop_cycle']
colors = prop_cycle.by_key()['color']


# full name, short name, latex str
PARTICLE_DICT = OrderedDict([
    (11, ('electron', 'electron', '$e^-$')),
    (-211, ('pion-minus', 'pion-', '$\pi^-$')),
    ])



def count_pid_labels(labels, pid_label_dict):
    result = OrderedDict()
    result['total'] = len(labels)
    counts = np.bincount(labels)
    label_pid_dict = {i: pid for pid, i in pid_label_dict.items()}
    for i, cnt in enumerate(counts):
        if cnt == 0 and i not in label_pid_dict.values():
            continue
        pid = label_pid_dict.get(i)
        particle = PARTICLE_DICT.get(pid, (pid, pid, pid))
        # print(i, pid, cnt, particle)
        result[str(particle[1])] = '{:d}'.format(cnt)
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser()

    parser.add_argument(
            'data_store', type=str,
            help='path to data store.'
            )
    parser.add_argument(
            '-o', type=str,
            dest='outdir',
            default='ml_result',
            help='output directory.'
            )
    parser.add_argument(
            '-s', '--seed', type=int,
            default=-1,
            help='random seed.'
            )
    parser.add_argument(
            '-t', '--name-tag', type=str,
            dest='ntag',
            default='imcal_ml',
            help='name tag for output files/models.'
            )
    parser.add_argument(
            '--test-size', type=float,
            default=0.2,
            help='relative size of test samples (between 0-1).'
            )
    parser.add_argument(
            '--epochs', type=int,
            default=20,
            help='epochs for ML training.'
            )
    parser.add_argument(
            '--batch-size', type=int,
            default=512,
            help='batch size for ML training.'
            )
    parser.add_argument(
            '-e', '--efficiency', type=float,
            dest='eff',
            default=0.98,
            help='targeted efficiency from the cuts.'
            )
    parser.add_argument(
            '--read-model', action='store_true',
            default=False,
            help='read a trained model'
            )
    parser.add_argument(
            '--read-model-path', type=str,
            default='',
            help='only used when --read-model is enabled, if not specified it reads the model from saving path.'
            )
    # weights
    for key, (name, sname, latex) in PARTICLE_DICT.items():
        parser.add_argument(
            '--weight-{}'.format(name), type=float,
            default=1.0,
            help='estimator weight for {} particles.'.format(name)
            )
    args = parser.parse_args()
    kwargs = vars(args)

    os.makedirs(args.outdir, exist_ok=True)

    if args.seed > 0:
        np.random.seed(args.seed)
        tf.random.seed(args.seed)

    df = pd.read_hdf(args.data_store, key=imcal_info.ml_data_key)
    # NOTE: assumed event index is exactly the same as df
    dft = pd.read_hdf(args.data_store, key=imcal_info.truth_data_key)
    print(dft['PDG'].value_counts())

    # fill dictionary if not pre-defined
    data_pid = dft['PDG'].unique()
    for pid in data_pid:
        if pid not in PARTICLE_DICT.keys():
            print('WARNING = ML training: particle ({}) not found in dictionary, update the script to include it.'\
                    .format(pid))
            PARTICLE_DICT[pid] = ('particle_{:d}'.format(pid), 'PDG_{:d}'.format(pid), 'PDG_{:d}'.format(pid))

    # build labels and weights for particles
    # NOTE: pid follows the dictionary orders
    pid_labels = OrderedDict()
    pid_weights = OrderedDict()
    for pid, (pname, _, _) in PARTICLE_DICT.items():
        if pid not in data_pid:
            continue
        pid_weights[pid] = kwargs.get('weight_{}'.format(pname.replace('-', '_')), 1.0)
        pid_labels[pid] = len(pid_labels)
    print(pid_labels)
    print(pid_weights)

    # data shape
    # NOTE: number of layers for combined data
    nlayers = imcal_info.nlayers_img + imcal_info.nlayers_scfi
    # NOTE: index levels should be [event, layer_type, layer, hit], change the code if data structure is changed
    nhits = df.index.levels[-1].max()

    # training datasets
    xdata = df.values.reshape(len(dft), nlayers, nhits, len(df.columns))
    ydata = dft['PDG'].map(pid_labels).values
    wdata = dft['PDG'].map(pid_weights).values

    # seperate train and test data
    indices = np.arange(len(xdata))
    np.random.shuffle(indices)
    id_train = indices[int(len(indices)*args.test_size):]
    id_test = indices[:int(len(indices)*args.test_size)]
    # test data will be used for benchmarking, no need for sampling weights
    xtrain, ytrain, wtrain = xdata[id_train], ydata[id_train], wdata[id_train]
    xtest, ytest = xdata[id_test], ydata[id_test]

    # try to use GPUs
    # tf.debugging.set_log_device_placement(True)
    gpus = tf.config.list_logical_devices('GPU')
    print("Number of GPUs Available: ", len(gpus))
    strategy = tf.distribute.MirroredStrategy(gpus)
    if args.read_model:
        model_path = os.path.join(args.outdir, '{}_model'.format(args.ntag))
        if args.read_model_path:
            model_path = args.read_model_path
        model = keras.models.load_model(model_path)
    else:
        with strategy.scope():
            train_dataset = tf.data.Dataset.from_tensor_slices((xtrain, ytrain, wtrain))
            model = keras.Sequential([
                keras.layers.Conv2D(64, (3, 3), padding='same', activation='relu', input_shape=xdata.shape[1:]),
                # keras.layers.MaxPooling2D((2, 2), strides=2),
                keras.layers.Dropout(0.25),
                keras.layers.Conv2D(128, (2, 2), padding='same', activation='relu'),
                # keras.layers.MaxPooling2D((2, 2), strides=2),
                keras.layers.Dropout(0.3),
                keras.layers.Conv2D(64, (2, 2), padding='same', activation='relu'),
                # keras.layers.MaxPooling2D((2, 2), strides=2),

                keras.layers.Flatten(),
                keras.layers.Dense(128, activation='relu'),
                keras.layers.Dropout(0.25),
                keras.layers.Dense(32, activation='relu'),
                keras.layers.Dense(len(pid_labels), activation='softmax')
            ])

            model.compile(optimizer=keras.optimizers.Adam(learning_rate=1e-4),
                          loss=keras.losses.SparseCategoricalCrossentropy(from_logits=False),
                          metrics=['accuracy'])
            history = model.fit(train_dataset.batch(args.batch_size), epochs=args.epochs)
            model.save(os.path.join(args.outdir, '{}_model'.format(args.ntag)))

    # benchmark
    prediction = model.predict(xtest)

    # cut label probability
    # NOTE: assumed two-labels (electron, pion) and ordered (see dictionary)
    pid_probs = np.zeros(shape=(2, 2))
    fig, ax = plt.subplots(1, 1, figsize=(12, 9), dpi=160)

    # cut position (try to keep the targeted efficiency)
    epi_probs = prediction[ytest == 0].T[1]
    pion_prob_cut = np.percentile(epi_probs, args.eff*100.)
    eff_string = ''
    for pid, ilbl in pid_labels.items():
        mask = (ytest == ilbl)
        probs = prediction[mask]
        label = PARTICLE_DICT.get(pid, [''])[-1]

        ax.hist(probs.T[1], bins=np.linspace(0, 1, 101), label=label, color=colors[ilbl], ec=colors[ilbl], alpha=0.5)

        pid_probs[ilbl][0] = sum(probs.T[1] < pion_prob_cut) / float(len(probs))
        pid_probs[ilbl][1] = 1. - pid_probs[ilbl][0]
        if pid == -211 or pid == 211:
            eff_string += '{} rej. = {:.2f}%'.format(label, pid_probs[ilbl][1]*100.)
        else:
            eff_string += '{} eff. = {:.2f}%\n'.format(label, pid_probs[ilbl][0]*100.)
    ax.axvline(x=pion_prob_cut, lw=2, color='k', ls='--')
    ax.set_yscale('log')
    ax.set_ylabel('Counts', fontsize=24)
    ax.set_xlabel(r'$P_{\pi}$', fontsize=24)
    ax.tick_params(direction='in', which='both', labelsize=24)
    ax.text(0.55, 0.9, eff_string, fontsize=24, transform=ax.transAxes, ha='left', va='top')
    ax.legend(fontsize=24, ncol=4, loc='upper center', bbox_to_anchor=(0.5, 1.12),)
    fig.savefig(os.path.join(args.outdir, '{}_pid_hist.pdf'.format(args.ntag)))

    # save result
    result = OrderedDict(
            training= OrderedDict(
                epochs=args.epochs,
                batch_size=args.batch_size,
                sample_size=count_pid_labels(ytrain, pid_labels),
                sample_weights={PARTICLE_DICT.get(pid)[1]: weight for pid, weight in pid_weights.items()},
                targeted_efficiency=args.eff,
                pion_prob_cut=pion_prob_cut,
                ),

            test=OrderedDict(
                sample_size=count_pid_labels(ytest, pid_labels),
                el_eff=pid_probs[0][0],
                pi_rej=pid_probs[1][1],
                )
            )
    res_json = json.dumps(result, indent=4)
    with open(os.path.join(args.outdir, '{}_result.json'.format(args.ntag)), 'w') as outfile:
        outfile.write(res_json)

