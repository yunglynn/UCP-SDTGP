"""Summarize 40 MetaDE runs and prepare table rows/figure review artifacts.
Never runs an optimizer or edits the source PDF or existing paper figures.
"""
import os
import ast
import csv
import json
import re
import statistics as stats
import sys
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
OUT=Path(os.environ.get("METADE_RESULTS_DIR", ROOT/"results/metade_shared_10x_20260908"))
SCALES=[1000,10000,100000,1000000]
FIGURES_ONLY="--three-run-figures" in sys.argv
RUNS=3 if FIGURES_ONLY else 10

def scalar(text,label):
    match=re.search(r"^"+re.escape(label)+r" = ([^\s]+)",text,re.M)
    if not match: raise ValueError(f"Missing {label}")
    return float(match.group(1))

def write_csv(path,rows):
    with path.open("w",newline="") as f:
        writer=csv.DictWriter(f,fieldnames=list(rows[0]),lineterminator="\n")
        writer.writeheader();writer.writerows(rows)

records=[];traces=[]
for scale in SCALES:
    for run in range(1,RUNS+1):
        path=OUT/f"metade_t{scale}_run{run}.txt"
        text=path.read_text()
        assert "Protocol = shared-population8-paired-g50" in text
        assert scalar(text,"Migration rounds")==0 and scalar(text,"Local archive size")==0
        row=dict(method="MetaDE",scale=scale,run=run,seed=int(scalar(text,"Seed")))
        assert row["seed"]==20260615+run
        for field,label in [("objective","The best solution"),("runtime_s","Time"),
                            ("energy_raw","Raw energy"),("makespan_s","Makespan"),
                            ("queue_wait_s","Mean manufacturing-operation queue wait"),
                            ("communication_s_per_task","Mean task communication time"),
                            ("transport_total_s","Total transportation time"),
                            ("search_evaluations","Search exact evaluations"),
                            ("initialization_evaluations","Initialization exact evaluations"),
                            ("final_evaluations","Final exact evaluations"),
                            ("parameter_accepts","Parameter accepts")]:
            row[field]=scalar(text,label)
        assert row["search_evaluations"]==800 and row["initialization_evaluations"]==8 and row["final_evaluations"]==8
        row["energy_kwh_per_factory"]=row["energy_raw"]/3600/(scale/1000)
        row["makespan_h"]=row["makespan_s"]/3600
        # Five operations give four intra-job transfers per manufacturing job.
        row["transport_s_per_transfer"]=row["transport_total_s"]/(4*scale)
        row["transport_s_per_job"]=row["transport_total_s"]/scale
        for field,label in [("cloud","Cloud"),("edge","Edge"),("device","Industrial device")]:
            line=re.search(r"^"+label+r" load: (.+)$",text,re.M).group(1)
            values={k:float(v) for k,v in re.findall(r"([\w-]+)=([^,\s]+)",line)}
            row[field+"_activation_pct"]=100*values["used"]/values["total"]
        history={int(g):float(y) for g,y in re.findall(r"^CONVERGENCE,(\d+),([^\n]+)$",text,re.M)}
        assert list(history)==list(range(51))
        assert abs(history[50]-row["objective"])<1e-9
        assert all(history[g]<=history[g-1]+1e-10 for g in range(1,51))
        traces.extend(dict(scale=scale,run=run,seed=row["seed"],generation=g,objective=y) for g,y in history.items())
        records.append(row)
write_csv(OUT/("raw_metrics_3runs.csv" if FIGURES_ONLY else "raw_metrics.csv"),records)
write_csv(OUT/("raw_convergence_3runs.csv" if FIGURES_ONLY else "raw_convergence.csv"),traces)
fields=[k for k in records[0] if k not in ("method","scale","run","seed")]
summaries=[]
for scale in SCALES:
    rows=[r for r in records if r["scale"]==scale]
    summary=dict(method="MetaDE",scale=scale,n=len(rows))
    for field in fields:
        values=[r[field] for r in rows]
        summary[field+"_mean"]=stats.mean(values)
        summary[field+"_sd"]=stats.stdev(values)
    summaries.append(summary)
write_csv(OUT/("summary_metrics_3runs.csv" if FIGURES_ONLY else "summary_metrics.csv"),summaries)
# Match the original Figs. 2-4 three-run seed protocol explicitly.
figure_summaries=[]
for scale in SCALES:
    rows=[r for r in records if r["scale"]==scale and r["run"]<=3]
    assert [r["seed"] for r in rows]==[20260616,20260617,20260618]
    summary=dict(method="MetaDE",scale=scale,n=3)
    for field in fields:
        values=[r[field] for r in rows]
        summary[field+"_mean"]=stats.mean(values)
        summary[field+"_sd"]=stats.stdev(values)
    figure_summaries.append(summary)
write_csv(OUT/"fig2_4_summary_3runs.csv",figure_summaries)
write_csv(OUT/"fig2_4_raw_3runs.csv",[r for r in records if r["run"]<=3])

means=[]
for scale in SCALES:
    for generation in range(51):
        values=[r["objective"] for r in traces if r["scale"]==scale and r["generation"]==generation]
        means.append(dict(scale=scale,method="metade",method_label="MetaDE",
                          generation=generation,mean_objective=stats.mean(values),sd_objective=stats.stdev(values),n=RUNS))
write_csv(OUT/("mean_convergence_3runs.csv" if FIGURES_ONLY else "mean_convergence.csv"),means)

if not FIGURES_ONLY:
    def cells(field,digits=2):
        return " & ".join(f"{r[field+'_mean']:.{digits}f} ({r[field+'_sd']:.{digits}f})" for r in summaries)
    (OUT/"table_iii_metade_rows.tex").write_text("% Objective value block, n=10, sample SD\nMetaDE & "+cells("objective")+" \\\\\n% Runtime block, seconds\nMetaDE & "+cells("runtime_s",3)+" \\\\\n")
    (OUT/"table_iv_metade_rows.tex").write_text("% Energy block, kWh per factory\nMetaDE & "+cells("energy_kwh_per_factory")+" \\\\\n% Makespan block, hours\nMetaDE & "+cells("makespan_h")+" \\\\\n")


print("Validated MetaDE logs, true-evaluation counts and monotone convergence; exported CSV and LaTeX rows.")
