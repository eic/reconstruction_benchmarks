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


def hits2image(rhits, neta=224, nphi=224, seta=0.001, sphi=0.001):
    hits_data = np.array([(h.position.x, h.position.y, h.position.z, h.energy, h.layer) for h in rhits])
    r, theta, phi, rxy, eta = cartesian_to_polar(*hits_data.T[:3])

    # cluster center
    etot = np.sum(hits_data.T[4])
    eratio = hits_data.T[4]/etot
    logw = log_weights(eratio, 6.92)
    wtot = np.sum(logw)
    xc, yc, zc = np.sum(logw/wtot*hits_data.T[:3], axis=1)
    rc, thetac, phic, r0c, etac = cartesian_to_polar(xc, yc, zc)
    # print(xc, yc, zc, etac, phic)

    # data
    ml_data = np.zeros(shape=(neta, nphi, 2), dtype=float)
    jvec, kvec = np.floor((eta - etac)/seta + neta/2.).astype(int), np.floor((phi - phic)/sphi + nphi/2.).astype(int)
    for j, k, er in zip(jvec, kvec, eratio):
        if j < neta and j >= 0 and k < nphi and k >=0:
            ml_data[j, k, 0] += er
            ml_data[j, k, 1] += 1.0
    ml_data[:, :, 1] /= len(hits_data)
    return ml_data


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Visualize the cluster (layer-wise) from analysis')
    parser.add_argument(
            'files', type=str,
            help='path to the input files, separated by \",\".'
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
            default="224,224",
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
            default=0.001,
            help='bin size of phi (rad).'
            )
    parser.add_argument(
            '--eta-size', type=float,
            default=0.001,
            help='bin size of eta.'
            )
    parser.add_argument(
            '--vis', action='store_true',
            default=False,
            help='Visualizing a few events and save them in a pdf file.'
            )
    parser.add_argument(
            '--append-data', action='store_true',
            default=False,
            help='Append data to pre-existing data file.'
            )
    args = parser.parse_args()

    data_store = pd.HDFStore(args.outpath)
    # print(data_store.keys())
    # clear data store
    if not args.append_data:
        for dkey in [imcal_info.ml_data_key, imcal_info.truth_data_key]:
            if dkey in data_store.keys():
                data_store.remove(dkey)
                print('Prepare ML data: remove pre-existed dataset {}'.format(dkey))

    if args.seed > 0:
        np.random.seed(args.seed)

    # read data and MCParticles
    files = [f.strip() for f in args.files.split(',')]
    rtree = ROOT.TChain('events')
    for f in files:
        rtree.Add(f)
    rdf = ROOT.RDataFrame('events', files)

    # image size
    shape = args.shape.split(',')
    neta, nphi = int(shape[0]), int(shape[1])
    seta = args.eta_size
    sphi = args.phi_size

    # event range
    ntotal = rtree.GetEntries()
    ev_bins = np.append(np.arange(0, ntotal, args.batch_size), [ntotal])

    for ev_begin, ev_end in zip(ev_bins[:-1], ev_bins[1:]):
        gc.collect()
        print('Prepare ML data: processing events {:d} - {:d}'.format(ev_begin, ev_end))

        dfm = flatten_collection(rdf, args.truth_branch, (int(ev_begin), int(ev_end)), cols=[
                'generatorStatus',
                'PDG',
                'momentum.x', 'momentum.y', 'momentum.z',
                'mass'
                ])

        # select incident particles
        dfm = dfm[dfm['generatorStatus'].isin([0, 1])]
        # NOTE: assumed single particles
        dfm = dfm.groupby('event').first()
        # True momentum
        dfm.loc[:, 'P'] = np.sqrt(dfm['momentum.x']**2 + dfm['momentum.y']**2 + dfm['momentum.z']**2)
        # print(dfm)

        img_data = []
        ievs = []
        for i in np.arange(ev_begin, ev_end):
            # if i % 100 == 0:
            #     print('processed {:d}/{:d} events'.format(i, rtree.GetEntries()))
            rtree.GetEntry(i)
            hits = getattr(rtree, args.img_branch)
            if not len(hits):
                continue
            hits2image(hits, neta, nphi, seta, sphi)
            ievs.append(i)
            img_data.append(hits2image(hits).reshape(neta*nphi*2))
        dfi = pd.DataFrame(data=img_data, index=ievs)
        dfm = dfm[dfm.index.isin(ievs)].sort_index()
        data_store.append(imcal_info.ml_data_key, dfm, format='t',  data_columns=True)
        data_store.append(imcal_info.truth_data_key, dfm[['PDG', 'P', 'mass']], format='t', data_columns=True)

    print('processed {:d}/{:d} events'.format(rtree.GetEntries(), rtree.GetEntries()))
    data_store.close()
