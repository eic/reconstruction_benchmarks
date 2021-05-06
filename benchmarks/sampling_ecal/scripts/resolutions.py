'''
    Extract energy and position resolutions
    It reads the output from the Juggler component ImagingClusterReco, which is supposed to be clusters of hits after
    digitization, reconstruction, and clustering

    Author: Chao Peng (ANL)
    Date: 04/30/2021
'''

import os
import numpy as np
import pandas as pd
import ROOT
from ROOT import gROOT, gInterpreter
import argparse
import matplotlib
from matplotlib import pyplot as plt
from matplotlib.ticker import MultipleLocator, MaxNLocator
from scipy.optimize import curve_fit
import sys
from utils import *


def gaus(x,a,x0,sigma):
    return a*np.exp(-(x-x0)**2/(2*sigma**2))


# execute this script
if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='epi_separation')
    parser.add_argument('file', type=str, help='path to root file (electrons)')
    parser.add_argument('--fmin', default=0., type=float, help='lower limit of fraction')
    parser.add_argument('--fmax', default=5., type=float, help='upper limit of fraction')
    parser.add_argument('--nbins', default=100, type=int, help='number of bins')
    parser.add_argument('--save', type=str, default='eres_fit_{energy:d}.csv', help='path to save resolution fit')
    parser.add_argument('--plot-dir', type=str, default='./plots', dest='outdir', help='output directory')
    parser.add_argument('-b', '--branch-name', type=str, default='EcalBarrelClustersReco', dest='branch',
                        help='branch name in the root file (outputLayerCollection from ImagingClusterReco)')
    parser.add_argument('-m', '--macros', type=str, default='rootlogon.C', dest='macros',
                        help='root macros to load (accept multiple paths separated by \",\")')
    args = parser.parse_args()

    os.makedirs(args.outdir, exist_ok=True)


    load_root_macros(args.macros)
    # prepare data
    df = get_clusters_data(args.file, branch=args.branch)
    dfmcp = get_mcp_data(args.file, branch='mcparticles2')
    dfmcp = dfmcp.loc[dfmcp['status'] == 24578].groupby('event').first()
    dfmcp.loc[:, 'p'] = np.linalg.norm(dfmcp[['px', 'py', 'pz']].values, axis=1)*1000.

    # take the maximum energy cluster
    df = df.groupby('event')['edep'].max().to_frame()
    # df = df.groupby('event')['edep'].sum().to_frame()
    df = df.merge(dfmcp['p'], on='event')
    df.loc[:, 'frac'] = df['edep']/df['p']*100.

    fig, ax = plt.subplots(figsize=(12, 8), dpi=160)
    bins = np.linspace(args.fmin, args.fmax, args.nbins)
    vals, bins, _ = ax.hist(df['frac'].values, weights=[1./float(len(df))]*len(df), bins=bins, edgecolor='k')
    idx = (bins[:-1] + bins[1:])/2.
    ax.tick_params(labelsize=26)
    ax.set_ylabel('Normalized Counts', fontsize=26)
    ax.set_xlabel('Energy Fraction (%)', fontsize=26)
    ax.grid(linestyle=':')
    ax.set_axisbelow(True)

    bpos, bprops = (0.65, 0.95), dict(boxstyle='round', facecolor='wheat', alpha=0.2)

    fmean, fstd = df['frac'].mean(), df['frac'].std()
    popt, pcov = curve_fit(gaus, idx, vals, p0=[1, fmean, fstd])
    ax.text(*bpos, 'E = {:.1f} GeV\n$\sigma$ = {:.3f}%'.format(df['p'].mean()/1000., popt[2]/popt[1]*100.),
            transform=ax.transAxes, fontsize=26, va='top', ha='center', bbox=bprops)
    ax.plot(bins, gaus(bins, *popt), 'r--')
    fig.savefig(os.path.join(args.outdir, 'eres_fit_{energy:d}.png'.format(energy=int(df['p'].mean()))))

    tmp = pd.Series(index=['energy', 'mean', 'sigma'], data=[df['p'].mean()/1000., popt[1], popt[2]])
    tmp.to_csv(args.save.format(energy=int(df['p'].mean())))

