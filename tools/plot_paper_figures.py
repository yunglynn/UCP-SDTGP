"""Regenerate accepted Figs. 2-5; requires legally installed Times New Roman."""
import csv,json,os
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'results/metade_shared_10x_20260908'
SCALES=[1000,10000,100000,1000000]
FIGURES_ONLY=False
from matplotlib import font_manager
if os.environ.get('TIMES_NEW_ROMAN_FONT'):
    font_manager.fontManager.addfont(os.environ['TIMES_NEW_ROMAN_FONT'])
for font_path in Path('/System/Library/Fonts/Supplemental').glob('Times New Roman*.ttf'):
    font_manager.fontManager.addfont(str(font_path))
font_manager.findfont('Times New Roman', fallback_to_default=False)
figure_summaries=[{k:(float(v) if k!='method' else v) for k,v in r.items()} for r in csv.DictReader((OUT/'fig2_4_summary_3runs.csv').open())]
means=[{k:(float(v) if k not in ['method','method_label'] else v) for k,v in r.items()} for r in csv.DictReader((OUT/'mean_convergence.csv').open())]
# Figures are review artifacts. Preserve existing numeric values explicitly.
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
arrays={k:np.array(v) for k,v in json.loads((ROOT/'results/paper_inputs/fig2_4_baseline_arrays.json').read_text()).items()}
labels=["UCP-PEA","MadDE","QPHH","FCA-G","SoEA-BBRL","HGA","BP-CDE","AMTSA","NL-SHADE-LBC","SLPSO-ARS","MetaDE"]
colors=["#4C9BE8","#F28E4B","#62B879","#D66BA0"]
from matplotlib import font_manager
for font_path in Path("/System/Library/Fonts/Supplemental").glob("Times New Roman*.ttf"):
    font_manager.fontManager.addfont(str(font_path))
plt.rcParams.update({"font.family":"Times New Roman","font.size":10,"savefig.dpi":180,
                     "mathtext.fontset":"custom","mathtext.rm":"Times New Roman",
                     "mathtext.it":"Times New Roman:italic","mathtext.bf":"Times New Roman:bold",
                     "svg.fonttype":"path"})

def save(fig,name):
    from matplotlib.text import Text
    for text in fig.findobj(Text):
        if text.get_text():
            resolved = font_manager.findfont(text.get_fontproperties(), fallback_to_default=False)
            assert "Times New Roman" in resolved, (name, text.get_text(), resolved)
    fig.savefig(OUT/(name+".png"),bbox_inches="tight")
    fig.savefig(OUT/(name+".svg"),bbox_inches="tight")
    plt.close(fig)

def bar_figure(fields,source_arrays,titles,name):
    if name == "fig2_with_metade_review":
        from plot_metade_fig2_reference import render
        render()
        return
    previous_rc = plt.rcParams.copy()
    if name == "fig4_with_metade_review":
        from matplotlib import font_manager
        pass # Font availability was checked before plotting.
        plt.rcParams.update({
            "font.family": "Times New Roman",
            "mathtext.fontset": "custom",
            "mathtext.rm": "Times New Roman",
            "mathtext.it": "Times New Roman:italic",
            "mathtext.bf": "Times New Roman:bold",
            "svg.fonttype": "path",
        })
    figure_height = 2.7 if name == "fig4_with_metade_review" else (4.4 if name == "fig3_with_metade_review" else max(5.5,2.1*len(fields)+2.1))
    fig,axes=plt.subplots(len(fields),1,figsize=(12,figure_height),squeeze=False)
    x=np.arange(11);width=.19
    for index,(field,original,title) in enumerate(zip(fields,source_arrays,titles)):
        ax=axes[index,0]
        new=np.array([r[field+"_mean"] for r in figure_summaries])
        values=np.column_stack([original,new])
        for s in range(4):
            ax.bar(x+(s-1.5)*width,values[s],width,color=colors[s],label=f"T=$10^{s+3}$",edgecolor="white",linewidth=.3)
        ax.set_xticks(x,[str(i+1) for i in x])
        if name != "fig4_with_metade_review":
            ax.set_title(title,fontsize=11)
        pad=max(.01,(values.max()-values.min())*.15)
        ax.set_ylim(max(0,values.min()-pad),values.max()+pad)
        ax.grid(axis="y",alpha=.2);ax.set_axisbelow(True)
        for spine in ax.spines.values():
            spine.set_color("#888888")
            spine.set_linewidth(.45)
    handles,legend=axes[0,0].get_legend_handles_labels()
    fig.legend(handles,legend,ncol=4,loc="upper center",bbox_to_anchor=(.5,.985),frameon=False)
    if name in ("fig3_with_metade_review", "fig4_with_metade_review"):
        # Two independently spaced rows use the full chart width without
        # reserving a third row or shrinking the algorithm labels.
        footnote_rows = [(range(6),.095),(range(6,11),.025)] if name == "fig4_with_metade_review" else [(range(6),.080),(range(6,11),.025)]
        for indices,y in footnote_rows:
            texts=[fig.text(0,y,f"({j+1}) {labels[j]}",fontsize=9) for j in indices]
            fig.canvas.draw()
            renderer=fig.canvas.get_renderer()
            widths=[t.get_window_extent(renderer).width/fig.bbox.width for t in texts]
            gap=(.90-sum(widths))/(len(texts)-1)
            left=.06
            for t,w in zip(texts,widths):
                t.set_x(left)
                left+=w+gap
        fig.subplots_adjust(top=.85 if len(fields)==1 else .87,bottom=.27 if len(fields)==1 else .18,hspace=.32)
    else:
        mapping="\n".join("    ".join(f"({j+1}) {labels[j]}" for j in range(i,min(i+4,11))) for i in range(0,11,4))
        fig.text(.06,.025,mapping,fontsize=9,linespacing=1.8)
        fig.subplots_adjust(top=.9,bottom=.19,hspace=.55)
    save(fig,name)
    plt.rcParams.update(previous_rc)

bar_figure(["cloud_activation_pct","edge_activation_pct","device_activation_pct"],
           [arrays["resource"][:,:,i] for i in range(3)],
           ["(a) Cloud activation (%)","(b) Edge activation (%)","(c) Industrial device activation (%)"],"fig2_with_metade_review")
bar_figure(["communication_s_per_task","transport_s_per_transfer"],[arrays["communication"],arrays["transport"]],
           ["(a) Communication time (s/task)","(b) Transportation time (s/transfer)"],"fig3_with_metade_review")
bar_figure(["queue_wait_s"],[arrays["queue"]],["Mean waiting time per manufacturing operation (s)"],"fig4_with_metade_review")

if FIGURES_ONLY:
    print("Saved Figs. 2-4 using three fixed runs at each scale.")
    sys.exit(0)

old=list(csv.DictReader((ROOT/"results/paper_inputs/fig5_baseline_mean_convergence.csv").open()))
keys=["component_policy","madde","qphh","fca_g","soea_bbrl","hga","bipop_cde","amtsa","nlshade_lbc","slpso_ars"]
line_colors=["#0072B2","#E69F00","#009E73","#CC79A7","#56B4E9","#D55E00","#7A5195","#8C6D31","#4D4D4D","#b4a600"]
fig,axes=plt.subplots(2,2,figsize=(11,6.4))
for ax,scale in zip(axes.flat,SCALES):
    for key,label,color in zip(keys,labels,line_colors):
        series=sorted([r for r in old if r["method"]==key and int(r["scale"])==scale],key=lambda r:int(r["generation"]))
        assert len(series)==51
        ax.plot(range(51),[float(r["mean_objective"]) for r in series],label=label,color=color,lw=1)
    new=[r for r in means if r["scale"]==scale]
    ax.plot(range(51),[r["mean_objective"] for r in new],label=labels[-1],color="#B65D5D",lw=1,ls="-")
    ax.set_title(f"T={scale:,}",fontsize=19)
    ax.set_xlabel("Generation",fontsize=18)
    ax.set_ylabel("Objective value",fontsize=18)
    ax.tick_params(axis="both",labelsize=17)
    ax.grid(alpha=.2)
handles,legend=axes[0,0].get_legend_handles_labels()
for start,end,y in [(0,6,.062),(6,11,.005)]:
    fig.legend(handles[start:end],legend[start:end],ncol=end-start,
               loc="lower center",bbox_to_anchor=(.5,y),frameon=False,fontsize=16,
               columnspacing=.7,handlelength=1.2,handletextpad=.4,labelspacing=.35)
fig.tight_layout(rect=(0,.135,1,1),h_pad=.3,w_pad=.8)
save(fig,"fig5_with_metade_review")
print("Saved Figs. 2-5 review PNG/SVG; original paper and figures unchanged.")
