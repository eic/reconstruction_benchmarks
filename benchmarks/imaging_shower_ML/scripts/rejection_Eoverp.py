import ROOT
import os
import gc
import numpy as np
import pandas as pd
import argparse
import sys
import matplotlib.pyplot as plt


# read from RDataFrame and flatten a given collection, return pandas dataframe
def flatten_collection(rdf, collection, cols=None, event_colname='event'):
    if not cols:
        cols = [str(c) for c in rdf.GetColumnNames() if str(c).startswith('{}.'.format(collection))]
    else:
        cols = ['{}.{}'.format(collection, c) for c in cols]
    if not cols:
        print('cannot find any branch under collection {}'.format(collection))
        return pd.DataFrame()

    data = rdf.AsNumpy(cols)
    # flatten the data, add an event id to identify clusters from different events
    evns = []
    for i, vec in enumerate(data[cols[0]]):
        evns += [i]*vec.size()
    for n, vals in data.items():
        # make sure ints are not converted to floats
        typename = vals[0].__class__.__name__.lower()
        dtype = np.int64 if 'int' in typename or 'long' in typename else np.float32
        # type safe creation
        data[n] = np.asarray([v for vec in vals for v in vec], dtype=dtype)
    # build data frame
    dfp = pd.DataFrame({c: pd.Series(v) for c, v in data.items()})
    dfp.loc[:, event_colname] = evns
    return dfp


# load root macros, input is an argument string
def load_root_macros(arg_macros):
    for path in arg_macros.split(','):
        path = path.strip()
        if os.path.exists(path):
            ROOT.gROOT.Macro(path)
        else:
            print('\"{}\" does not exist, skip loading it.'.format(path))


def cartesian_to_polar(x, y, z):
    r = np.sqrt(x**2 + y**2 + z**2)
    rc = np.sqrt(x**2 + y**2)
    theta = np.arccos(z / r)
    phi = np.arctan2(y, x)
    eta = -np.log(np.tan(theta / 2.))
    return r, theta, phi, rc, eta


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Visualize the cluster (layer-wise) from analysis')
    parser.add_argument('file', type=str, help='path to root file')
    parser.add_argument('--sim', action='store_true', help='flag switch between sim and rec data (default rec)')
    parser.add_argument('-o', type=str, default='.', dest='outdir', help='output directory')
    # parser.add_argument('--compact', type=str, default='', dest='compact', help='compact file')
    parser.add_argument('-m', '--macros', type=str, default='rootlogon.C', dest='macros',
                         help='root macros to load (accept multiple paths separated by \",\")')
    parser.add_argument('--topo-range', type=float, default=1000.0, dest='topo_range',
                        help='half range for projection plot (mrad)')
    parser.add_argument('--shape', type=str, default='20, 20', dest='shape',
                        help='shape of data (Nlayer, Nhits), default (20, 20)')
    parser.add_argument('--features', type=str, default='energy, eta, phi',
                        help='features of hit data, default (eta, phi, energy)')
    parser.add_argument('--branch', type=str, default='EcalBarrelImagingHitsML', help='name of data branch')
    parser.add_argument('--edep-max', type=float, default=0., help='maximum edep (GeV) to plot')
    parser.add_argument('--edep-nbins', type=int, default=200, help='number of bins')
    parser.add_argument('--null-columns', type=str, default='', help='make the columns zeros')
    parser.add_argument('--name-tag', type=str, default='test', help='name tag to save the file')
    parser.add_argument('--samp', type=float, default=0.103, help='sampling fraction')
    args = parser.parse_args()

    os.makedirs(args.outdir, exist_ok=True)
    load_root_macros(args.macros)

    # read data and mcparticles
    rdf = ROOT.RDataFrame("events", args.file)

    mc_branch = 'mcparticles2' if args.sim else 'mcparticles2'
    dfm = flatten_collection(rdf, mc_branch, ['genStatus', 'pdgID', 'ps.x', 'ps.y', 'ps.z', 'mass'])
    dfm.rename(columns={c: c.replace(mc_branch + '.', '') for c in dfm.columns}, inplace=True)
    # selete incident particles
    dfm = dfm[dfm['genStatus'].isin([0, 1])]
    # NOTE: assumed single particles
    dfm = dfm.groupby('event').first()
    # p, theta, phi, pT, eta = cartesian_to_polar(*dfm[['ps.x', 'ps.y', 'ps.z']].values.T)

    pions_events = dfm[dfm.loc[:, 'pdgID'] == -211].index.unique()
    els_events = dfm[dfm.loc[:, 'pdgID'] == 11].index.unique()

    print(len(pions_events), len(els_events))

    if args.sim:
        df = flatten_collection(rdf, args.branch, ['energyDeposit'])
        df.rename(columns={c: c.replace(args.branch + '.', '') for c in df.columns}, inplace=True)
        df.rename(columns={'energyDeposit': 'energy'}, inplace=True)
    else:
        df = flatten_collection(rdf, args.branch, ['layer', 'energy', 'position.x', 'position.y', 'position.z'])
        df.rename(columns={c: c.replace(args.branch + '.', '') for c in df.columns}, inplace=True)

    dfe = df.groupby('event')['energy'].sum().reset_index()
    dfe_pions = dfe.loc[dfe['event'].isin(pions_events)]
    dfe_els = dfe.loc[dfe['event'].isin(els_events)]

    fig, ax = plt.subplots(figsize=(16, 9), dpi=120)
    if args.edep_max <= 0.:
        args.edep_max = dfe['energy'].quantile(0.99)*1.2
    bins = np.linspace(0., args.edep_max, args.edep_nbins + 1)
    scale = 1. / args.samp
    pion_vals, _, _ = ax.hist(dfe_pions['energy']*scale,
            weights=[1./dfe_pions.shape[0]]*dfe_pions.shape[0],
            # density=True,
            histtype='step', bins=bins, label='pions')
    el_vals, _, _ = ax.hist(dfe_els['energy']*scale,
            weights=[1./dfe_els.shape[0]]*dfe_els.shape[0],
            # density=True,
            histtype='step', bins=bins, label='electrons')
    bincenters = (bins[1:] + bins[:-1])/2.
    pd.DataFrame(index=bincenters, data=np.vstack([pion_vals, el_vals]).T, columns=['pions', 'electrons'])\
       .to_csv('{}.csv'.format(args.name_tag))
    ax.set_xlabel('Energy Deposit (GeV)', fontsize=24)
    ax.set_ylabel('Normalized Counts', fontsize=24)
    ax.set_yscale('log')
    ax.grid(linestyle=':')
    ax.legend(fontsize=24)
    ax.tick_params(labelsize=24)
    fig.savefig('{}.png'.format(args.name_tag))


