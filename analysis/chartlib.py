"""Shared chart styling (validated palette: categorical slots 1-3 pass all-pairs
CVD/normal-vision checks; orange/aqua need visible labels -> every chart
direct-labels its series and the report carries the numbers in tables)."""
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

SURFACE = "#ffffff"
TEXT = "#191919"
TEXT2 = "#666666"
GRID = "#e6e6e6"
SLOTS = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]

# colour follows the entity, never its rank
ALG_COLOR = {
    "classic_ff": SLOTS[0], "Classic Banker's": SLOTS[0],
    "dbdaa": SLOTS[1], "DBDAA": SLOTS[1],
    "dbdaa_wq": SLOTS[2], "DBDAA-WQ (ours)": SLOTS[2],
}
ALG_LABEL = {"classic_ff": "Classic Banker's", "dbdaa": "DBDAA", "dbdaa_wq": "DBDAA-WQ (ours)",
             "classic_paper": "Classic (paper counting)", "abl_dbdaa_radix": "ablation: radix sort only",
             "abl_dbdaa_nosort": "ablation: no sort", "abl_wq_arrival": "ablation: wait queues only",
             "abl_wq_eager": "ablation: eager wake", "abl_wq_simplecheck": "ablation: simple check"}
MARKERS = {"classic_ff": "o", "dbdaa": "s", "dbdaa_wq": "D"}


def style():
    plt.rcParams.update({
        "font.family": "DejaVu Sans", "font.size": 9, "axes.titlesize": 10, "axes.titleweight": "bold",
        "axes.edgecolor": GRID, "axes.labelcolor": TEXT2, "xtick.color": TEXT2, "ytick.color": TEXT2,
        "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8, "grid.linestyle": "-",
        "axes.spines.top": False, "axes.spines.right": False, "figure.facecolor": SURFACE,
        "axes.facecolor": SURFACE, "legend.frameon": False, "savefig.dpi": 200, "savefig.bbox": "tight",
        "text.color": TEXT,
    })


SHORT = {"classic_ff": "Classic", "dbdaa": "DBDAA", "dbdaa_wq": "DBDAA-WQ"}


def line(ax, x, y, key, label=None, lw=2, ms=4.5, z=3, end_label=True, dy=0):
    """Plot one series; its end label is placed later by end_labels(ax)."""
    c = ALG_COLOR.get(key, TEXT2)
    ax.plot(x, y, color=c, lw=lw, solid_capstyle="round", solid_joinstyle="round", marker=MARKERS.get(key, "o"),
            ms=ms, mfc=c, mec=SURFACE, mew=1.5, zorder=z, label=label or ALG_LABEL.get(key, key))
    if end_label:
        ax.__dict__.setdefault("_endlabels", []).append((SHORT.get(key, label or key), x[-1], y[-1]))


def end_labels(ax, min_gap_pt=10):
    """Place end labels in the vertical order of the line ends, nudged apart so they never collide."""
    items = ax.__dict__.get("_endlabels", [])
    if not items:
        return
    fig = ax.figure
    fig.canvas.draw()
    to_disp = ax.transData.transform
    pts = sorted(((to_disp((x, y))[1], lab, x, y) for lab, x, y in items))  # bottom -> top in pixels
    px_per_pt = fig.dpi / 72.0
    gap = min_gap_pt * px_per_pt
    placed = []
    for ydisp, lab, x, y in pts:
        yy = ydisp if not placed else max(ydisp, placed[-1] + gap)
        placed.append(yy)
    for (ydisp, lab, x, y), yy in zip(pts, placed):
        ax.annotate(lab, (x, y), xytext=(6, (yy - ydisp) / px_per_pt), textcoords="offset points", va="center",
                    fontsize=7.5, color=TEXT, annotation_clip=False)


def save(fig, path, note=None):
    if note:
        fig.text(0.01, -0.02, note, fontsize=7, color=TEXT2, ha="left", va="top")
    fig.savefig(path)
    plt.close(fig)
    print("wrote", path)
