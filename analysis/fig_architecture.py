"""Figure: architecture of the study (one shared C core, several builds, all results).
Run: python -P analysis/fig_architecture.py"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from chartlib import *
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch

style()
fig, ax = plt.subplots(figsize=(10, 4.6))
ax.set_xlim(0, 100); ax.set_ylim(0, 49.5); ax.axis("off")

def box(x, y, w, h, title, sub, col):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.4,rounding_size=1.2", fc=SURFACE, ec=col, lw=1.8))
    ax.text(x + w / 2, y + h - 2.6, title, ha="center", va="top", fontsize=9.5, weight="bold", color=TEXT)
    ax.text(x + w / 2, y + h - 6.4, sub, ha="center", va="top", fontsize=7.6, color=TEXT2, linespacing=1.35)

def arrow(x0, y0, x1, y1):
    ax.add_patch(FancyArrowPatch((x0, y0), (x1, y1), arrowstyle="-|>", mutation_scale=11, lw=1.3, color=TEXT2))

box(34, 31, 32, 13, "Shared core  src/dl_core.c", "Classic Banker's, DBDAA (Algorithm 1),\nDBDAA-WQ, validator; freestanding C,\nno malloc / no I/O", SLOTS[0])
box(1, 13, 22, 13, "Counted build (_cnt)", "operation counters:\ndecision / scan / sort /\nheap comparisons", TEXT2)
box(26, 13, 22, 13, "Timed build (_fast)", "counters compiled out;\nQPC timing, pinned core,\nmedian of 11 batches", TEXT2)
box(51, 13, 22, 13, "Traced build (_trc)", "event trace for the\nstep-through playback", TEXT2)
box(76, 13, 23, 13, "WebAssembly", "zig cc -target\nwasm32-freestanding\n(src/wasm_api.c)", TEXT2)
for x in (12, 37, 62, 87.5):
    arrow(50, 31, x, 26.6)
box(1, 0.5, 47, 10, "Phase programs (native, Windows x86-64)", "phase1_reconcile · phase2_contention · phase3_profile ·\nphase4_verify / select / diag · phase5_benchmark", SLOTS[1])
box(51, 0.5, 48, 10, "Web demo  web/index.html", "simulator, diagnostics, step-through,\ninteractive charts of the Phase 5 data", SLOTS[2])
arrow(12, 13, 18, 11.2); arrow(37, 13, 30, 11.2); arrow(62, 13, 70, 11.2); arrow(87.5, 13, 82, 11.2)
ax.text(1, 48.2, "Generators (bench_common.h, same logic in wasm_api.c): generous · dependency contention c · adversarial chain · unsafe",
        fontsize=7.6, color=TEXT2)
save(fig, "results/fig_architecture.png")
