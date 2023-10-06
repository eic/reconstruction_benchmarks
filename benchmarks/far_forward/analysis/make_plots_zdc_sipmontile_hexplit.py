import numpy as np, pandas as pd, matplotlib.pyplot as plt
import sys

infile=sys.argv[1]
outdir=sys.argv[2]

df=pd.read_csv(infile)
print(df.columns)
#first the px over pz
plt.hist(df.eval("(x_reco_rw/z_reco_rw-x_truth/z_truth)*1000"), bins=np.linspace(-2,2, 20), histtype='step', label='HEXPLIT')
plt.hist(df.eval("(x_reco/z_reco-x_truth/z_truth)*1000"), bins=np.linspace(-2,2, 20), histtype='step', label='baseline')
plt.xlabel("$x_{\\rm reco}/z_{\\rm reco}-x_{\\rm truth}/z_{\\rm reco}$ [mrad]")
plt.ylabel("events")
plt.legend()
print("saving to file,",outdir+"/residuals_x.png")
plt.savefig(outdir+"/residuals_x.png")


plt.figure()
plt.hist(df.eval("(y_reco_rw/z_reco_rw-y_truth/z_truth)*1000"), bins=np.linspace(-2, 2, 20), histtype='step', label='HEXPLIT')
plt.hist(df.eval("(y_reco/z_reco-y_truth/z_truth)*1000"), bins=np.linspace(-2, 2, 20), histtype='step', label='baseline')
plt.xlabel("$y_{\\rm reco}/z_{\\rm reco}-y_{\\rm truth}/z_{\\rm reco}$ [mrad]")
plt.ylabel("events")
plt.legend()
print("saving to file,",outdir+"/residuals_y.png")
plt.savefig(outdir+"/residuals_y.png")

print([np.std(df[a][abs(df[a])<70]) for a in "dx dx_rw dy dy_rw".split()])

