"""Build web/index.html: compile src/wasm_api.c to WebAssembly (the same
dl_core.c the benchmarks use), embed it as base64 together with the Phase 5
results (web/results_data.json, written by analysis/charts_phase5.py) and the
Phase 6 findings. Run from the project root: python -P web/build_web.py"""
import base64, json, subprocess, sys

subprocess.run([sys.executable, "-m", "ziglang", "cc", "-target", "wasm32-freestanding", "-O2", "-nostdlib",
                "-Wl,--no-entry", "-Wno-unused-function", "-o", "web/dl_core.wasm", "src/wasm_api.c"], check=True)
wasm = open("web/dl_core.wasm", "rb").read()
data = json.load(open("web/results_data.json"))

data["lede"] = ("Native benchmark, d = 5, mean of 5 instances per point. DBDAA-WQ matches DBDAA exactly on the "
                "paper's data and is faster than DBDAA in every regime from n = 25. Classic Banker's stays fastest "
                "when contention is loose.")
data["kfig"] = [["114.7×", "faster than DBDAA under tight contention (n = 6,400)"],
                ["527.6×", "faster than DBDAA on the adversarial chain (n = 6,400)"],
                ["2.6–3.3×", "faster than DBDAA from loose to high contention (n = 6,400)"],
                ["10 / 38 / 84", "decision comparisons on the paper's datasets, identical to DBDAA"]]
data["f1"] = [
    ["O(n²d) time from rescanning all unfinished processes",
     "Paper p.2. Measured: 4.47 M comparisons at n = 3,200, c = 1, about 4× per doubling of n",
     "Sorted ready queue and a paired Max_Need/Min_A check. Held up only partly: 5–10× fewer comparisons at c ≤ 0.75, about 1.1× at c = 1, 10× more on the adversarial chain"],
    ["No information when the state is unsafe", "Paper p.2. Measured: Classic only says “unsafe”",
     "Separate Safe, Primary_Unsafe and Unsafe sequences. Partly: it lists deferred processes but never declares an unsafe state (F5)"],
    ["Static set of processes", "Paper p.2",
     "Processes join the ready queue in real time. Not evaluated by the paper: every arrival time is 0"],
    ["Unsuited to time-sensitive use", "Paper p.2",
     "Cycle timer with partial results. Not evaluated by the paper: no wall-clock times are reported"]]
data["f2"] = [
    ["F1 Table 8 compares unequal work: DBDAA's first cycle against Classic's complete run",
     "10/36/70 reproduced only by counting cycle 1; complete runs need 10/38/84",
     "Method: every count covers a complete run", "Like-for-like comparisons throughout"],
    ["F2 The algorithms are counted differently (short-circuit vs full scan with restart)",
     "85/100/125 reproduced only with restart + full scan; equal counting gives 60/58/85",
     "Method: the realistic textbook loop is the baseline; both conventions reported", "Fair baseline"],
    ["F3 The comparison metric hides the real work (Max_Need/Min_A scans, sorting)",
     "DBDAA slower than Classic in wall-clock time in all 45 tested cells (1.3–11.2×); the sort is 81–91% of its extra time",
     "The same ready-queue order, built by a linear-time radix sort",
     "Loose regime, n = 3,200: 493.8 → 159.4 µs (3.1× faster)"],
    ["F4 The worst-case bound covers one cycle only; the real worst case is n cycles",
     "Adversarial chain: n cycles, n(n+1)/2 checks, 25.6 M comparisons at n = 3,200",
     "Repeat failures wait in a min-heap on their blocking resource; at most n(d+2) checks",
     "527.6× faster and 999.9× fewer comparisons (adversarial, n = 6,400); 114.7× faster under tight contention"],
    ["F5 Never reports UNSAFE: deferred processes are retried forever",
     "Paper-literal DBDAA did 1,000,104 comparisons in 100,000 cycles on an unsafe state without stopping",
     "A cycle that wakes nobody proves UNSAFE; blocked processes reported with resource and shortfall",
     "Correct on all 15,231 unsafe test states; 2.9× faster than DBDAA with an exit added (n = 3,200)"],
    ["F7 Narrow evaluation: one size, three hand-made datasets, no timing", "Paper p.8, Tables 2–4 and 8",
     "Generators with a contention knob, n up to 6,400, d up to 64, medians, three repeats",
     "Spread across independent runs below 1%"]]
data["lim"] = [
    "Loose contention: Classic Banker's is still the fastest. DBDAA-WQ runs at 0.34× its speed at n = 3,200.",
    "n = 10: no gain over DBDAA (0.96–1.01×); Classic is 3–9× faster than both.",
    "Small tight chains: 23% more decision comparisons than DBDAA at n = 25, though still 1.12× faster in time.",
    "Many resource types: DBDAA's paired check is kept, so cost grows as O(d²); at d = 64 both DBDAA variants are about 113–122× slower than Classic.",
    "Dynamic arrivals during a check are not evaluated here, nor in the paper."]

html = open("web/template.html", encoding="utf-8").read()
assert '"/*WASM_B64*/"' in html and "/*RESULTS_JSON*/" in html
html = html.replace('"/*WASM_B64*/"', json.dumps(base64.b64encode(wasm).decode()))
html = html.replace("/*RESULTS_JSON*/", json.dumps(data, ensure_ascii=False, separators=(",", ":")))
open("web/index.html", "w", encoding="utf-8").write(html)
print(f"web/index.html written: {len(html) / 1024:.0f} KB (wasm {len(wasm) / 1024:.0f} KB)")
