'''
    A simple analysis script to extract some basic info of Monte-Carlo particles and clusters
'''
import os
import ROOT
import pandas as pd
import numpy as np
import argparse
from matplotlib import pyplot as plt
import matplotlib.ticker as ticker


# load root macros, input is an argument string
def load_root_macros(arg_macros):
    for path in arg_macros.split(','):
        path = path.strip()
        if os.path.exists(path):
            gROOT.Macro(path)
            print('Loading root macro: \'{}\' loaded.'.format(path))
        else:
            print('Loading root macros: \'{}\' does not exist, skip loading it.'.format(path))


def thrown_particles_figure(df, save, mcbranch="mcparticles"):
    # define truth particle info
    df = df.Define('isThrown', '{}.genStatus == 1'.format(mcbranch))\
           .Define('thrownParticles', '{}[isThrown]'.format(mcbranch))\
           .Define('thrownP', 'fourvec(thrownParticles)')\
           .Define('thrownPID', 'pid(thrownParticles)')\
           .Define('thrownEta', 'eta(thrownParticles)')\
           .Define('thrownTheta', 'theta(thrownP)')\
           .Define('thrownMomentum', 'momentum(thrownP)')
    # figure
    fig, axs = plt.subplots(2, 2, figsize=(16, 12), dpi=120)

    # pid info need some special treatment
    pids = df.AsNumpy(['thrownPID'])['thrownPID']
    # unpack vectors
    pids = np.asarray([v for vec in pids for v in vec], dtype=int)
    # build a dictionary for particle id and particle name
    pdgbase = ROOT.TDatabasePDG()
    pdict = {pid: pdgbase.GetParticle(int(pid)).GetName() for pid in np.unique(pids)}
    pmap = {pid: i*2 for i, pid in enumerate(list(pdict))}
    # convert pid to index in dictionary
    pmaps = [pmap[i] for i in pids]
    ax = axs.flat[0]
    ax.hist(pmaps, bins=np.arange(-4, len(pmap)*2 + 4), align='left', ec='k')
    ax.set_ylabel('Particle Counts', fontsize=24)
    ax.tick_params(labelsize=22)
    ax.set_axisbelow(True)
    ax.grid(linestyle=':', which='both', axis='y')
    ax.xaxis.set_major_locator(ticker.FixedLocator(list(pmap.values())))
    ax.set_xticklabels(list(pdict.values()))

    # kinematics
    data = df.AsNumpy(['thrownMomentum', 'thrownTheta', 'thrownEta'])
    labels = {
        'thrownMomentum': (r'$p$ (GeV)', 'Counts'),
        'thrownTheta': (r'$\theta$ (degree)', 'Counts'),
        'thrownEta': (r'$\eta$', 'Counts'),
    }
    for ax, (name, vals) in zip(axs.flat[1:], data.items()):
        hvals = [v for vec in vals for v in vec]
        ax.hist(hvals, bins=50, ec='k')
        ax.tick_params(labelsize=22, direction='in', which='both')
        ax.grid(linestyle=':', which='both')
        label = labels[name]
        ax.set_axisbelow(True)
        ax.set_xlabel(label[0], fontsize=24)
        ax.set_ylabel(label[1], fontsize=24)

    fig.text(0.5, 0.95, 'Thrown Particles', ha='center', fontsize=24)
    fig.savefig(save)
    plt.close(fig)


def general_clusters_figure(df, collection, save, min_nhits=3):
    data = df.AsNumpy([
                '{}.nhits'.format(collection),
                '{}.energy'.format(collection),
                '{}.polar.theta'.format(collection),
                '{}.polar.phi'.format(collection),
             ])
    # build a dataframe
    evns = []
    for i, vec in enumerate(data['{}.nhits'.format(collection)]):
        evns += [i]*vec.size()
    for n, vals in data.items():
        data[n] = np.asarray([v for vec in vals for v in vec])
    dfp = pd.DataFrame(columns=['nhits', 'edep', 'theta', 'phi'],
            data=np.vstack(list(data.values())).T)
    dfp.loc[:, 'evn'] = evns
    # select the max. energy cluster for each event
    dfc = dfp.loc[dfp.groupby('evn')['edep'].idxmax()]
    dfc = dfc.loc[dfc['nhits'] >= min_nhits]
    # figure
    fig, axs = plt.subplots(2, 2, figsize=(16, 12), dpi=120)
    labels = [
        ('Number of Hits', 'Counts'),
        (r'$E$ (MeV)', 'Counts'),
        (r'$\theta$ (rad)', 'Counts'),
        (r'$\phi$ (rad)', 'Counts'),
    ]
    for ax, label, vals in zip(axs.flat, labels, dfc[['nhits', 'edep', 'theta', 'phi']].values.T):
        ax.hist(vals, bins=50, ec='k')
        ax.tick_params(labelsize=22, direction='in', which='both')
        ax.grid(linestyle=':', which='both')
        ax.set_axisbelow(True)
        ax.set_xlabel(label[0], fontsize=24)
        ax.set_ylabel(label[1], fontsize=24)

    fig.text(0.5, 0.95, collection, ha='center', fontsize=24)
    fig.savefig(save)
    plt.close(fig)
    return dfp


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('sim_file', help='Path to simulation output file.')
    parser.add_argument('rec_file', help='Path to reconstruction output file.')
    parser.add_argument('-o', dest='outdir', default='.', help='Output directory.')
    parser.add_argument('-m', '--macros', dest='macros', default='rootlogon.C',
            help='Macro files to be loaded by root, separated by \",\".')
    parser.add_argument('--mc-branch', dest='mc', default='mcparticles',
            help='Branch name of MC particles truth info.')
    args = parser.parse_args()

    # multi-threading for RDataFrame
    nthreads = os.cpu_count()//2
    ROOT.ROOT.EnableImplicitMT(nthreads)
    print('CPU available {}, using {}'.format(os.cpu_count(), nthreads))

    # declare some functions from c++ script, needed for data frame processing
    script_dir = os.path.dirname(os.path.realpath(__file__))
    fcode = open(os.path.join(script_dir, 'barrel_clusters.cxx')).read()
    ROOT.gInterpreter.Declare(fcode)

    os.makedirs(args.outdir, exist_ok=True)
    # load macros (add libraries/headers root cannot automatically found here)
    load_root_macros(args.macros)

    rdf_sim = ROOT.RDataFrame('events', args.sim_file)
    rdf_rec = ROOT.RDataFrame('events', args.rec_file)

    thrown_particles_figure(rdf_sim, save=os.path.join(args.outdir, 'thrown_particles.png'), mcbranch=args.mc)

    general_clusters_figure(rdf_rec, collection='EcalEndcapNClusters', min_nhits=10,
            save=os.path.join(args.outdir, 'ecal_electron_endcap_clusters.png'))
    general_clusters_figure(rdf_rec, collection='EcalEndcapPClusters', min_nhits=5,
            save=os.path.join(args.outdir, 'ecal_hadron_endcap_clusters.png'))
    general_clusters_figure(rdf_rec, collection='EcalBarrelClusters',
            save=os.path.join(args.outdir, 'ecal_barrel_clusters.png'))

    general_clusters_figure(rdf_rec, collection='HcalElectronEndcapClusters', min_nhits=5,
            save=os.path.join(args.outdir, 'hcal_electron_endcap_clusters.png'))
    general_clusters_figure(rdf_rec, collection='HcalHadronEndcapClusters', min_nhits=10,
            save=os.path.join(args.outdir, 'hcal_hadron_endcap_clusters.png'))
    general_clusters_figure(rdf_rec, collection='HcalBarrelClusters',
            save=os.path.join(args.outdir, 'hcal_barrel_clusters.png'))

