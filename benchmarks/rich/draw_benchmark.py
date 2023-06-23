#!/usr/bin/env python
# Copyright 2023, Christopher Dilks
# Subject to the terms in the LICENSE file found in the top-level directory.

import ROOT as r
import sys, getopt, pathlib

# suppress graphics
r.gROOT.SetBatch(True)

# ARGUMENTS
################################################################

ana_file_name = 'out/ana.edm4hep.root'
output_dir    = 'out/ana.plots'

helpStr = f'''
{sys.argv[0]} [OPTIONS]

    -i <input file>: specify an input file, e.g., hepmc
       default: {ana_file_name}

    -o <output dir>: specify an output directory
       default: {output_dir}
    
    -h: show this usage guide

    '''

try:
    opts, args = getopt.getopt(sys.argv[1:], 'i:o:h')
except getopt.GetoptError:
    print('\n\nERROR: invalid argument\n', helpStr, file=sys.stderr)
    sys.exit(2)
for opt, arg in opts:
    if(opt == '-i'): ana_file_name = arg.lstrip()
    if(opt == '-o'): output_dir    = arg.lstrip()
    if(opt == '-h'):
        print(helpStr)
        sys.exit(2)
print(f'''
ana_file_name = {ana_file_name}
output_dir    = {output_dir}
''')


# PLOTTING
################################################################

# make canvases
ana_file = r.TFile.Open(ana_file_name, "READ")
def make_canv(name, nx, ny):
    canv = r.TCanvas(name, name, nx*600, ny*400)
    canv.Divide(nx,ny)
    return canv
canv_dict = {
    "photon_spectra": make_canv("photon_spectra", 2, 2),
    "digitization":   make_canv("digitization",   2, 2),
    "pidAerogel":     make_canv("pidAerogel",     5, 2),
    "pidGas":         make_canv("pidGas",         5, 2),
    "pidMerged":      make_canv("pidMerged",      5, 2),
}

# helper functions
def loop_pads(canv, op):
    for pad in canv.GetListOfPrimitives():
        if pad.InheritsFrom(r.TVirtualPad.Class()):
            op(pad)
def draw_profile(hist, style="COLZ"):
    prof = hist.ProfileX("_pfx", 1, -1, "i")
    prof.SetLineColor(r.kBlack)
    prof.SetLineWidth(3)
    hist.Draw(style)
    prof.Draw("SAME")

################################################################

# draw photon spectra
canv = canv_dict["photon_spectra"]
def canv_op(pad):
    pad.SetGrid(1,1)
    pad.SetLogy()
loop_pads(canv, canv_op)
canv.cd(1)
ana_file.Get("phot/phot_spectrum_sim").Draw()
canv.cd(2)
ana_file.Get("phot/nphot_dist").Draw()
canv.cd(3)
ana_file.Get("digi/phot_spectrum_rec").Draw()
canv.cd(4)
ana_file.Get("digi/nhits_dist").Draw()

# draw digitization
canv = canv_dict["digitization"]
def canv_op(pad):
    pad.SetGrid(1,1)
    if pad.GetNumber() < 3:
        pad.SetLogy()
    else:
        pad.SetLogz()
loop_pads(canv, canv_op)
canv.cd(1)
ana_file.Get("digi/adc_dist").Draw()
canv.cd(2)
ana_file.Get("digi/tdc_dist").Draw()
canv.cd(3)
ana_file.Get("digi/tdc_vs_adc").Draw("COLZ")

# draw CherenkovPID
for rad in ["Aerogel", "Gas", "Merged"]:
    pid_name = f'pid{rad}'
    canv = canv_dict[pid_name]
    def canv_op(pad):
        pad.SetGrid(1,1)
    loop_pads(canv, canv_op)
    canv.cd(1)
    ana_file.Get(f'{pid_name}/npe_dist_{rad}').Draw()
    canv.cd(2)
    ana_file.Get(f'{pid_name}/theta_dist_{rad}').Draw()
    canv.cd(3)
    hist = ana_file.Get(f'{pid_name}/thetaResid_dist_{rad}')
    hist.DrawCopy()
    canv.cd(4)
    hist.SetTitle(hist.GetTitle() + " - ZOOM")
    RESID_MAX = 10
    hist.GetXaxis().SetRangeUser(-RESID_MAX, RESID_MAX)
    hist.Draw()
    hist.Fit("gaus", "", "", -RESID_MAX, RESID_MAX)
    canv.cd(5)
    ana_file.Get(f'{pid_name}/highestWeight_dist_{rad}').Draw()
    canv.cd(6)
    draw_profile(ana_file.Get(f'{pid_name}/npe_vs_p_{rad}'))
    canv.cd(7)
    draw_profile(ana_file.Get(f'{pid_name}/theta_vs_p_{rad}'))
    canv.cd(8)
    draw_profile(ana_file.Get(f'{pid_name}/thetaResid_vs_p_{rad}'))
    canv.cd(9)
    ana_file.Get(f'{pid_name}/photonTheta_vs_photonPhi_{rad}').Draw("COLZ")
    canv.cd(10)
    ana_file.Get(f'{pid_name}/mcRindex_{rad}').Draw()


# FINISH
################################################################

pathlib.Path(output_dir).mkdir(parents=True, exist_ok=True)
for name, canvas in canv_dict.items():
    canvas.SaveAs(f'{output_dir}/{name}.png')
ana_file.Close()
