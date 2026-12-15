"""Charts + summary tables for Phase 2 (contention benchmark) and Phase 3 (profiling).
Reads only the CSV files written by the C programs. Run: python -P analysis/charts_phase23.py"""
import csv, os, statistics as st, collections, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chartlib import *
import matplotlib.pyplot as plt

style()
R2, R3 = "results/phase2", "results/phase3"
os.makedirs(f"{R2}/charts", exist_ok=True)
os.makedirs(f"{R3}/charts", exist_ok=True)
md = []  # markdown tables for the docs

# ---------------- Phase 2: sweep ----------------
rows = list(csv.DictReader(open(f"{R2}/e22_sweep.csv")))
agg = collections.defaultdict(list)
for r in rows:
    agg[(float(r["c"]), int(r["n"]), r["alg"])].append(r)
NS = sorted({int(r["n"]) for r in rows})
CS = sorted({float(r["c"]) for r in rows})

def mean(c, n, a, k):
    v = [float(x[k]) for x in agg[(c, n, a)] if x[k] != ""]
    return st.mean(v) if v else float("nan")

show_c = [0.0, 0.5, 0.75, 1.0]
for metric, ylabel, fname in [("decision_cmp", "decision comparisons (paper's metric)", "p2_comparisons_vs_n.png"),
                              ("total_ops", "all comparisons incl. hidden sort/argmax work", "p2_totalops_vs_n.png"),
                              ("t_med_us", "wall-clock time per safety check (µs, median)", "p2_time_vs_n.png")]:
    fig, axs = plt.subplots(1, 4, figsize=(12.5, 3.2), sharey=True)
    fig.subplots_adjust(wspace=0.18)
    for ax, c in zip(axs, show_c):
        for a, dy in (("classic_ff", 6), ("dbdaa", -6)):
            ys = [mean(c, n, a, metric) for n in NS]
            line(ax, NS, ys, a, dy=dy)
        ax.set_xscale("log"); ax.set_yscale("log")
        ax.set_title(f"contention c = {c:g}" + (" (loose)" if c == 0 else " (tight)" if c == 1 else ""))
        ax.set_xlabel("processes n")
        ax.set_xlim(8, 3200 * 5)
    axs[0].set_ylabel(ylabel)
    axs[0].legend(loc="upper left", fontsize=7.5)
    [end_labels(a) for a in fig.axes]
    save(fig, f"{R2}/charts/{fname}", "d = 5 resource types, mean of 5 random instances per point (dependency-contention generator). Log-log axes.")

md.append("### Phase 2 sweep (d=5, mean of 5 instances)\n")
md.append("| c | n | Classic cmp | DBDAA cmp | Classic total ops | DBDAA total ops | Classic µs | DBDAA µs | DBDAA/Classic time |")
md.append("|---|---|---|---|---|---|---|---|---|")
for c in CS:
    for n in [100, 400, 1600, 3200]:
        md.append(f"| {c:g} | {n} | {mean(c,n,'classic_ff','decision_cmp'):,.0f} | {mean(c,n,'dbdaa','decision_cmp'):,.0f} | "
                  f"{mean(c,n,'classic_ff','total_ops'):,.0f} | {mean(c,n,'dbdaa','total_ops'):,.0f} | "
                  f"{mean(c,n,'classic_ff','t_med_us'):,.1f} | {mean(c,n,'dbdaa','t_med_us'):,.1f} | "
                  f"{mean(c,n,'dbdaa','t_med_us')/mean(c,n,'classic_ff','t_med_us'):.2f}× |")

# ---------------- Phase 2: adversarial ----------------
adv = list(csv.DictReader(open(f"{R2}/e23_adversarial.csv")))
fig, axs = plt.subplots(1, 2, figsize=(9, 3.2))
for a, dy in (("classic_ff", -6), ("dbdaa", 6)):
    rs = [r for r in adv if r["alg"] == a]
    ns = [int(r["n"]) for r in rs]
    line(axs[0], ns, [int(r["checks"]) for r in rs], a, dy=dy)
    line(axs[1], ns, [float(r["t_med_us"]) for r in rs], a, dy=dy)
ns = sorted({int(r["n"]) for r in adv})
axs[0].plot(ns, [n * (n + 1) / 2 for n in ns], color=TEXT2, lw=1.5, ls=(0, (6, 4)), zorder=2)
axs[0].annotate("n(n+1)/2", (ns[-2], ns[-2] * (ns[-2] + 1) / 2), xytext=(-40, 10), textcoords="offset points", fontsize=7.5, color=TEXT2)
for ax, t, yl in ((axs[0], "Per-process checks", "checks"), (axs[1], "Wall-clock time", "µs (median)")):
    ax.set_xscale("log"); ax.set_yscale("log"); ax.set_title(t); ax.set_xlabel("processes n"); ax.set_ylabel(yl)
    ax.set_xlim(8, 3200 * 5)
axs[0].legend(loc="upper left", fontsize=7.5)
[end_labels(a) for a in fig.axes]
save(fig, f"{R2}/charts/p2_adversarial.png", "Adversarial chain (flaw F4): Max_Need decreases along the only feasible order. DBDAA needs exactly n cycles.")

# ---------------- Phase 2: unsafe (F5) ----------------
un = list(csv.DictReader(open(f"{R2}/e24_unsafe.csv")))
lit = [r for r in un if r["variant"] == "dbdaa_literal"]
fig, ax = plt.subplots(figsize=(5.5, 3.2))
caps = [int(r["cycle_cap"]) for r in lit]
ax.plot(caps, [int(r["decision_cmp"]) for r in lit], color=ALG_COLOR["dbdaa"], lw=2, marker="s", ms=4.5, mec=SURFACE, mew=1.5)
ax.annotate("paper-literal DBDAA: never says UNSAFE,\nwork grows without bound", (caps[-2], int(lit[-2]["decision_cmp"])),
            xytext=(-150, 10), textcoords="offset points", fontsize=7.5)
for r, key, txt in ((next(r for r in un if r["variant"] == "classic"), "classic_ff", "Classic: UNSAFE after {} comparisons"),
                    (next(r for r in un if r["variant"] == "dbdaa_fixed"), "dbdaa", "DBDAA + our no-progress exit: UNSAFE after {}")):
    y = int(r["decision_cmp"])
    ax.axhline(y, color=TEXT2, lw=1.5, ls=(0, (6, 4)), zorder=1)
    ax.annotate(txt.format(y), (caps[0], y), xytext=(2, 4), textcoords="offset points", fontsize=7.5, color=TEXT2)
ax.set_xscale("log"); ax.set_yscale("log"); ax.set_xlabel("cycle cap imposed by the experiment"); ax.set_ylabel("decision comparisons")
ax.set_title("Unsafe state (n=100, 5 mutually blocked processes)")
[end_labels(a) for a in fig.axes]
save(fig, f"{R2}/charts/p2_unsafe_f5.png")

# ---------------- Phase 3: part A original sections ----------------
pa = list(csv.DictReader(open(f"{R3}/partA_original_sections.csv")))
groups = [("allocator (malloc + free)", ["malloc (per-process rows)", "free"]),
          ("Need / Max_Need compute", ["Need/Max_Need/Work compute"]),
          ("SRQ sort (insertion)", ["SRQ sort (insertion)"]),
          ("per-process check", ["per-process check"]),
          ("release + queue rebuild", ["release (Available += Alloc)", "queue rebuild per cycle"])]
fig, axs = plt.subplots(1, 3, figsize=(12.5, 2.6), sharex=False)
fig.subplots_adjust(wspace=0.3)
md.append("\n### Phase 3 Part A: original code, section times (µs, median of 201 runs, timer overhead removed)\n")
md.append("| workload | n | algorithm | allocator | compute | SRQ sort | check | release+queue | sum |")
md.append("|---|---|---|---|---|---|---|---|---|")
for ax, (wl, n) in zip(axs, [("generous", 100), ("generous", 400), ("generous", 1600)]):
    for yi, alg in enumerate(["dbdaa_original", "classic_original"]):
        rs = {r["section"]: float(r["median_us"]) for r in pa if r["workload"] == wl and int(r["n"]) == n and r["alg"] == alg}
        left = 0
        vals = []
        for gi, (g, secs) in enumerate(groups):
            v = sum(rs.get(s, 0.0) for s in secs)
            vals.append(v)
            if v > 0:
                ax.barh(yi, v, left=left, height=0.5, color=SLOTS[gi], edgecolor=SURFACE, linewidth=2, label=g if yi == 0 else None)
            left += v
        ax.annotate(f"{left:,.0f} µs", (left, yi), xytext=(4, 0), textcoords="offset points", va="center", fontsize=7.5)
        md.append(f"| {wl} | {n} | {alg.replace('_original','')} | " + " | ".join(f"{v:,.1f}" for v in vals) + f" | {left:,.1f} |")
    ax.set_yticks([0, 1], ["DBDAA", "Classic"]); ax.set_title(f"n = {n}"); ax.set_xlabel("µs per safety check")
    ax.grid(axis="y", visible=False)
    ax.set_xlim(0, ax.get_xlim()[1] * 1.15)
axs[0].legend(loc="upper center", bbox_to_anchor=(1.7, -0.35), ncol=5, fontsize=7.5)
[end_labels(a) for a in fig.axes]
save(fig, f"{R3}/charts/p3_original_sections.png")

# ---------------- Phase 3: part B fair-core stages ----------------
pb = list(csv.DictReader(open(f"{R3}/partB_core_stages.csv")))
md.append("\n### Phase 3 Part B: fair core DBDAA, stage shares of total time\n")
md.append("| workload | n | DBDAA µs | Max_Need | SRQ sort | paired argmax/argmin check | rest of cycle loop | Classic µs |")
md.append("|---|---|---|---|---|---|---|---|")
wls = [("generous", "generous (Finding B setting)"), ("dep_c0.5", "dependency c = 0.5"), ("dep_c1.0", "dependency c = 1 (tight)")]
fig, axs = plt.subplots(1, 3, figsize=(12.5, 2.9))
fig.subplots_adjust(wspace=0.32)
segs = [("Max_Need", SLOTS[0]), ("SRQ sort", SLOTS[1]), ("paired argmax/argmin check", SLOTS[2]), ("rest of cycle loop (re-checks, release)", SLOTS[3])]
for ax, (wl, title) in zip(axs, wls):
    rs = [r for r in pb if r["workload"] == wl]
    for yi, r in enumerate(rs):
        tot = float(r["dbdaa_total_us"])
        parts = [float(r["maxneed_us"]), float(r["sort_us"]), float(r["paired_check_overhead_us"]),
                 float(r["loop_paired_us"]) - float(r["paired_check_overhead_us"])]
        s = sum(parts)
        left = 0
        for (lab, col), v in zip(segs, parts):
            ax.barh(yi, 100 * v / s, left=left, height=0.55, color=col, edgecolor=SURFACE, linewidth=2, label=lab if yi == 0 else None)
            left += 100 * v / s
        md.append(f"| {wl} | {r['n']} | {tot:,.1f} | " + " | ".join(f"{100*v/s:.1f}%" for v in parts) + f" | {float(r['classic_us']):,.1f} |")
    ax.set_yticks(range(len(rs)), [f"n={r['n']}" for r in rs]); ax.set_xlim(0, 100); ax.set_title(title)
    ax.set_xlabel("% of DBDAA wall-clock time"); ax.grid(axis="y", visible=False)
axs[0].legend(loc="upper center", bbox_to_anchor=(1.7, -0.3), ncol=4, fontsize=7.5)
[end_labels(a) for a in fig.axes]
save(fig, f"{R3}/charts/p3_core_stage_shares.png")

# ---------------- Phase 3: part C d-sweep ----------------
pc = list(csv.DictReader(open(f"{R3}/partC_dsweep.csv")))
fig, axs = plt.subplots(1, 2, figsize=(9, 3.2))
md.append("\n### Phase 3 Part C: d-sweep (n = 400, full-path workload)\n")
md.append("| d | Classic ops/check | DBDAA decision cmp/check | DBDAA all ops/check | Classic ns/process | DBDAA ns/process | ratio |")
md.append("|---|---|---|---|---|---|---|")
for a, dy in (("classic_ff", 6), ("dbdaa", -6)):
    rs = [r for r in pc if r["alg"] == a]
    ds = [int(r["d"]) for r in rs]
    line(axs[0], ds, [float(r["total_ops_per_check"]) for r in rs], a, dy=dy)
    line(axs[1], ds, [float(r["time_ns_per_process"]) for r in rs], a, dy=dy)
cl = {int(r["d"]): r for r in pc if r["alg"] == "classic_ff"}
db = {int(r["d"]): r for r in pc if r["alg"] == "dbdaa"}
for d in sorted(cl):
    md.append(f"| {d} | {float(cl[d]['total_ops_per_check']):.1f} | {float(db[d]['decision_cmp_per_check']):.1f} | {float(db[d]['total_ops_per_check']):.1f} | "
              f"{float(cl[d]['time_ns_per_process']):.0f} | {float(db[d]['time_ns_per_process']):.0f} | {float(db[d]['time_us'])/float(cl[d]['time_us']):.1f}× |")
for ax, t, yl in ((axs[0], "Comparisons per check (all)", "comparisons"), (axs[1], "Time per process", "ns")):
    ax.set_xscale("log", base=2); ax.set_yscale("log"); ax.set_title(t); ax.set_xlabel("resource types d"); ax.set_ylabel(yl)
    ax.set_xlim(1.6, 64 * 2.5)
axs[0].legend(loc="upper left", fontsize=7.5)
[end_labels(a) for a in fig.axes]
save(fig, f"{R3}/charts/p3_dsweep.png", "DBDAA's paired Max_Need/Min_A check rescans the unmarked resources every round: O(d^2) per check vs O(d) for Classic.")

open("results/phase23_tables.md", "w", encoding="utf-8").write("\n".join(md) + "\n")
print("wrote results/phase23_tables.md")
