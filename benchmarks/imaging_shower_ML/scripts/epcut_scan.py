'''
    A script to scan the optimized cut on layer and E/p.
    It scan all the possible ScFi layers (20 in the EPIC brycecanyon configuration)
    The results give the best cut (highest pion rejection) on [layer, E/p] with a targeted electron efficiency

    Chao Peng (ANL)
    2022/11/13
'''
import os
import gc
import sys
import json
import ROOT
import argparse
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
import matplotlib.backends.backend_pdf as mpdf
from matplotlib.ticker import MultipleLocator
from collections import OrderedDict
from utils import flatten_collection, imcal_info


# default color cycle of matplotlib
prop_cycle = plt.rcParams['axes.prop_cycle']
colors = prop_cycle.by_key()['color']


if __name__ == '__main__':
    parser = argparse.ArgumentParser()

    parser.add_argument(
            'file', type=str,
            help='path to root file.'
            )
    parser.add_argument(
            '-o', type=str,
            default='epcuts',
            dest='outdir',
            help='output directory.'
            )
    parser.add_argument(
            '--batch-size', type=int,
            default=100000,
            help='batch size to process data.'
            )
    parser.add_argument(
            '--name-tag', type=str,
            default='imcal',
            dest='ntag',
            help='nametag for output file.'
            )
    # parser.add_argument('--compact', type=str, default='', dest='compact', help='compact file')
    parser.add_argument(
            '-b', '--branch', type=str,
            default='EcalBarrelScFiGridReco',
            help='name of data branch (edm4eic::CalorimeterHitCollection).'
            )
    parser.add_argument(
            '-b2', '--truth-branch', type=str,
            default='MCParticles',
            help='name of truth mc branch.'
            )
    parser.add_argument(
            '-s', '--seed', type=int,
            default=-1,
            help='random seed.'
            )
    # flat resolution now, may need add P dependent terms?
    parser.add_argument(
            '-r', '--tracking-resolution', type=float,
            dest='res',
            default=5e-3,
            help='relative resolution of tracking (used to smear truth momentum).'
            )
    parser.add_argument(
            '-e', '--efficiency', type=float,
            dest='eff',
            default=0.97,
            help='targeted efficiency from the cuts.'
            )
    parser.add_argument(
            '--sampling-fractions', type=str,
            default='0,0.11,2200',
            help='sampling fractions range (min,max,nbins).'
            )
    args = parser.parse_args()

    os.makedirs(args.outdir, exist_ok=True)

    if args.seed > 0:
        np.random.seed(args.seed)

    # read data and MCParticles
    rdf = ROOT.RDataFrame('events', args.file)
    # event range
    ntotal = rdf.Count().GetValue()
    ev_bins = np.append(np.arange(0, ntotal, args.batch_size), [ntotal])

    # data container
    nlayers = int(imcal_info.nlayers_scfi)
    samps = args.sampling_fractions.split(',')
    samp_range = (float(samps[0]), float(samps[1]))
    samp_nbins = int(samps[2])
    # print(nlayers)
    ep_bins = np.linspace(*samp_range, samp_nbins + 1)
    ep_centers = (ep_bins[:-1] + ep_bins[1:])/2.
    el_hist = np.zeros(shape=(nlayers, samp_nbins))
    pi_hist = np.zeros(shape=(nlayers, samp_nbins))

    # process events
    # avoid insane amount of memory use with a large dataset
    for ev_begin, ev_end in zip(ev_bins[:-1], ev_bins[1:]):
        gc.collect()
        print('E/p cut: processing events {:d} - {:d}'.format(ev_begin, ev_end))

        dfm = flatten_collection(rdf, args.truth_branch, (int(ev_begin), int(ev_end)), cols=[
                'generatorStatus',
                'PDG',
                'momentum.x', 'momentum.y', 'momentum.z',
                'mass'
                ])

        # select incident particles
        dfm = dfm[dfm['generatorStatus'].isin([0, 1])]
        # NOTE: assumed single particles
        dfm = dfm.groupby('event').first().reset_index()
        # True momentum
        dfm.loc[:, 'P'] = np.sqrt(dfm['momentum.x']**2 + dfm['momentum.y']**2 + dfm['momentum.z']**2)
        # Smear with tracking resolution (0.5%)
        dfm.loc[:, 'Ptrack'] = dfm['P']*np.random.normal(1.0, args.res, len(dfm))
        # print(dfm[['PDG', 'P', 'Ptrack']])
        # print(dfm['PDG'].value_counts())

        # reconstructed simulation hits
        df = flatten_collection(rdf, args.branch, (int(ev_begin), int(ev_end)), cols=[
                'layer',
                'energy',
                ])
        # cumulative energy sum for layer
        dfe = df.groupby(['event', 'layer'])['energy'].sum().groupby(level=0).cumsum()
        # fill missing layer (no hits in that layer) edep values with the previous value
        dfe = dfe.reset_index(level='event').groupby('event', as_index=False)\
                 .apply(lambda grp: grp.reindex(np.arange(nlayers) + 1, method='ffill'))\
                 .reset_index().drop('level_0', axis=1)
        # print(dfe)
        dfe = dfe.reset_index().merge(dfm[['event', 'Ptrack', 'PDG']], on='event')
        dfe.loc[:, 'eoverp'] = dfe['energy']/dfe['Ptrack']

        # NOTE: assumed only e- and pi-
        el_mask = dfe['PDG'] == 11
        dfel = dfe[el_mask]
        dfpi = dfe[~el_mask]

        # fill data layer by layer
        for hist, dftmp in zip([el_hist, pi_hist], [dfel, dfpi]):
            for i in np.arange(nlayers):
                vals = dftmp[dftmp['layer'] == i + 1]['eoverp'].values
                hvals, _ = np.histogram(vals, bins=ep_bins)
                hist[i] += hvals

    # save binned data
    for hist, label in zip([el_hist, pi_hist], ['el', 'pi']):
        dfr = pd.DataFrame(
                columns=['bin_left', 'bin_right'] + ['layer_{:d}'.format(i+1) for i in np.arange(nlayers)],
                data=np.vstack([ep_bins[:-1], ep_bins[1:], hist]).T
                )
        dfr.to_csv(os.path.join(args.outdir, '{}_eop_{}.csv'.format(args.ntag, label)), index=False)
        # print(label, np.sum(hist, axis=1))
        # print(dfr)


    # NOTE assumed e-pi only
    nel = np.sum(el_hist, axis=1)[0]
    npi = ntotal - nel

    # prepare output container
    best = OrderedDict(
        layer=int(nlayers + 1),
        ep_cut=0.,
        el_eff=0.,
        pi_rej=0.,
        )
    ep_dict = OrderedDict(
        info= OrderedDict(
            nsamples=OrderedDict(
                total=int(ntotal),
                electron=nel,
                pion=npi,
                ),
            targeted_efficiency=args.eff,
            tracking_resolution=args.res,
            ),
        best=best,
        )

    # scan layers
    pdf = mpdf.PdfPages(os.path.join(args.outdir, '{}_layers.pdf'.format(args.ntag)))
    box_props = dict(boxstyle='round', facecolor='white', alpha=0.5)
    for i in np.arange(nlayers):
        elvals, pivals = el_hist[i], pi_hist[i]
        # cut position
        # NOTE: larger error with wider bins
        perc = np.cumsum(elvals)/np.sum(elvals)
        idx = len(perc[perc < 1. - args.eff])
        ep_cut = ep_centers[idx]
        # efficiency
        eff = np.sum(elvals[idx:])/np.sum(elvals)
        # rejection power
        rej = np.sum(pivals[:idx])/np.sum(pivals)
        ep_dict['layer_{:d}'.format(i + 1)] = OrderedDict(
                ep_cut=ep_cut,
                el_eff=eff,
                pi_rej=rej,
                nsamples_after_cut=OrderedDict(
                    total=np.sum(elvals[idx:] + pivals[idx:]) ,
                    electron=np.sum(elvals[idx:]),
                    pion=np.sum(pivals[idx:]),
                    )
                )
        # greater or [equal] here because always favor the cut on more layers
        if rej >= best['pi_rej']:
            best.update({
                'layer': int(i + 1),
                'ep_cut': ep_cut,
                'el_eff': eff,
                'pi_rej': rej,
                })
        # plot showing the results
        fig, ax = plt.subplots(figsize=(8, 8))
        ax.hist(ep_centers, weights=pivals, bins=50, label='$\pi^-$', color=colors[0], ec=colors[0], alpha=0.5)
        ax.hist(ep_centers, weights=elvals, bins=50, label='$e^-$', color=colors[1], ec=colors[1], alpha=0.5)
        ax.legend(fontsize=20, ncol=2, loc='upper center', bbox_to_anchor=(0.5, 1.12),)
        ax.tick_params(labelsize=20)
        ax.set_xlabel('$E/p$', fontsize=20)
        ax.set_ylabel('Counts', fontsize=20)
        ax.axvline(x=ep_cut, color='k', ls='--', lw=2)
        ax.text(0.5, 0.97,
                'Layer $\leq${:d}\n$\epsilon_e={:.2f}$%\n$R_{{\pi}}={:.2f}$%'.format(i + 1, eff*100., rej*100.),
                transform=ax.transAxes, fontsize=20, va='top', ha='center', bbox=box_props)
        pdf.savefig(fig)
        plt.close(fig)

    # a plot for the cut scan
    cuts = [ep_dict.get('layer_{:d}'.format(i + 1)) for i in np.arange(nlayers)]
    cuts_pos = np.array([c.get('ep_cut') for c in cuts])
    cuts_rej = np.array([c.get('pi_rej') for c in cuts])

    # estimated uncertainty (binomial)
    nerr = np.sqrt(cuts_rej*(1. - cuts_rej)*npi) # npq
    # leftover pions
    nres = npi * (1. - cuts_rej)
    nres_lo = np.clip(nres - nerr, 1, npi)
    nres_hi = np.clip(nres + nerr, 1, npi)

    # rejection power
    rej_pow = npi/nres
    # NOTE: assumed half of them are pions, so need a factor of sqrt(2)
    rej_err = ((rej_pow - npi/nres_hi)*np.sqrt(2), (npi/nres_lo - rej_pow)*np.sqrt(2))

    fig, ax1 = plt.subplots(figsize=(8, 8))
    ax2 = ax1.twinx()
    ax2.set_yscale('log')

    ax1.plot(np.arange(nlayers) + 1, cuts_pos, ls='-', color=colors[0])
    ax2.errorbar(np.arange(nlayers) + 1, rej_pow, yerr=rej_err,
                 fmt='o', capsize=3, color=colors[1])

    ax1.set_xlabel('Layer Number', fontsize=20)
    ax1.set_ylabel('Cut Position (E/p)', color=colors[0], fontsize=20)

    ax2.grid(axis='both', which='both', ls=':')
    ax2.xaxis.set_major_locator(MultipleLocator(5))
    ax2.xaxis.set_minor_locator(MultipleLocator(1))
    ax2.set_ylabel('$\pi^-$ Rejection Power', color=colors[1], fontsize=20)
    ax1.tick_params(labelsize=20)
    ax2.tick_params(labelsize=20)
    ax1.set_title('2D Scan of E/p Cut', fontsize=22)
    ax1.text(0.5, 0.03, '$\epsilon_e \geq$ {:.2f}%'.format(args.eff*100.),
             transform=ax1.transAxes, fontsize=20, va='bottom', ha='center', bbox=box_props)
    fig.subplots_adjust(left=0.15, right=0.85)

    pdf.savefig(fig)
    plt.close(fig)
    pdf.close()

    # save cut position and performance
    ep_dict.update({'best': best})
    ep_json = json.dumps(ep_dict, indent=4)
    with open(os.path.join(args.outdir, '{}_result.json'.format(args.ntag)), 'w') as outfile:
        outfile.write(ep_json)

