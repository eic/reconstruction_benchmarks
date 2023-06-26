#! /usr/local/bin/python3
'''
    A python script to help run emcal benchmarks
    simulation -> reconstruction -> analysis
    Author: Chao Peng, Jihee Kim (ANL)
    Date: 07/04/2021
'''
import os
import sys
import subprocess
import argparse


# type: option files, analysis files, cluster collections
default_type = {
    'endcap_e': [
        ['endcap_e.py'],
        ['draw_clusters.py'],
        ['EcalEndcapNClusters']],
    'endcap_i': [
        ['endcap_i.py'],
        ['draw_clusters.py'],
        ['EcalEndcapPClusters']],
    'barrel': [
        ['barrel.py'],
        ['draw_clusters.py'],
        ['EcalBarrelImagingClusters']],
    'barrel_sciglass': [
        ['barrel.py'],
        ['draw_clusters.py'],
        ['EcalBarrelClusters']],
    
#     'all': [
#         ['all_ecal.py'],
#         ['draw_clusters.py'],
#         ['EcalEndcapNClusters', 'EcalEndcapPClusters', 'EcalBarrelImagingClusters']],
}

default_compact = os.path.join(os.environ.get('DETECTOR_PATH',  os.environ.get('DETECTOR_PATH', '')),
        '{}.xml'.format(os.environ.get('DETECTOR_CONFIG', '')))
parser = argparse.ArgumentParser()
parser.add_argument('run_type', help='Run type, support {}'.format(list(default_type.keys())))
parser.add_argument('-n', '--numberOfEvents', dest='nev', type=int, default=100, help='Number of events to process.')
parser.add_argument('-t', '--nametag', type=str, default='IMCAL_ML', help='Name tag for output files.')
parser.add_argument('--seed', type=int, default=-1, help='Random seed to scripts.')
parser.add_argument('--process', type=str, default='sim, rec, ana', help='Processes to be executed (sim, rec, ana).')
parser.add_argument('--numberOfLayers', dest='nlayer', type=int, default=20, help='number of layers in ML data.')
parser.add_argument('--numberOfHits', dest='nhit', type=int, default=20, help='number of hits in ML data.')
parser.add_argument('--particles', type=str, default='electron', help='Partcile names, separated by \",\".')
parser.add_argument('--amin', type=float, default=5, help='Minimum polar angle of particles (degree).')
parser.add_argument('--amax', type=float, default=175, help='Maximum polar angle of particles (degree).')
parser.add_argument('--pmin', type=float, default=0.5, help='Minimum momentum of particles (GeV).')
parser.add_argument('--pmax', type=float, default=10, help='Maximum momentum of particles (GeV).')
parser.add_argument('--compact', type=str, default=default_compact, help='Path to detector compact file.')
parser.add_argument('--uploadSizeLimit', type=float, default=10, help='Upper limit of file size (Mb) to be uploaded.')

args = parser.parse_args()
kwargs = vars(args)

if args.run_type not in default_type:
    print('ERROR unsupported run type {}, must in {}'.format(args.run_type, list(default_type.keys())))
    exit(1)
opt_scripts, ana_scripts, collections = default_type[args.run_type]

gen_file = 'gen_{nametag}_{pmin}_{pmax}.hepmc'.format(**kwargs)
sim_file = 'sim_{nametag}_{pmin}_{pmax}.edm4hep.root'.format(**kwargs)
rec_file = 'rec_{nametag}_{pmin}_{pmax}.root'.format(**kwargs)

procs = [p.strip() for p in args.process.split(',')]
sdir = os.path.dirname(os.path.realpath(__file__))

if 'sim' in procs:
    # generate particles
    gen_cmd = ['python', os.path.join(sdir, 'scripts', 'gen_particles.py'), gen_file,
            '-n', '{}'.format(args.nev),
            '-s', '{}'.format(args.seed),
            '--angmin', '{}'.format(args.amin), '--angmax', '{}'.format(args.amax),
            '--pmin', '{}'.format(args.pmin), '--pmax', '{}'.format(args.pmax),
            '--particles', args.particles]
    subprocess.run(gen_cmd, check=True)
    # simulation
    sim_cmd = ['ddsim',
            '--part.minimalKineticEnergy', '1*TeV',
            '--numberOfEvents', '{}'.format(args.nev),
            '--filter.tracker', 'edep0',
            '--runType', 'batch',
            '--inputFiles', gen_file,
            '--outputFile', sim_file,
            '--compact', args.compact,
            '-v', 'WARNING']
    if args.seed > 0:
        sim_cmd += ['--random.seed', args.seed]
    return_code = subprocess.run(sim_cmd).returncode
    if return_code is not None and return_code < 0:
        print("ERROR running simulation!")
        exit(1)
    subprocess.run(['rootls', '-t', sim_file], check=True)


if 'rec' in procs:
    # export to environment variables (used to pass arguments to the option file)
    os.environ['JUGGLER_SIM_FILE'] = sim_file
    os.environ['JUGGLER_REC_FILE'] = rec_file
    os.environ['JUGGLER_COMPACT_PATH'] = args.compact
    os.environ['JUGGLER_N_EVENTS'] = '{}'.format(args.nev)

    for opt in opt_scripts:
        rec_cmd = ['gaudirun.py', os.path.join(sdir, 'options', opt)]
        return_code = subprocess.run(rec_cmd).returncode
        if return_code is not None and return_code < 0:
            print('ERROR running juggler ({})!'.format(opt))
            exit(1)
    process = subprocess.run(['rootls', '-t', rec_file], check=True)


if 'ana' in procs:
    os.makedirs('results', exist_ok=True)
    for ana in ana_scripts:
        ana_cmd = ['python', os.path.join(sdir, 'scripts', ana), rec_file,
                '--collections', ','.join(collections),
                '-o', 'results']
        return_code = subprocess.run(ana_cmd).returncode
        if return_code is not None and return_code < 0:
            print('ERROR running analysis ({})!'.format(ana))
            exit(1)


# upload generated data files if it was small enough (< 10 Mb)
for upload in [rec_file]:
    process = subprocess.run(['stat', '--format=%s', upload], check=True, stdout=subprocess.PIPE)
    size = int(process.stdout)/1024./1024.
    if size > args.uploadSizeLimit:
        print('Skip uploading file \"{}\" because its size ({:.2f} Mb) > {:.2f} Mb'\
              .format(upload, size, args.uploadSizeLimit))
    else:
        os.system('cp {} results/.'.format(upload))
        print('Upload file \"{}\", size = {:.2f} Mb'.format(upload, size))

