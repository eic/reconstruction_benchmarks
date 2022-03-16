import os
import pandas as pd
import numpy as np
from collections import OrderedDict
from scipy.interpolate import CubicSpline
import uproot as uproot
import matplotlib.pyplot as plt
import logging
import sys
import subprocess
import argparse

import tensorflow as tf
from tensorflow import keras
from tensorflow.keras import layers
import matplotlib as mpl
from matplotlib.ticker import MultipleLocator, FixedLocator, MaxNLocator
from matplotlib.colors import LogNorm
from particle import Particle

print("Num GPUs Available: ", len(tf.config.list_physical_devices('GPU')))

# os.environ["CUDA_VISIBLE_DEVICES"] = "-1"
# 5 layers 0-1-2-6-9
# 6 layers 0-1-2-3-4-6-9


def get_layer_cum_edeps(edep):
    return np.tile(np.arange(edep.shape[1]), (edep.shape[0], 1)).flatten(), np.cumsum(edep, axis=1).flatten()


def draw_layer_edep(edep, label=''):
    layer_num, edep_val = get_layer_cum_edeps(edep)
    figure, axis = plt.subplots(figsize=(16, 9), dpi=120)
    axis.hist2d(layer_num, edep_val,
                bins=(np.arange(0.5, edep.shape[1] + 0.5, step=1.0), 100), norm=mpl.colors.LogNorm())
    axis.grid(linestyle=':')
    axis.set_axisbelow(True)
    axis.tick_params(labelsize=24, direction='in', which='both')
    axis.set_ylabel('Cumulative Edep (MeV)', fontsize=24)
    axis.set_xlabel('Layer number', fontsize=24)
    axis.xaxis.set_major_locator(MaxNLocator(edep.shape[1], integer=True))
    if label:
        axis.set_title(label, fontsize=26)
    return figure, axis

parser = argparse.ArgumentParser()
parser.add_argument('-t', '--nametag', type=str, default='IMCAL_ML', help='Name tag for output files.')
parser.add_argument('--pmin', type=float, default=0.5, help='Minimum momentum of particles.')
parser.add_argument('--pmax', type=float, default=10, help='Maximum momentum of particles.')
args = parser.parse_args()
kwargs = vars(args)

train_model = True
do_epcut = False
#nametag = 'imcal'
#partag = 'epimuphka'
#prange = (0.5, 10.0)
#etag = '{:.1f}_{:.1f}_combined'.format(*prange)
epoch = 20
data_shape = (29, 20, 5)
#data_dir = r'sim_output/tag_data/{name}_{part}_{etag}'.format(name=nametag, part=partag, etag=etag)
#out_dir = r'sim_output/tag_data/output/{name}_{part}_{etag}'.format(name=nametag, part=partag, etag=etag)
data_dir = os.path.join('sim_output/tag_data/', '{nametag}_{pmin}_{pmax}_combined'.format(**kwargs))
out_dir = os.path.join('sim_output/tag_data/output/', '{nametag}_{pmin}_{pmax}_combined'.format(**kwargs))
raw_data = np.load(os.path.join(data_dir, 'data.npy'))
raw_tags = np.load(os.path.join(data_dir, 'tag.npy'))
edeps = np.load(os.path.join(data_dir, 'edep.npy'))

# for interlayered data, null the last few layers
astro_nlayers = 9
astro_nlayers_used = [0, 1, 2, 3, 4]
astro_nlayers_not_used = [2*i for i in np.arange(astro_nlayers) if i not in astro_nlayers_used]
if len(astro_nlayers_used) and len(astro_nlayers_not_used):
    raw_data[:, astro_nlayers_not_used] = 0

os.makedirs(out_dir, exist_ok=True)
# label converter
labels = OrderedDict([
    (pid, [i, Particle.from_pdgid(pid).name, ''])
     for i, pid in enumerate(sorted(np.unique(raw_tags.T[0].astype(int)), key=lambda x: np.abs(x)))
])

# add some labels in latex format
name_dict = {'gamma': r'$\gamma$', '-': '$^-$', '+': '$^+$', 'pi': r'$\pi$', 'mu': r'$\mu$'}
for pid, (i, name, _) in labels.items():
    labelstr = name
    for str1, str2 in name_dict.items():
        labelstr = labelstr.replace(str1, str2)
    labels[pid][2] = labelstr

part_weights = {pid: 1.0 for pid, _ in labels.items()}
part_weights.update({
    11: 1.0,
    -211: 10.0,
})

begin_layer, end_layer = 0, 9
epcut = 0.085
if do_epcut:
    epi_ids = (11, -211)    # (11, -211)
    # Eoverp cut in tags data
    eovp = np.sum(edeps[:, begin_layer:end_layer], axis=1)*1e-3/raw_tags.T[1]
    emask = raw_tags.T[0] == epi_ids[0]
    pimask = raw_tags.T[0] == epi_ids[1]

    epmask = tuple([eovp > epcut])
    ep_eff = sum(raw_tags[epmask].T[0] == 11) / sum(emask)
    ep_rej = 1. - sum(raw_tags[epmask].T[0] == -211) / sum(pimask)

    bins = np.linspace(0, 0.15, 151)
    fig, ax = plt.subplots(figsize=(12, 9), dpi=120)
    ax.hist(eovp[emask], histtype='step', density=True, bins=bins, label=labels[epi_ids[0]][2])
    ax.hist(eovp[pimask], histtype='step', density=True, bins=bins, label=labels[epi_ids[1]][2])
    ax.axvline(epcut, color='k')
    ax.set_xlabel('Edep / p', fontsize=24)
    ax.set_ylabel('Normalized Counts', fontsize=24)
    ax.tick_params(labelsize=24)
    ax.legend(fontsize=24)
    ax.text(0.2, 0.9, '$e$ eff. = {:.2f}%\n$\pi$ rej. = {:.2f}%'.format(ep_eff*100., ep_rej*100.),
            fontsize=24, transform=ax.transAxes, ha='left', va='top')
    ax.set_title('$E/p > {:.2f}$% @ {:d} - {:d} X$_0$'.format(epcut*100., begin_layer, end_layer), fontsize=24)
    fig.savefig(os.path.join('results/ml/models/emcal/', 'pre_epcut.png'))

    fig, _ = draw_layer_edep(edeps[emask], 'Cumulative Edep over layer for electrons')
    fig.savefig(os.path.join('results/ml/models/emcal/', 'cum_edep_el.png'))
    fig, _ = draw_layer_edep(edeps[pimask], 'Cumulative Edep over layer for pions')
    fig.savefig(os.path.join('results/ml/models/emcal/', 'cum_edep_pi.png'))

    data = raw_data[epmask]
    tags = raw_tags[epmask]

else:
    ep_eff = 1.0
    ep_rej = 0.
    data = raw_data
    tags = raw_tags

pid = np.vectorize(lambda x: labels[x][0])(tags.T[0])
weights = np.vectorize(lambda x: part_weights[x])(tags.T[0])

if train_model:
    indices = np.arange(len(data))
    np.random.shuffle(indices)
    id_train = indices[:int(len(data)*0.8)]
    id_valid = indices[int(len(data)*0.8):]
    x_train = data[id_train]
    y_train = pid[id_train]
    w_train = weights[id_train]

    x_valid = data[id_valid]
    y_valid = pid[id_valid]
    w_valid = weights[id_valid]

    model = keras.Sequential([
        keras.layers.Conv2D(64, (3, 3), padding='same', activation='relu', input_shape=data_shape),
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
        keras.layers.Dense(len(labels), activation='softmax')
    ])

    model.compile(optimizer=keras.optimizers.Adam(learning_rate=1e-4),
                  loss=keras.losses.SparseCategoricalCrossentropy(from_logits=False),
                  metrics=['accuracy'])
    history = model.fit(x_train, y_train,
                        epochs=epoch, sample_weight=w_train, validation_data=(x_valid, y_valid, w_valid))
    model.save(os.path.join('results/ml/models/emcal/', 'model_epch{:d}'.format(epoch)))
    
    converter = tf.lite.TFLiteConverter.from_keras_model(model)
    tflite_model = converter.convert()
    
    with open(os.path.join('results/ml/models/emcal/', 'lite_model_{nametag}.tflite'.format(**kwargs)), 'wb') as f:
        f.write(tflite_model)
else:
    model = keras.models.load_model(os.path.join('results/ml/models/emcal/', 'model_epch{:d}'.format(epoch)))
# ---- general ----
# x_test = data
# y_test = pid
# prediction = model.predict(x_test)
# result = prediction.argmax(axis=1)
# pid_probs = []
# for _, part in labels.items():
#     mask = (y_test == part[0])
#     res = result[mask]
#     pid_probs.append(np.bincount(res, minlength=len(labels))/sum(mask))
# pid_probs = np.asarray(pid_probs)

# predictions
x_test = data
y_test = pid
prediction = model.predict(x_test)

# two labels (pion - electron)
if len(labels) == 2:
    # --- pion - electron ----
    pion_prob_cut = 0.5
    pid_probs = np.zeros(shape=(2, 2))
    fig, ax = plt.subplots(1, 1, figsize=(8, 6), dpi=160)
    ax.set_yscale('log')
    ax.set_ylabel('Counts', fontsize=24)
    ax.set_xlabel(r'$P_{\pi}$', fontsize=24)
    ax.tick_params(direction='in', which='both', labelsize=24)
    for i, (_, part) in enumerate(labels.items()):
        mask = (y_test == part[0])
        probs = prediction[mask]
        ax.hist(probs.T[1], histtype='step', bins=np.linspace(0, 1, 101), label=part[1])
        pid_probs[i][0] = sum(probs.T[1] < pion_prob_cut) / float(len(probs))
        pid_probs[i][1] = 1. - pid_probs[i][0]
    ax.axvline(x=pion_prob_cut, lw=2, color='k', ls='--')
    ax.text(0.55, 0.9, '$e$ eff. = {:.2f}%\n$\pi$ rej. = {:.2f}%'.format(pid_probs[0][0]*100., pid_probs[1][1]*100.),
            fontsize=24, transform=ax.transAxes, ha='left', va='top')
    ax.legend(fontsize=24, loc='lower left')
    fig.savefig(os.path.join('results/ml/models/emcal/', 'pid_tag_hist.png'))
    fig.savefig(os.path.join('results/ml/models/emcal/', 'pid_tag_hist.pdf'))
    # --- pion - electron ----
    result_text = open(os.path.join(out_dir, 'rejection_result.txt'), 'w')
    lines = [
        'E/p cut position: {:.4f}, layer {:d} to {:d}, E/p efficiency: {:.4f}%, rejection power: {:.4f}'\
        .format(epcut, begin_layer, end_layer, ep_eff*100., 1./(1. - ep_rej)),
    ] if do_epcut else []
    lines += [
        'ML training weight: {}, pion cut position: {:.4f}, ML efficiency: {:.4f}%, rejection power: {:.4f}'\
        .format(list(part_weights.values()), pion_prob_cut, pid_probs[0][0]*100., 1./(1. - pid_probs[1][1])),
        'combined efficiency: {:.2f}%, rejection power: {:.1f}'\
        .format(pid_probs[0][0]*ep_eff*100., 1./((1. - ep_rej)*(1. - pid_probs[1][1]))),
    ]
    result_text.write('\n'.join(lines))
    result_text.close()
    print('\n'.join(lines))

else:
    # --- multi-particles ---
    pid_probs = np.zeros(shape=(len(labels), len(labels)))
    fig, ax = plt.subplots(1, 1, figsize=(12, 8), dpi=160, gridspec_kw={'left': 0.15, 'right': 0.95})
    ax.set_yscale('log')
    ax.set_ylabel('Counts', fontsize=26)
    ax.set_xlabel(r'Likelihood of the Corresponding Label', fontsize=26)
    ax.tick_params(direction='in', which='both', labelsize=26)
    # label with maximum likelihood
    for _, (i, part, label) in labels.items():
        mask = (y_test == i)
        probs = prediction[mask]
        pred_labels = probs.argmax(axis=1)
        ax.hist(probs.T[i], histtype='step', bins=np.linspace(0, 1, 101), label=label)
        for _, (j, _, _) in labels.items():
            pid_probs[i][j] = np.sum(pred_labels == j)/float(np.sum(mask))

    ax.legend(fontsize=26, loc='upper center', ncol=3, handletextpad=0.3, columnspacing=0.6)
    fig.savefig(os.path.join('results/ml/models/emcal/', 'pid_tag_hist.png'))
    fig.savefig(os.path.join('results/ml/models/emcal/', 'pid_tag_hist.pdf'))

    # --- multi-particles ---
fig, ax = plt.subplots(1, 1, figsize=(8, 8), dpi=160, gridspec_kw={'left': 0.15, 'right': 0.95})
ax.imshow(pid_probs, cmap='PuBu', norm=LogNorm(vmin=0.01, vmax=1))
ax.xaxis.set_major_locator(FixedLocator(np.arange(0, pid_probs.shape[0], step=1.0)))
ax.yaxis.set_major_locator(FixedLocator(np.arange(0, pid_probs.shape[1], step=1.0)))
ax.xaxis.set_minor_locator(FixedLocator(np.arange(0.5, pid_probs.shape[0], step=1.0)))
ax.yaxis.set_minor_locator(FixedLocator(np.arange(0.5, pid_probs.shape[1], step=1.0)))
ax.set_xticklabels([x[2] for _, x in labels.items()], fontsize=26, va='bottom')
ax.set_yticklabels([x[2] for _, x in labels.items()], fontsize=26, ha='left')
ax.tick_params(bottom=False, left=False, which='both')
ax.tick_params(pad=30, axis='x')
ax.tick_params(pad=40, axis='y')
ax.set_ylabel('Truth', fontsize=26)
ax.set_xlabel('Classification', fontsize=26)
for i in range(pid_probs.shape[0]):
    for j in range(pid_probs.shape[1]):
        color = 'k' if pid_probs[i, j] < 0.15 else 'w'
        text = ax.text(j, i, '{:.2f}%'.format(pid_probs[i, j]*100.), ha='center', va='center',
                       color=color, fontsize=28 - len(labels)*2)
ax.grid('-', color='k', which='minor')
fig.savefig(os.path.join('results/ml/models/emcal/', 'pid_tag.png'))
fig.savefig(os.path.join('results/ml/models/emcal/', 'pid_tag.pdf'))
