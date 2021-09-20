# training for a simple CNN
# @TODO remove hard-coded paths
import os
import pandas as pd
import numpy as np
from collections import OrderedDict
from scipy.interpolate import CubicSpline
# import tensorflow as tf
from tensorflow import keras
from tensorflow.keras import layers
from matplotlib import pyplot as plt
from matplotlib.ticker import MultipleLocator, FixedLocator
from matplotlib.colors import LogNorm

nametag = 'imcal'
etag = '1.0_1.0'
epoch = 10
# data_shape = (20, 20, 3)
data_shape = (9, 50, 4)
data_dir = r'D:\Data\EIC\ImagingCalorimetry\{name}_epi_{etag}'.format(name=nametag, etag=etag)
out_dir = r'C:\Users\cpeng\OneDrive\EIC\ImagingCalorimeter\AstroPix\hybrid\{name}_epi_{etag}'.format(name=nametag, etag=etag)
data = np.load(os.path.join(data_dir, 'data.npy'))
tags = np.load(os.path.join(data_dir, 'tag.npy'))

os.makedirs(out_dir, exist_ok=True)
# label converter
labels = OrderedDict([
    (11, (0, 'electron', r'$e^{-}$')),
    # (22, (1, 'photon', r'$\gamma$')),
    # (13, (2, 'muon', r'$\mu^{-}$')),
    (-211, (1, 'pion-', r'$\pi^{-}$')),
])
f = np.vectorize(lambda x: labels[x][0])
pid = f(tags.T[0])

indices = np.arange(len(data))
np.random.shuffle(indices)

id_train = indices[:int(len(data)*0.8)]
id_test = indices[int(len(data)*0.8):]
x_train = data[id_train]
y_train = pid[id_train]

x_test = data[id_test]
y_test = pid[id_test]

model = keras.Sequential([
    keras.layers.Conv2D(48, (2, 2), padding='same', activation="relu", input_shape=data_shape),
    keras.layers.MaxPooling2D((2, 2), strides=2),
    keras.layers.Dropout(0.25),
    keras.layers.Conv2D(96, (3, 3), padding='same', activation="relu"),
    keras.layers.MaxPooling2D((2, 2), strides=2),
    keras.layers.Dropout(0.3),
    keras.layers.Conv2D(48, (3, 3), padding='same', activation="relu"),
    keras.layers.MaxPooling2D((2, 2), strides=2),

    keras.layers.Flatten(),
    keras.layers.Dense(128, activation="relu"),
    keras.layers.Dropout(0.25),
    keras.layers.Dense(32, activation="relu"),
    keras.layers.Dense(2, activation="softmax")
])

model.compile(optimizer='adam',
              loss=keras.losses.SparseCategoricalCrossentropy(from_logits=False),
              metrics=['accuracy'])
history = model.fit(x_train, y_train, epochs=epoch, validation_data=(x_test, y_test))


prediction = model.predict(x_test)
result = prediction.argmax(axis=1)
pid_probs = []
for _, part in labels.items():
    mask = (y_test == part[0])
    res = result[mask]
    pid_probs.append(np.bincount(res, minlength=len(labels))/sum(mask))
pid_probs = np.asarray(pid_probs)

fig, ax = plt.subplots(1, 1, figsize=(8, 8), dpi=160)
ax.imshow(pid_probs, cmap='PuBu', norm=LogNorm(vmin=0.01, vmax=1))
ax.xaxis.set_major_locator(FixedLocator(np.arange(0, pid_probs.shape[0], step=1.0)))
ax.yaxis.set_major_locator(FixedLocator(np.arange(0, pid_probs.shape[1], step=1.0)))
ax.xaxis.set_minor_locator(FixedLocator(np.arange(0.5, pid_probs.shape[0], step=1.0)))
ax.yaxis.set_minor_locator(FixedLocator(np.arange(0.5, pid_probs.shape[1], step=1.0)))
ax.set_xticklabels([x[2] for _, x in labels.items()], fontsize=28)
ax.set_yticklabels([x[2] for _, x in labels.items()], fontsize=28)
for i in range(pid_probs.shape[0]):
    for j in range(pid_probs.shape[1]):
        color = 'k' if pid_probs[i, j] < 0.5 else 'w'
        text = ax.text(j, i, '{:.2f}%'.format(pid_probs[i, j]*100.), ha='center', va='center', color=color, fontsize=26)
ax.grid('-', color='k', which='minor')
fig.savefig(os.path.join(out_dir, 'pid_tag.png'))

model.save(os.path.join(out_dir, 'model_epch{:d}'.format(epoch)))

