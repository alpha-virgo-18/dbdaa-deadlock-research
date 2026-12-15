"""Phase 4 selection chart: every candidate design on every regime (n = 3200).
Emphasis encoding: the three tiers keep their fixed colours; ablations are grey
with distinct marker shapes (identity never by colour alone; the table in
docs/03 carries every number). Run: python -P analysis/charts_phase4.py"""
import csv, os, sys, statistics as st, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chartlib import *
import matplotlib.pyplot as plt

style()
rows = list(csv.DictReader(open("results/phase4/selection.csv")))
os.makedirs("results/phase4/charts", exist_ok=True)
agg = collections.defaultdict(list)
for r in rows:
    if int(r["n"]) == 3200:
        agg[(r["workload"], r["alg"])].append(float(r["t_med_us"]))
wls = ["loose c=0", "moderate c=0.5", "high c=0.75", "tight c=1", "adversarial"]
algs = [("classic_ff", SLOTS[0], "o", "Classic Banker's"), ("dbdaa", SLOTS[1], "s", "DBDAA"),
        ("abl_dbdaa_radix", "#8c8c8c", "^", "ablation: radix sort only"),
        ("abl_dbdaa_nosort", "#8c8c8c", "v", "ablation: no sort"),
        ("abl_wq_arrival", "#8c8c8c", "<", "ablation: wait queues, arrival order"),
        ("abl_wq_eager", "#8c8c8c", ">", "ablation: eager wake (design v1)"),
        ("dbdaa_wq", SLOTS[2], "D", "DBDAA-WQ (ours)")]
fig, ax = plt.subplots(figsize=(8.5, 3.6))
for k, (a, col, mk, lab) in enumerate(algs):
    ys = [i + (k - 3) * 0.09 for i in range(len(wls))]
    xs = [st.mean(agg[(w, a)]) for w in wls]
    big = a in ("classic_ff", "dbdaa", "dbdaa_wq")
    ax.scatter(xs, ys, s=60 if big else 30, marker=mk, color=col, edgecolor=SURFACE, linewidth=1.5,
               zorder=4 if big else 3, label=lab)
ax.set_xscale("log")
ax.set_yticks(range(len(wls)), wls)
ax.invert_yaxis()
ax.set_xlabel("median wall-clock time per safety check (µs, log scale), n = 3200, d = 5")
ax.grid(axis="y", visible=False)
ax.legend(loc="upper left", bbox_to_anchor=(1.01, 1.0), fontsize=7.5)
ax.set_title("Phase 4 design selection: every candidate on every regime")
save(fig, "results/phase4/charts/p4_selection.png", "Mean of 3 instances per regime. Numbers: docs/03_phase4_tier3_design.md section 4.")
