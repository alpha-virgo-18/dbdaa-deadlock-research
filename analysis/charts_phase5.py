"""Phase 5 charts + tables (three-way benchmark) and the JSON the web demo embeds.
Run: python -P analysis/charts_phase5.py"""
import csv, os, sys, json, statistics as st, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chartlib import *
import matplotlib.pyplot as plt

style()
R5 = "results/phase5"
os.makedirs(f"{R5}/charts", exist_ok=True)
KEYS = ["classic_ff", "dbdaa", "dbdaa_wq"]
rows = list(csv.DictReader(open(f"{R5}/sweep.csv")))
agg = collections.defaultdict(list)
for r in rows:
    w = "adversarial" if r["workload"] == "adversarial" else f"c={float(r['c']):.2f}"
    agg[(w, int(r["n"]), r["alg"])].append(r)
WL = ["c=0.00", "c=0.25", "c=0.50", "c=0.75", "c=1.00", "adversarial"]
NS = sorted({int(r["n"]) for r in rows})
def m(w, n, a, k):
    return st.mean(float(x[k]) for x in agg[(w, n, a)])
TITLE = {"c=0.00": "loose (c = 0)", "c=0.25": "c = 0.25", "c=0.50": "moderate (c = 0.5)", "c=0.75": "high (c = 0.75)",
         "c=1.00": "tight chain (c = 1)", "adversarial": "adversarial chain"}

for metric, ylabel, fname in [("t_med_us", "µs per safety check (median)", "p5_time_vs_n.png"),
                              ("decision_cmp", "decision comparisons (paper's metric)", "p5_cmp_vs_n.png"),
                              ("total_ops", "all comparisons incl. hidden work", "p5_totalops_vs_n.png")]:
    show = ["c=0.00", "c=0.50", "c=0.75", "c=1.00", "adversarial"]
    fig, axs = plt.subplots(1, 5, figsize=(15, 3.3), sharey=True)
    fig.subplots_adjust(wspace=0.16)
    for ax, w in zip(axs, show):
        for a in KEYS:
            line(ax, NS, [max(m(w, n, a, metric), 1e-3) for n in NS], a)
        ax.set_xscale("log"); ax.set_yscale("log"); ax.set_title(TITLE[w]); ax.set_xlabel("processes n")
        ax.set_xlim(7, 6400 * 6)
    axs[0].set_ylabel(ylabel)
    axs[0].legend(loc="upper left", fontsize=7.5)
    [end_labels(a) for a in fig.axes]
    save(fig, f"{R5}/charts/{fname}", "Native build, d = 5, mean of 5 instances per point, log-log axes. Data: results/phase5/sweep.csv")

# speed-up at n = 3200 and 6400 (horizontal grouped bars, log scale, reference line at 1x)
fig, axs = plt.subplots(1, 2, figsize=(11, 3.4), sharey=True)
for ax, n in zip(axs, [3200, 6400]):
    ys = range(len(WL))
    for k, (ref, col, lab) in enumerate([("dbdaa", SLOTS[1], "vs DBDAA"), ("classic_ff", SLOTS[0], "vs Classic Banker's")]):
        v = [m(w, n, ref, "t_med_us") / m(w, n, "dbdaa_wq", "t_med_us") for w in WL]
        yy = [y + (k - 0.5) * 0.36 for y in ys]
        ax.barh(yy, v, height=0.32, color=col, label=lab, left=0)
        for y, x in zip(yy, v):
            ax.annotate(f"{x:.2f}×", (x, y), xytext=(4, 0), textcoords="offset points", va="center", fontsize=7.5)
    ax.axvline(1, color=TEXT2, lw=1.5, ls=(0, (6, 4)))
    ax.annotate("1× = equal speed", (1, len(WL) - 0.35), xytext=(4, 6), textcoords="offset points", fontsize=7.5, color=TEXT2)
    ax.set_xscale("log"); ax.set_yticks(list(ys), [TITLE[w] for w in WL]); ax.invert_yaxis()
    ax.set_title(f"Speed-up of DBDAA-WQ, n = {n:,}"); ax.set_xlabel("× faster (log scale; < 1 means slower)")
    ax.grid(axis="y", visible=False); ax.set_xlim(0.2, 2500)
axs[0].legend(loc="lower right", fontsize=7.5)
[end_labels(a) for a in fig.axes]
save(fig, f"{R5}/charts/p5_speedup.png", "Ratio of median times, mean of 5 instances. Data: results/phase5/sweep.csv")

# d-sweep
dr = list(csv.DictReader(open(f"{R5}/dsweep.csv")))
fig, axs = plt.subplots(1, 2, figsize=(10, 3.3))
for ax, (w, t) in zip(axs, [("fullpath", "full-path workload (every check walks all rounds)"), ("dep_c0.5", "dependency c = 0.5")]):
    for a in KEYS:
        rs = [r for r in dr if r["workload"] == w and r["alg"] == a]
        line(ax, [int(r["d"]) for r in rs], [float(r["t_med_us"]) for r in rs], a)
    ax.set_xscale("log", base=2); ax.set_yscale("log"); ax.set_title(t); ax.set_xlabel("resource types d"); ax.set_xlim(1.6, 64 * 2.6)
axs[0].set_ylabel("µs per safety check (n = 400)")
axs[0].legend(loc="upper left", fontsize=7.5)
[end_labels(a) for a in fig.axes]
save(fig, f"{R5}/charts/p5_dsweep.png", "DBDAA-WQ keeps DBDAA's per-process check, so it inherits that check's O(d^2) growth.")

# ---------------- tables ----------------
md = ["### Phase 5: three-way sweep (d = 5, mean of 5 instances)\n",
      "| regime | n | Classic µs | DBDAA µs | DBDAA-WQ µs | WQ vs DBDAA | WQ vs Classic | Classic cmp | DBDAA cmp | DBDAA-WQ cmp |",
      "|---|---|---|---|---|---|---|---|---|---|"]
for w in WL:
    for n in NS:
        t = [m(w, n, a, "t_med_us") for a in KEYS]
        c = [m(w, n, a, "decision_cmp") for a in KEYS]
        md.append(f"| {TITLE[w]} | {n:,} | {t[0]:,.2f} | {t[1]:,.2f} | {t[2]:,.2f} | {t[1]/t[2]:.2f}× | {t[0]/t[2]:.2f}× | "
                  f"{c[0]:,.0f} | {c[1]:,.0f} | {c[2]:,.0f} |")
rep = list(csv.DictReader(open(f"{R5}/repeat.csv")))
md += ["\n### Phase 5: repeatability (3 independent runs, n = 3,200, mean of 3 instances each)\n",
       "| regime | WQ vs DBDAA (min–max) | WQ vs Classic (min–max) |", "|---|---|---|"]
reprows = []
for w in ["c=0.00", "c=0.50", "c=0.75", "c=1.00", "adversarial"]:
    tags = sorted({r["run_tag"] for r in rep})
    vd, vc = [], []
    for tg in tags:
        T = {r["alg"]: float(r["t_med_us"]) for r in rep if r["run_tag"] == tg and r["workload"] == w}
        vd.append(T["dbdaa"] / T["dbdaa_wq"]); vc.append(T["classic_ff"] / T["dbdaa_wq"])
    md.append(f"| {TITLE[w]} | {min(vd):.2f}–{max(vd):.2f}× | {min(vc):.2f}–{max(vc):.2f}× |")
    reprows.append({"w": w, "d0": min(vd), "d1": max(vd), "c0": min(vc), "c1": max(vc), "k": len(tags)})
open("results/phase5_tables.md", "w", encoding="utf-8").write("\n".join(md) + "\n")
print("wrote results/phase5_tables.md")

# ---------------- JSON for the web demo ----------------
pap = list(csv.DictReader(open(f"{R5}/paper.csv")))
dx = {"d": sorted({int(r["d"]) for r in dr})}
for a in KEYS:
    dx[a] = [float(r["t_med_us"]) for r in dr if r["workload"] == "fullpath" and r["alg"] == a]
web = {"sweep": {w: {"n": NS, **{a: {"t": [round(m(w, n, a, "t_med_us"), 4) for n in NS],
                                       "c": [round(m(w, n, a, "decision_cmp"), 1) for n in NS]} for a in KEYS}} for w in WL},
       "dsweep": dx,
       "paper": [{"ds": r["dataset"], "alg": r["alg"], "v": r["verdict"], "cmp": int(r["decision_cmp"]), "t": float(r["t_med_us"])} for r in pap],
       "repeat": reprows}
json.dump(web, open("web/results_data.json", "w"), separators=(",", ":"))
print("wrote web/results_data.json")
