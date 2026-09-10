"""Fig. 2 typography/layout matched to resource-ratios-group.html.
34 CSS px chart text; 30 CSS px method key, rendered at 2x.
"""
from pathlib import Path
import ast,csv
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib import font_manager
from matplotlib.ticker import FuncFormatter, MaxNLocator
from matplotlib.patches import Patch
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'results/metade_shared_10x_20260908'

def render():
    import json,os
    if os.environ.get('TIMES_NEW_ROMAN_FONT'):
        font_manager.fontManager.addfont(os.environ['TIMES_NEW_ROMAN_FONT'])
    for font_path in Path('/System/Library/Fonts/Supplemental').glob('Times New Roman*.ttf'):
        font_manager.fontManager.addfont(str(font_path))
    font_manager.findfont('Times New Roman',fallback_to_default=False)
    arrays={'resource':np.array(json.loads((ROOT/'results/paper_inputs/fig2_4_baseline_arrays.json').read_text())['resource'])}
    rows=list(csv.DictReader((OUT/'fig2_4_summary_3runs.csv').open()))
    colors=['#4C9BE8','#F28E4B','#62B879','#D66BA0']
    labels=['UCP-PEA','MadDE','QPHH','FCA-G','SoEA-BBRL','HGA','Bi-Population CDE','AMTSA','NL-SHADE-LBC','SLPSO-ARS','MetaDE']
    # 100 logical pixels/inch and 200 output dpi reproduce the reference's 2x export.
    W,H=2180,850
    text_pt=34*72/100
    key_pt=30*72/100
    with plt.rc_context({'font.family':'Times New Roman','font.size':text_pt,
                         'svg.fonttype':'path','axes.linewidth':.45, 'mathtext.fontset':'custom', 'mathtext.rm':'Times New Roman', 'mathtext.it':'Times New Roman:italic', 'mathtext.bf':'Times New Roman:bold'}):
        fig=plt.figure(figsize=(W/100,H/100),dpi=200,facecolor='white')
        titles=['(a) Cloud-resource activation ratio','(b) Edge-resource activation ratio','(c) Industrial-device activation ratio']
        fields=['cloud_activation_pct','edge_activation_pct','device_activation_pct']
        for k,top in enumerate([90,310,530]):
            ax=fig.add_axes([95/W,(H-top-150)/H,(W-105)/W,150/H])
            vals=np.column_stack([arrays['resource'][:,:,k],[float(r[fields[k]+'_mean']) for r in rows]])
            lo,hi=float(vals.min()),float(vals.max());span=max(.1,hi-lo)
            lower=lo-span*(.03 if k==0 else .35);upper=hi+span*.08
            ax.set_ylim(lower,upper)
            ax.set_xlim(-.58,10.58)
            x=np.arange(11);width=.205
            for j,c in enumerate(colors):
                for i in range(11):
                    ax.bar(x[i]+(j-1.5)*width,vals[j,i]-lower,width*.96,bottom=lower,
                           color=c,alpha=.68,
                           edgecolor='none',linewidth=.6)
            ax.set_title(titles[k],fontfamily='Times New Roman',fontsize=text_pt,pad=8)
            ax.set_xticks(x,[str(i) for i in range(1,12)])
            ax.tick_params(axis='x',length=0,pad=2,labelsize=text_pt)
            ax.tick_params(axis='y',length=3,pad=1,labelsize=text_pt,width=.5)
            ax.yaxis.set_major_locator(MaxNLocator(nbins=4,steps=[1,2,2.5,5,10]))
            if k==0: ax.set_yticks([20,40,60,80,100])
            ax.yaxis.set_major_formatter(FuncFormatter(lambda v,pos:f'{v:g}%'))
            ax.grid(axis='y',color='#b8b8b8',alpha=.5,linewidth=.55)
            ax.set_axisbelow(True)
            for spine in ax.spines.values():spine.set_color('#888888')
        legend=[Patch(facecolor=c,edgecolor='none') for c in colors]
        fig.legend(legend,[r'T=$10^3$',r'T=$10^4$',r'T=$10^5$',r'T=$10^6$'],ncol=4,
                   loc='upper center',bbox_to_anchor=(.5,.995),frameon=False,
                   handlelength=.65,handleheight=.55,handletextpad=.12,columnspacing=.45,
                   borderaxespad=0,borderpad=0,fontsize=text_pt)
        for i,label in enumerate(labels):
            col=i%5;row=i//5
            fig.text((45+col*423)/W,1-(745+40*row)/H,f'({i+1}) {label}',
                     fontsize=key_pt,fontfamily='Times New Roman',va='baseline')
        fig.savefig(OUT/'fig2_with_metade_review.png',dpi=200)
        fig.savefig(OUT/'fig2_with_metade_review.svg')
        plt.close(fig)
if __name__=='__main__':render()
