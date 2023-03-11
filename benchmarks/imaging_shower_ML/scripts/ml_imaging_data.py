"""
    A script to prepare datasets for ML training.
    It may also apply E/p cut to clean-up the samples

    Chao Peng (ANL)
    2022/11/13
"""
import ROOT
import os
import gc
import sys
import json
import glob
import h5py
import numpy as np
import pandas as pd
import argparse
from utils import flatten_collection, cartesian_to_polar, imcal_info
from matplotlib import pyplot as plt


pd.set_option('display.max_rows', 500)


# only positive weights are returned
# basis defines the minimum contribution (4.6 is about 1%)
def log_weights(val, basis=4.6):
    w = np.log(val) + basis
    return np.clip(w, 0., None)


def hits2image(rhits, n_eta=224, n_phi=224, s_eta=0.001, s_phi=0.001):
    hits_data = np.array([(h.position.x, h.position.y, h.position.z, h.energy, h.layer) for h in rhits])
    r, theta, phi, rxy, eta = cartesian_to_polar(*hits_data.T[:3])

    # cluster center
    etot = np.sum(hits_data.T[3])
    eratio = hits_data.T[3]/etot
    logw = log_weights(eratio, 6.92)
    wtot = np.sum(logw)
    xc, yc, zc = np.sum(logw/wtot*hits_data.T[:3], axis=1)
    rc, thetac, phic, r0c, etac = cartesian_to_polar(xc, yc, zc)
    # print(xc, yc, zc, etac, phic)

    # data
    ml_data = np.zeros(shape=(n_eta, n_phi, 5), dtype=float)
    jvec, kvec = np.floor((eta - etac)/s_eta + n_eta/2.).astype(int), np.floor((phi - phic)/s_phi + n_phi/2.).astype(int)
    layers = hits_data.T[4].astype(int) - 1
    for j, k, er, l in zip(jvec, kvec, eratio, layers):
        if j < neta and j >= 0 and k < n_phi and k >=0:
            # ml_data[j, k, l] += er
            ml_data[j, k, 0] += er
            ml_data[j, k, 1] += 1.0
            if l == 0:
                ml_data[j, k, 2] += er
            if l == 1:
                ml_data[j, k, 3] += er
            if l == 5:
                ml_data[j, k, 4] += er
    ml_data[:, :, 1] /= len(hits_data)
    return ml_data


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Visualize the cluster (layer-wise) from analysis')
    parser.add_argument(
            'files', type=str,
            help='path to the input file, support wild-card.'
            )
    parser.add_argument(
            '-o', type=str,
            default='ml_data.h5',
            dest='outpath',
            help='path to output data file (hdf5).'
            )
    parser.add_argument(
            '--batch-size', type=int,
            default=1000,
            help='batch size to process data.'
            )
    parser.add_argument(
            '-s', '--seed', type=int,
            default=-1,
            help='random seed.'
            )
    parser.add_argument(
            '--shape',
            default="112,112",
            dest='shape',
            help='2d data shape \"i,j\".'
            )
    parser.add_argument(
            '-b', '--img-branch', type=str,
            default='EcalBarrelImagingHitsReco',
            help='name of data branch (edm4eic::CalorimeterHitCollection).'
            )
    parser.add_argument(
            '-b2', '--truth-branch', type=str,
            default='MCParticles',
            help='name of truth mc branch.'
            )
    parser.add_argument(
            '--phi-size', type=float,
            default=0.002,
            help='bin size of phi (rad).'
            )
    parser.add_argument(
            '--eta-size', type=float,
            default=0.002,
            help='bin size of eta.'
            )
    parser.add_argument(
            '--vis', action='store_true',
            default=False,
            help='Visualizing a few events and save them in a pdf file.'
            )
    parser.add_argument(
            '--shuffle', action='store_true',
            default=False,
            help='Shuffle data at the end.'
            )
    parser.add_argument(
            '--shuffle-batch', type=int,
            default=32,
            help='Batch size for shuffling data.'
            )
    args = parser.parse_args()
    h5f = h5py.File(args.outpath, 'w')

    if args.seed <= 0:
        args.seed = int.from_bytes(os.urandom(4), byteorder='big', signed=False)
        print('Using a random seed {:d}.'.format(args.seed))
    np.random.seed(args.seed)

    # read data and MCParticles
    files = glob.glob(args.files)
    print('input data files:')
    print(files)
    rtree = ROOT.TChain('events')
    for f in files:
        rtree.Add(f)

    # image size
    shape = args.shape.split(',')
    neta, nphi = int(shape[0]), int(shape[1])
    seta = args.eta_size
    sphi = args.phi_size
    # print(neta, nphi, seta, sphi)
    # event range
    ntotal = rtree.GetEntries()
    evlist = np.arange(ntotal)
    if args.shuffle:
        print('reading data with fully randomized indices will be very slow. Using a batch size of {:d} to mitigate it'.format(args.shuffle_batch))
        print('generally this batch size is better to be much smaller than training batch size, otherwise it may cause convergence issue.')
        tmp_bins = np.split(evlist, np.cumsum(np.repeat(args.shuffle_batch, ntotal//args.shuffle_batch)))
        np.random.shuffle(tmp_bins)
        evlist = np.hstack(tmp_bins)
        # np.random.shuffle(evlist)
    ev_bins = np.split(evlist, np.cumsum(np.repeat(args.batch_size, ntotal//args.batch_size)))
    first_save = True
    for events in ev_bins:
        gc.collect()
        img_data = []
        truth_data = []
        ievs, mevs = [], []
        for i in events:
            rtree.GetEntry(i)

            # valid hits data
            hits = getattr(rtree, args.img_branch)
            if not len(hits):
                continue
            ievs.append(i)

            # truth data
            for truth in getattr(rtree, args.truth_branch):
                mevs.append(i)
                truth_data.append([truth.generatorStatus, truth.PDG,
                                   truth.momentum.x, truth.momentum.y, truth.momentum.z,
                                   truth.mass])
            # imaging data
            ml_data = hits2image(hits, neta, nphi, seta, sphi)
            img_data.append(ml_data)

            # event display
            if args.vis:
                fig, axes = plt.subplot_mosaic("AAABBB;AAABBB;AAABBB;CCDDEE;CCDDEE", dpi=160)
                channels = ['Edep', 'Nhits', 'Edep @ 1st layer', 'Edep @ 2nd layer', 'Edep @ 6th layer']
                for i, (_, ax) in enumerate(axes.items()):
                    ax.axis('off')
                    ax.imshow(ml_data[:, :, i])
                    ax.axis('off')
                    if i >= 2:
                        ax.set_title(channels[i], y=-0.20)
                    else:
                        ax.set_title(channels[i])
                fig.savefig('test.png')
                exit(0)

        # truth data process
        dfm = pd.DataFrame(data=truth_data, columns=[
                'generatorStatus',
                'PDG',
                'momentum.x', 'momentum.y', 'momentum.z',
                'mass'
                ])
        # select incident particles
        dfm = dfm[dfm['generatorStatus'].isin([0, 1])]
        dfm.loc[:, 'event'] = mevs
        # NOTE: assumed single particles
        dfm = dfm.groupby('event').first()
        # True momentum
        dfm.loc[:, 'P'] = np.sqrt(dfm['momentum.x']**2 + dfm['momentum.y']**2 + dfm['momentum.z']**2)
        # print(dfm)

        labels = dfm[['PDG', 'P', 'mass']].values
        img_data = np.array(img_data)
        # print(dfm.value_counts('PDG'))

        if not len(img_data):
            continue

        # create datasets
        if first_save:
            h5f.create_dataset(imcal_info.ml_data_key, data=img_data, compression="gzip",
                               chunks=True, maxshape=(None, *img_data.shape[1:]))
            h5f.create_dataset(imcal_info.truth_data_key, data=labels, compression="gzip",
                               chunks=True, maxshape=(None, *labels.shape[1:]))
            first_save = False
        # Append new data to it
        else:
            h5f[imcal_info.ml_data_key].resize((h5f[imcal_info.ml_data_key].shape[0] + img_data.shape[0]), axis=0)
            h5f[imcal_info.ml_data_key][-img_data.shape[0]:] = img_data

            h5f[imcal_info.truth_data_key].resize((h5f[imcal_info.truth_data_key].shape[0] + labels.shape[0]), axis=0)
            h5f[imcal_info.truth_data_key][-labels.shape[0]:] = labels
        print("saved data {} - {}".format(h5f[imcal_info.ml_data_key].shape, h5f[imcal_info.truth_data_key].shape))

    h5f.close()
