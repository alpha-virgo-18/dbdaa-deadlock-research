/*
 * make_report.js - builds report/Project_Report_DBDAA-WQ.docx
 * Format follows the course's sample report (A4, 1" margins, Times New Roman 12 pt,
 * 1.5-line justified body, navy numbered headings, "Table N." captions above tables,
 * "Figure N." captions below figures, grey-bordered 10 pt tables, right-aligned italic
 * header, "Page N" footer, APA references with hanging indent).
 * Every number in this file comes from docs/01..06 and results/ in this repository.
 * usage: NODE_PATH=<dir with docx> node report/make_report.js
 */
const fs = require("fs");
const path = require("path");
const D = require("docx");
const {Document, Packer, Paragraph, TextRun, ImageRun, Table, TableRow, TableCell, WidthType, BorderStyle,
       AlignmentType, HeadingLevel, Header, Footer, PageNumber, TableOfContents, LevelFormat, ShadingType,
       VerticalAlign, PageBreak} = D;

const ROOT = path.resolve(__dirname, "..");
const R = p => path.join(ROOT, p);
const NAVY = "1F3864";

/* ------------------------------------------------------------------ */
/* content model: blocks are built first, numbered, then rendered      */
/* ------------------------------------------------------------------ */
const B = [];
const h1 = t => B.push({k: "h1", t});
const h2 = t => B.push({k: "h2", t});
const h3 = t => B.push({k: "h3", t});
const p = t => B.push({k: "p", t});
const ul = items => items.forEach(t => B.push({k: "li", t}));
const code = lines => B.push({k: "code", lines});
const fig = (key, file, cap, w = 600) => B.push({k: "fig", key, file, cap, w});
const tab = (key, cap, head, rows, widths) => B.push({k: "tab", key, cap, head, rows, widths});
const ref = t => B.push({k: "ref", t});
const br = () => B.push({k: "br"});

/* ============================== CONTENT ============================== */
h1("1. Abstract");
p("Deadlock avoidance in an operating system depends on a safety check: before granting a request, the system confirms that some order exists in which every process can still finish. The classical Banker's algorithm performs this check in O(n²d) time for n processes and d resource types. Zohora, Farhin and Kaiser (2024) proposed DBDAA, which sorts the ready queue by each process's largest remaining need and compares resources in pairs, and reported that it needs far fewer comparisons than the Banker's algorithm. This project re-implemented both algorithms, reproduced every number in the paper's comparison table exactly, and then tested the claims on generated workloads with up to 6,400 processes. The reproduction showed that the paper's table compares DBDAA's first cycle with the Banker's algorithm's complete run. On a fair, measured basis, DBDAA was slower than the Banker's algorithm in wall-clock time in all 45 tested configurations (1.3–11.2×). It also needed n cycles on an adversarial input, and as published it never reports an unsafe state. Profiling located the cause in DBDAA's queue discipline: the comparison sort of the ready queue takes 62–79% of its time under loose contention, and blind re-checks take 88–99% under tight contention. We propose DBDAA-WQ, which builds the same queue with a linear-time radix sort and makes processes that fail repeatedly wait on the resource they lack. DBDAA-WQ is identical to DBDAA on the paper's datasets, provably performs at most n(d+2) checks, and reports unsafe states with diagnostics. At n = 6,400 it is 2.6–3.3× faster than DBDAA under loose to high contention, 114.7× faster under tight contention and 527.6× faster on the adversarial input. The classical Banker's algorithm remains the fastest when contention is loose.");
p("**Keywords:** deadlock avoidance, Banker's algorithm, DBDAA, safety algorithm, operating systems, complexity, benchmarking, reproducibility");

h1("2. Introduction");
h2("2.1 Background and motivation");
p("A deadlock occurs when a set of processes wait forever for resources held by one another. It requires mutual exclusion, hold and wait, no preemption and circular wait to hold at the same time (Coffman et al., 1971). Deadlock avoidance keeps the system in a safe state: one from which some ordering of the processes lets each obtain its remaining need, finish and release what it holds. The Banker's algorithm checks this by repeatedly scanning the unfinished processes for one whose Need fits in the Available vector (Silberschatz et al., 2002). Because the check runs whenever a request is evaluated, its cost directly limits how many processes and resource types a system can manage.");
p("DBDAA (Zohora et al., 2024) is a recent, openly published attempt to make this check cheaper. Its paper claims an O(n) best case and O(nd) average and worst cases, against O(n²d) for the Banker's algorithm. It supports the claim with comparison counts on three hand-built datasets of ten processes and five resource types. The claims are attractive, but they rest on one system size and on counted comparisons rather than measured time. That makes the paper a good candidate for an evidence-based evaluation and improvement.");
h2("2.2 Problem statement");
p("The project answers two questions with measured evidence rather than assumptions. First, what concrete flaws exist in the classical Banker's algorithm and in the published DBDAA algorithm, and does DBDAA actually fix the flaws of the classical algorithm that it targets? Second, can DBDAA be improved, and if so, what does the improvement gain, by how much and in which regime? Every claim in this report is backed either by a citation or by a number produced by the code in the project repository.");
h2("2.3 Objectives");
ul(["Implement the classical Banker's safety algorithm and DBDAA faithfully, and reproduce the paper's published results exactly.",
    "Build a workload generator with a tunable contention level, plus adversarial and unsafe inputs, so that the algorithms are tested beyond the paper's single system size.",
    "Measure wall-clock time correctly (no allocation or I/O in timed regions, repeated and interleaved batches, medians) alongside comparison counts.",
    "Profile DBDAA to find the real cost centres, and design one scoped improvement that targets the measured bottleneck.",
    "Benchmark all three algorithms on the same inputs and verify correctness against the classical algorithm as ground truth.",
    "Provide an interactive demonstration that runs exactly the benchmarked code."]);
h2("2.4 Scope and assumptions");
p("The study concerns the safety check itself: given Need, Allocation and Available, decide whether the state is safe and produce a safe sequence. Request granting, process arrival over time and the paper's cycle timer are outside the measured scope, as they were in the paper's own evaluation, where every arrival time was zero (Zohora et al., 2024, p. 8). All timings were taken on one Windows 11 x86-64 machine with a single thread pinned to one core. Absolute times are therefore machine-specific, and the conclusions rely on ratios measured within the same run. Synthetic workloads model contention through dependency structure. They are not traces from a real system.");
h2("2.5 Contributions and organization of the report");
p("The contributions are as follows:");
ul(["An exact reproduction of the paper's Table 8 that identifies its unstated counting conventions.",
    "A contention benchmark that confirms and quantifies when each algorithm is fast or slow.",
    "A profile that locates DBDAA's real bottleneck.",
    "DBDAA-WQ, an improvement with a proven bound on the number of checks, verified on 50,000 random states.",
    "A three-way benchmark with repeatability checks.",
    "A web application that runs the same C code compiled to WebAssembly."]);
p("Section 3 reviews deadlock avoidance, the two existing algorithms and related work. Section 4 describes the methodology. Section 5 presents the experiments, Section 6 the two analysis sections, Section 7 the conclusion and Section 8 the references.");

h1("3. Background and Related Work");
h2("3.1 Deadlock and safe states");
p("The four necessary conditions for deadlock were set out by Coffman et al. (1971), and graph models of resource allocation were developed by Holt (1972) as a basis for detection and prevention algorithms. Avoidance differs from prevention: it allows all four conditions but refuses any allocation that would leave the system in an unsafe state. The safety check therefore sits on the critical path of every request.");
h2("3.2 The classical Banker's safety algorithm");
p("Each process i declares a maximum demand. The system keeps Allocation[i][j], Need[i][j] = Maximum[i][j] − Allocation[i][j] and Available[j]. The safety algorithm (Silberschatz et al., 2002) is:");
code(["Work = Available; Finish[i] = false for all i",
      "repeat",
      "    find i with Finish[i] = false and Need[i][j] <= Work[j] for every j",
      "    if found: Work += Allocation[i]; Finish[i] = true; append i to the safe sequence",
      "until no such i exists",
      "SAFE if Finish[i] = true for every i, otherwise UNSAFE"]);
p("In the worst case every pass completes only one process. That gives n passes over up to n processes, each tested on d resources: O(n²d). The paper lists the Banker's algorithm's limitations as O(n²d) average and worst-case time, a static set of processes, no information when the state is unsafe, and poor suitability for real-time use (Zohora et al., 2024, p. 2).");
h2("3.3 DBDAA");
p("DBDAA (Zohora et al., 2024, Algorithm 1) computes Max_Need = max over j of Need[i][j] for every process and sorts the ready queue ascending by Max_Need (the SRQ). The check of a process then works on pairs of resources. If the largest unmarked need is at most the smallest unmarked availability, the process is safe in one comparison. Otherwise both locations are tested, marked and the loop repeats, with a final test when d is odd. A process that fails is moved to the Primary_Unsafe_Sequence and re-inserted into the SRQ after a cycle of m time units. The paper claims O(n) best case, O(n(3d+2)/4) average and O(n(d+d/2)) worst case (Zohora et al., 2024, Table 9).");
code(["for each process i:  Max_Need[i] = max_j Need[i][j];   SRQ = sort ascending by Max_Need",
      "while SRQ not empty:                       # one cycle",
      "    pop P_i;  k = 1;  unmark all resources",
      "    while k <= floor(d/2):",
      "        Max_Need = max unmarked Need[i][j] (at L1);  Min_A = min unmarked Available[j] (at L2)",
      "        if Max_Need <= Min_A: P_i is safe -> release, append to Safe_Sequence",
      "        if Need[i][L1] > Available[L1] or Need[i][L2] > Available[L2]:",
      "            append P_i to Primary_Unsafe_Sequence (retried next cycle)",
      "        mark L1, L2;  k = k + 1",
      "    if one resource L3 is still unmarked: test Need[i][L3] <= Available[L3]",
      "after each cycle: move Primary_Unsafe_Sequence back into the SRQ   # no exit rule"]);
h2("3.4 Related work");
p("The DBDAA paper reviews several modifications of the Banker's algorithm. Table {T:rel} summarises the works this project relies on and how each relates to the study.");
tab("rel", "Related work and its relation to this project.",
    ["Source", "Focus", "Relation to this project"],
    [["Coffman et al. (1971)", "Necessary conditions for deadlock", "Definitions used in Section 3.1"],
     ["Holt (1972)", "Graph model of deadlock for detection and prevention algorithms", "Background on avoiding repeated full rescans"],
     ["Silberschatz et al. (2002)", "Textbook Banker's safety algorithm", "Tier 1 baseline (Section 3.2)"],
     ["Begum et al. (2020)", "Sorting-based safety detection; reported as wrong on some inputs (Zohora et al., 2024)", "Predecessor of DBDAA's sorted queue"],
     ["Bondarenko & Azeez (2021); Song et al. (2021)", "Banker's variants for cloud allocation and dynamic release", "Compared in the paper's Table 8 with the same counts as the Banker's algorithm"],
     ["Zohora et al. (2024)", "DBDAA: sorted ready queue, paired checks, Primary_Unsafe_Sequence", "Tier 2: reproduced, evaluated and improved here"],
     ["Cormen et al. (2022)", "Radix sort and binary heaps", "Data structures used by DBDAA-WQ"]],
    [2600, 3300, 3126]);

h1("4. Methodology");
h2("4.1 Research approach");
p("The work followed eight phases, each finished and verified before the next began:");
ul(["(1) reproduce the paper exactly;",
    "(2) build a contention benchmark;",
    "(3) profile DBDAA;",
    "(4) design one improvement chosen by the profile;",
    "(5) run a three-way benchmark;",
    "(6) write the analysis;",
    "(7) build the demonstration;",
    "(8) package the results."]);
p("The improvement was chosen only after profiling (Section 5.4) and was compared against several alternative designs (Section 5.5). Each finished phase was committed to a private Git repository together with its raw results.");
h2("4.2 System architecture");
p("All algorithms exist once, in a freestanding C file (src/dl_core.c) that performs no allocation and no I/O; the caller provides a workspace. The same source is compiled with operation counters, without them for timing, with an event trace for the demonstration's step-through, and to WebAssembly (Figure {F:arch}). Counts and times therefore always describe the same code, and the demonstration runs exactly what was benchmarked.");
fig("arch", "results/fig_architecture.png", "Architecture of the study: one shared C core compiled into four builds.");
h2("4.3 Implementation conventions");
p("A state consists of Need, Allocation and Available, stored row-major. Two comparison metrics are reported throughout:");
ul(["**Decision comparisons:** need-versus-available tests that decide safety. This is the metric the paper counts.",
    "**All comparisons:** decision comparisons plus the comparisons the paper does not count: Max_Need and Min_A scans, sort comparisons, heap comparisons and radix-sort key operations."]);
p("The faithful DBDAA builds its SRQ with a stable merge sort, the fairest choice. Because the published algorithm has no rule for stopping when a cycle makes no progress, our DBDAA implementation adds one so that it can report an unsafe state. This is a documented deviation; the literal behaviour is measured separately in Section 5.3.");
h2("4.4 Algorithms");
p("Table {T:algs} lists the algorithms compared. The two existing algorithms were described in Section 3. The improvement, DBDAA-WQ, is described below.");
tab("algs", "Algorithms implemented in the shared core.",
    ["Tier", "Algorithm", "Implementation"],
    [["1", "Classic Banker's", "Textbook loop; stops testing a process at its first failing resource"],
     ["1 (paper counting)", "Classic, restart variant", "Restarts the scan at P1 after every grant and tests all d resources; used only to reproduce the paper's counts"],
     ["2", "DBDAA", "Algorithm 1 check, stable merge-sort SRQ, cycles, plus our no-progress exit"],
     ["3", "DBDAA-WQ (ours)", "DBDAA's check and SRQ order; linear-time SRQ; resource-indexed Primary_Unsafe_Sequence"],
     ["ablations", "five variants", "radix sort only, no sort, wait queues without SRQ, eager wake, simple check"]],
    [1700, 2600, 4726]);
h3("DBDAA-WQ: the improvement");
p("DBDAA-WQ changes one component of DBDAA: its queue discipline, meaning how processes are ordered and how deferred processes are retried. The per-process check (Algorithm 1, lines 13–41) and the SRQ order are kept unchanged.");
ul(["**Linear-time SRQ.** The same stable ascending order by Max_Need is produced by an LSD radix sort (base 256) in O(n) key operations instead of a comparison sort (Cormen et al., 2022).",
    "**Resource-indexed Primary_Unsafe_Sequence.** A process's first failure is retried in the next cycle, exactly as in DBDAA. A process that fails again keeps the resource L on which DBDAA's check failed, which the check already computes as L1, L2 or L3. At the end of the cycle it is re-queued only if Need[i][L] ≤ Available[L]. Otherwise it waits in a min-heap for resource L, keyed by Need[i][L]. At each later cycle end, only heap entries whose threshold is met are re-queued.",
    "**Explicit verdict.** A cycle end that re-queues nobody proves that every remaining process has Need > Available on its waiting resource. The state is reported UNSAFE, together with each blocked process, its resource and the shortfall."]);
code(["Q = processes sorted ascending by Max_Need            # radix sort, same order as DBDAA",
      "while Q not empty:",
      "    NQ = [];  D = []",
      "    for i in Q:",
      "        L = DBDAA_check(i)                         # unchanged Algorithm 1 check",
      "        if L == OK: release Allocation[i]; append i to Safe_Sequence",
      "        elif first failure of i: append i to NQ    # DBDAA's own retry",
      "        else: append (i, L) to D                   # repeated failure",
      "    for (i, L) in D: if Need[i][L] <= Available[L] then NQ += i else push i into heap H[L]",
      "    for each resource j: while top(H[j]) <= Available[j]: NQ += pop(H[j])",
      "    Q = NQ",
      "SAFE if every process is in Safe_Sequence, else UNSAFE with the heap contents as diagnostics"]);
p("**Bound.** Available never decreases, so once Need[i][L] ≤ Available[L] holds, process i never fails on L again. Every failure after the first is followed by a re-queue on a resource that then stays satisfied, so a process fails at most d + 1 times. That gives at most n(d+2) checks in total, against n(n+1)/2 for DBDAA on the adversarial input (Section 5.3). The total cost is O(n·d·(c + log n)), where c is the cost of one DBDAA check.");
h2("4.5 Workload generators");
p("Table {T:gen} lists the generators. All use a reproducible splitmix64 random number generator; the C rand() function is avoided because it is 15-bit on Windows.");
tab("gen", "Workload generators.",
    ["Generator", "Construction", "Purpose"],
    [["Generous", "The earlier session's generator: Available = 8n + 20, so every process fits immediately", "Reproduce Finding A (best case only)"],
     ["Dependency contention, knob c", "A hidden random safe order π. The process at position k of π needs at most what the first ⌊c·k⌋ processes of π release, and more than ⌊c·k⌋−1 of them release in one binding resource. Safe by construction, with Maximum ≤ Total", "Main sweep, from loose (c = 0) to a strict chain (c = 1)"],
     ["Adversarial chain", "A scarce resource forms a strict chain, while Max_Need decreases along the only feasible order", "Worst case for DBDAA's sort (flaw F4)"],
     ["Unsafe", "A dependency instance in which the last s processes of π block one another, with Maximum ≤ Total", "Unsafe-state behaviour (flaw F5)"]],
    [2000, 4800, 2226]);
h2("4.6 Metrics and timing method");
p("Wall-clock time uses QueryPerformanceCounter, with the thread pinned to one core at high priority. For each algorithm and instance, the repetition count is calibrated so that one batch lasts at least 2 ms. Eleven batches are then run with the algorithm order rotated every batch, which removes order and cache bias, and the median time per call is reported, with quartiles kept in the CSV files. Inputs are prepared before timing starts, and no allocation or output happens in a timed region. This corrects two problems found in the earlier session's code: a printf inside the timed region of dbdaa.c, and single-shot timing that included malloc and free.");
h2("4.7 Profiling method");
p("Two complementary methods were used:");
ul(["**Section timers on the original code.** Serialized RDTSC timers were placed around each cost centre of the original implementation: allocation, computation, sort, per-process check, release, queue rebuild and free. The measured cost of an empty timer pair (about 22 ns) was subtracted per timed region.",
    "**Stage timing of the fair implementation.** Each stage of the shared-core DBDAA was timed separately: Max_Need, sort, and the cycle loop with and without the paired argmax/argmin check, where the replacement check makes identical decisions. The stages were checked for additivity against the measured total."]);
h2("4.8 Verification strategy");
p("The classical algorithm serves as ground truth. Because greedy completion is correct for the safety problem, any correct algorithm must reach the same verdict and finish the same set of processes. Verification is differential:");
ul(["Random safe and unsafe states are generated.",
    "Every algorithm's verdict is compared with the classical algorithm's.",
    "Every produced sequence is re-validated independently.",
    "For DBDAA-WQ, the reported blocked set is checked against the processes the classical algorithm cannot finish, and each blocked process is checked to really lack its reported resource.",
    "The counted and timed builds are checked to produce identical sequences.",
    "The phase-5 benchmark aborts if any instance disagrees."]);
h2("4.9 Demonstration application");
p("A single-page web application, the Deadlock avoidance lab, loads the WebAssembly build of the shared core and runs the three safety checks side by side. It works on the paper's datasets, on generated workloads (n up to 6,400) and on states the user edits. It shows verdicts, safe sequences, comparison counts, checks, cycles and browser time, together with diagnostics for unsafe states, a step-by-step event playback, and interactive charts of the native benchmark results.");
h2("4.10 Tools and technologies");
p("The tools used were:");
ul(["C11, compiled with the Zig toolchain (zig cc 0.17.1, clang-based) at -O2 for Windows x86-64 and for wasm32-freestanding;",
    "Python 3.14 with matplotlib for charts and PyMuPDF for reading the paper;",
    "Windows PowerShell and the Win32 PrintWindow API for genuine console screenshots;",
    "Microsoft Edge (headless) for screenshots of the demonstration;",
    "Git and GitHub, in a private repository with one commit per phase;",
    "docx (npm) and Microsoft Word for this report."]);

h1("5. Experiments and Results");
h2("5.1 Experimental setup");
p("All experiments ran on Windows 11 (x86-64) with the binaries built in Figure {F:build}. Unless stated otherwise, the setup was:");
ul(["d = 5 resource types, as in the paper;",
    "each point is the mean over 5 random instances, each timed as a median of 11 interleaved batches;",
    "each instance is validated before it is timed."]);
p("Raw console output, CSV files and charts for every phase are stored under results/ in the repository.");
fig("build", "report/assets/screens/s1_build.png", "Genuine console capture: all phase programs and the WebAssembly core compile without errors.");
h2("5.2 Experiment 1: reproducing the paper's results");
p("The original code reproduced the earlier session's counts (Classic 85/90/170 with full scan; DBDAA 10/40/84). These did not all match the paper. Contrary to the earlier summary, the Classic safe sequences for Tables 2 and 3 also differed from those printed in the paper. Two hypotheses about the paper's unstated conventions were tested (Table {T:repro}, Figure {F:p1}):");
ul(["**H1.** The paper's Classic column uses the variant that restarts the scan at P1 after every grant and tests all d resources.",
    "**H2.** The paper's Table 8 counts only DBDAA's first cycle, with short-circuit counting of the 'or' test in line 24."]);
p("Both hypotheses were confirmed: all six counts and all printed sequences match exactly.");
tab("repro", "Reproduction of the paper's Table 8 (decision comparisons).",
    ["Dataset", "Paper Classic", "Ours (restart + full scan)", "Paper DBDAA", "Ours, cycle 1", "DBDAA complete run"],
    [["Best (Table 2)", "85", "85, sequence exact", "10", "10", "10"],
     ["Average (Table 3)", "100", "100, sequence exact", "36", "36", "38"],
     ["Worst (Table 4)", "125", "125, sequence exact", "70", "70", "84"]],
    [1700, 1250, 1900, 1250, 1250, 1676]);
p("The consequence is that Table 8 of the paper compares DBDAA's first cycle, which places only 8 of 10 processes in the average and worst cases, with the Banker's algorithm's complete run. A complete DBDAA run needs 38 and 84 comparisons, not 36 and 70. With equal short-circuit counting, the Banker's textbook loop needs 60, 58 and 85, so on the worst-case dataset DBDAA (84) is no better.");
fig("p1", "report/assets/screens/s2_phase1_reconcile.png", "Genuine console capture of the reproduction program confirming H1 and H2.");
h2("5.3 Experiment 2: contention benchmark of the existing algorithms");
p("**Correctness check.** On 20,000 random states (7,076 unsafe), the Classic and DBDAA verdicts always agreed and every sequence was valid.");
p("**Finding A reproduced.** With the earlier generator, Classic needs exactly 5n decision comparisons and DBDAA exactly n at every size. That is the best case only. Counting all comparisons, DBDAA needs about 22.6n against Classic's 5n.");
p("**Contention sweep.** The sweep (Figure {F:p2time}, Table {T:p2}) shows two things:");
ul(["**Classic.** Its O(n²d) behaviour appears under tight contention, where comparisons grow about four-fold per doubling of n.",
    "**DBDAA.** It saves 5–10× in decision comparisons up to c = 0.75, but that saving shrinks to 1.1× at c = 1. **In wall-clock time DBDAA is slower than Classic in all 45 configurations, by 1.3–11.2×.**"]);
fig("p2time", "results/phase2/charts/p2_time_vs_n.png", "Phase 2: wall-clock time per safety check of Classic and DBDAA at four contention levels.");
tab("p2", "Phase 2: Classic vs DBDAA (d = 5, mean of 5 instances).",
    ["c", "n", "Classic cmp", "DBDAA cmp", "DBDAA all cmp", "Classic µs", "DBDAA µs", "DBDAA / Classic"],
    [["0", "3,200", "16,000", "3,200", "74,127", "44.1", "492.0", "11.2×"],
     ["0.5", "3,200", "30,926", "3,225", "75,643", "178.1", "500.8", "2.8×"],
     ["0.75", "3,200", "52,048", "5,800", "88,432", "362.9", "541.0", "1.5×"],
     ["1", "1,600", "1,124,661", "1,009,044", "5,058,620", "10,436.8", "16,153.2", "1.6×"],
     ["1", "3,200", "4,469,115", "4,049,780", "20,277,292", "49,637.3", "64,650.2", "1.3×"]],
    [600, 900, 1300, 1300, 1400, 1150, 1150, 1226]);
p("**Adversarial chain** (Figure {F:p2adv}). On this input, DBDAA needs exactly n cycles and n(n+1)/2 checks: 25,576,024 decision comparisons at n = 3,200, against 2,598,298 for Classic. It is 6–10× slower than Classic, so the paper's O(n(d+d/2)) worst-case bound does not hold.");
fig("p2adv", "results/phase2/charts/p2_adversarial.png", "Phase 2: checks and time on the adversarial chain; DBDAA follows n(n+1)/2.");
p("**Unsafe state** (Figure {F:p2uns}). The state has n = 100 processes, 5 of them blocking one another, with Maximum ≤ Total.");
ul(["**Classic** reports UNSAFE after 781 comparisons.",
    "**DBDAA with our exit** reports UNSAFE after 124.",
    "**The paper-literal DBDAA** never reports UNSAFE. Under cycle caps of 10 to 100,000 cycles it performed 204 to 1,000,104 comparisons, with the 5 processes still waiting."]);
fig("p2uns", "results/phase2/charts/p2_unsafe_f5.png", "Phase 2: the paper-literal DBDAA has no unsafe verdict; its work grows without bound.", 470);
h2("5.4 Experiment 3: profiling DBDAA");
p("**Original code.** Table {T:p3a} and Figure {F:p3a} show where the original implementation spends its time. The SRQ sort explains 81% of DBDAA's extra time over Classic at n = 400 and 91% at n = 1,600. Per-process allocation costs the same in both algorithms, so it is an artifact of the earlier implementation, not of DBDAA. The earlier conclusion that the sort was not the cause, drawn from replacing insertion sort with qsort, does not hold. Any comparison sort over n processes costs more than a linear O(n·d) pass when d = 5.");
tab("p3a", "Phase 3: section times of the original code (µs, median of 201 runs).",
    ["n", "Algorithm", "Allocator", "Compute", "SRQ sort", "Check", "Release + queue", "Sum"],
    [["400", "DBDAA", "48.9", "14.8", "43.8", "9.3", "6.4", "123.4"],
     ["400", "Classic", "47.7", "9.9", "0", "5.8", "5.9", "69.3"],
     ["1,600", "DBDAA", "243.3", "63.4", "631.4", "46.2", "35.1", "1,019.4"],
     ["1,600", "Classic", "234.2", "40.6", "0", "22.8", "24.6", "322.2"]],
    [800, 1200, 1100, 1100, 1100, 1000, 1500, 1226]);
fig("p3a", "results/phase3/charts/p3_original_sections.png", "Phase 3: cost centres of the original implementations.");
p("**Fair implementation.** In the shared-core DBDAA (Figure {F:p3b}), the stage times add up to within 0.4–3.7% of the measured total. The breakdown is:");
ul(["**Loose and moderate contention:** the SRQ sort takes 62–79% of DBDAA's time.",
    "**Tight contention:** the cycle loop of blind re-checks takes 88–99%, of which the paired argmax/argmin check is 51–67%.",
    "**Many resource types** (Figure {F:p3d}): DBDAA's comparisons per check grow as O(d²), and at d = 64 it is 85.5× slower than Classic."]);
p("Both bottlenecks therefore lie in DBDAA's queue discipline.");
fig("p3b", "results/phase3/charts/p3_core_stage_shares.png", "Phase 3: share of DBDAA's time by stage (fair implementation).");
fig("p3d", "results/phase3/charts/p3_dsweep.png", "Phase 3: per-check cost of DBDAA grows quadratically with d.");
h2("5.5 Experiment 4: designing DBDAA-WQ");
p("Four versions of DBDAA-WQ were built. Each change was driven by a measurement (Table {T:log}). Five alternatives were then measured on every regime (Figure {F:p4}) before one was chosen.");
tab("log", "Phase 4: design iterations of DBDAA-WQ.",
    ["Version", "Rule", "Measurement", "Outcome"],
    [["v1 eager", "Wait queues tested after every release", "c = 0.75, n = 3,200: 449 µs vs 196 µs for radix sort alone", "Kept as ablation"],
     ["v2 cycle wake", "Queues tested only at cycle ends", "No deferrals: identical operation counts but 188 vs 135 µs (code overhead)", "Replaced"],
     ["v3 lazy heap", "Branch-free release; one-comparison test before any heap push", "Overhead removed; one cascade case still 567 vs 260 µs", "Replaced"],
     ["v4 second chance (final)", "First failure retried as in DBDAA; repeat failures wait on their resource", "Cascade case 259 vs 273 µs; paper datasets identical to DBDAA", "Chosen"]],
    [1700, 2700, 3300, 1326]);
fig("p4", "results/phase4/charts/p4_selection.png", "Phase 4: every candidate design on every regime (n = 3,200).");
p("**What the ablations show:**");
ul(["**Fixing only the sort** helps until c = 0.75 but fails on tight and adversarial inputs (63 ms and 246 ms).",
    "**Dropping the SRQ order** costs 3.5–5.6× under moderate and high contention, so DBDAA's ordering heuristic is kept.",
    "**DBDAA-WQ** is the fastest DBDAA-derived variant under moderate and high contention, and within 10% of the fastest under tight and adversarial inputs."]);
h2("5.6 Experiment 5: three-way benchmark");
p("**Paper's datasets.** DBDAA-WQ produces DBDAA's exact safe sequences and decision comparisons (Table {T:p5p}). The time differences are within noise.");
tab("p5p", "Phase 5: the paper's datasets (n = 10, d = 5).",
    ["Dataset", "Algorithm", "Decision cmp", "All cmp", "µs"],
    [["Best", "Classic / DBDAA / DBDAA-WQ", "60 / 10 / 10", "60 / 150 / 160", "0.348 / 1.112 / 1.162"],
     ["Average", "Classic / DBDAA / DBDAA-WQ", "58 / 38 / 38", "58 / 230 / 236", "0.245 / 0.941 / 0.906"],
     ["Worst", "Classic / DBDAA / DBDAA-WQ", "85 / 84 / 84", "85 / 292 / 298", "0.341 / 1.066 / 1.056"]],
    [1300, 2700, 1700, 1700, 1626]);
fig("p5p", "report/assets/screens/s4_phase5_paper.png", "Genuine console capture: three-way run on the paper's datasets.");
p("**Contention sweep.** The sweep covers six regimes and n from 10 to 6,400 (Figures {F:p5t} to {F:p5s}, Table {T:p5s}).");
fig("p5t", "results/phase5/charts/p5_time_vs_n.png", "Phase 5: wall-clock time per safety check for the three algorithms.");
fig("p5c", "results/phase5/charts/p5_cmp_vs_n.png", "Phase 5: decision comparisons per safety check for the three algorithms.");
fig("p5s", "results/phase5/charts/p5_speedup.png", "Phase 5: speed-up of DBDAA-WQ over DBDAA and over Classic.");
tab("p5s", "Phase 5: speed-up of DBDAA-WQ over DBDAA (ratio of median times).",
    ["Regime", "n = 10", "100", "400", "1,600", "3,200", "6,400"],
    [["Loose (c = 0)", "0.96×", "1.84×", "2.28×", "2.77×", "3.10×", "3.27×"],
     ["c = 0.25", "1.00×", "1.92×", "2.11×", "2.61×", "2.94×", "3.13×"],
     ["Moderate (c = 0.5)", "1.00×", "1.76×", "2.13×", "2.45×", "2.94×", "2.62×"],
     ["High (c = 0.75)", "0.99×", "1.54×", "1.70×", "2.49×", "2.77×", "3.15×"],
     ["Tight chain (c = 1)", "1.01×", "3.30×", "9.07×", "29.44×", "57.59×", "114.66×"],
     ["Adversarial chain", "1.51×", "12.25×", "37.38×", "138.41×", "271.96×", "527.56×"]],
    [2226, 1100, 1100, 1100, 1150, 1150, 1200]);
p("**Decision comparisons.** For c ≤ 0.75, DBDAA-WQ needs exactly as many decision comparisons as DBDAA. Under tight contention it needs 172× fewer at n = 6,400, and on the adversarial chain 999.9× fewer. The one exception is the tight chain at n = 25, where DBDAA-WQ needs 23% more (269 vs 219) because of its wake tests, while still being 1.12× faster.");
p("**Against Classic.** DBDAA-WQ is faster than Classic from:");
ul(["n ≥ 100 under tight and adversarial inputs (107.8× and 75.1× at n = 6,400);",
    "n ≥ 400 under high contention;",
    "n ≥ 1,600 under moderate contention."]);
p("Under loose contention Classic remains about three times faster.");
p("**Repeatability.** Three independent runs at n = 3,200 gave speed-ups over DBDAA of 3.09–3.11× (loose), 2.96–2.98× (moderate), 2.94–2.97× (high), 57.23–57.48× (tight) and 268.27–269.52× (adversarial). The spread is below 1% (Figure {F:p5r}).");
fig("p5r", "report/assets/screens/s6_phase5_repeat.png", "Genuine console capture of an additional independent repeat run.");
p("**Resource types and unsafe states.** With many resource types (Figure {F:p5d}), DBDAA-WQ stays faster than DBDAA at every d (2.36× at d = 2, 1.08× at d = 64). It inherits the O(d²) paired check, however, so both are 113–122× slower than Classic at d = 64. On unsafe states (Figure {F:p5u}), all three algorithms give the same verdict. Only DBDAA-WQ names the blocked processes with their resource and shortfall, and at n = 3,200 it takes 178.5 µs against 512.1 µs for DBDAA with an exit added.");
fig("p5d", "results/phase5/charts/p5_dsweep.png", "Phase 5: time against the number of resource types (n = 400).");
fig("p5u", "report/assets/screens/s5_phase5_unsafe.png", "Genuine console capture: unsafe states, verdicts and diagnostics.");
h2("5.7 Verification results");
p("The DBDAA-WQ differential test covered 50,000 random states, 15,231 of them unsafe, generated by every generator with n up to 80 and d up to 10. It ran all eight variants (order × check × wake mode) in both the counted and the timed builds. The test recorded **0 failures** (Figure {F:ver}):");
ul(["verdicts identical to Classic;",
    "every sequence valid;",
    "every blocked set exact;",
    "every blocked process really short on its reported resource."]);
p("The largest observed ratio of checks to the bound n(d+2) was 0.993. On all 50,000 states the radix-sorted SRQ gave exactly DBDAA's sequences and counts.");
fig("ver", "report/assets/screens/s3_phase4_verify.png", "Genuine console capture of the DBDAA-WQ verification program.");
h2("5.8 Demonstration application");
p("Figure {F:demo} shows the simulator on the paper's worst-case dataset. The three algorithms produce the same safe sequence, with 85, 84 and 84 decision comparisons, as in the native run. The WebAssembly generators reproduce the native instances exactly: the native unsafe instance with n = 100 gives 829, 133 and 139 comparisons in both. Figure {F:demor} shows the interactive results view.");
fig("demo", "results/screenshots/demo_lab.png", "The Deadlock avoidance lab: three safety checks side by side (rendered by Microsoft Edge).", 560);
fig("demor", "results/screenshots/demo_results.png", "The Deadlock avoidance lab: interactive benchmark results.", 560);

h1("6. Discussion");
p("This section answers the two grading questions directly. Every statement cites the paper or a number from Section 5.");
h2("6.1 Flaws in existing algorithms and how we fixed them");
h3("A. Classic Banker's algorithm to DBDAA");
tab("f1", "Flaws of the classical Banker's algorithm and how DBDAA addresses them.",
    ["Flaw", "Evidence", "DBDAA's remedy", "Did it hold up?"],
    [["O(n²d) time from rescanning unfinished processes", "Paper p. 2; measured 4.47 M comparisons at n = 3,200, c = 1", "Sorted ready queue and paired check", "Partly: 5–10× fewer comparisons for c ≤ 0.75; 1.1× at c = 1; 10× more on the adversarial chain; slower in time in all 45 cells"],
     ["No information when unsafe", "Paper p. 2; Classic reports only 'unsafe'", "Separate safe, primary-unsafe and unsafe sequences", "Partly: lists deferred processes but never declares an unsafe state (F5)"],
     ["Static set of processes", "Paper p. 2", "Processes join the ready queue in real time", "Not evaluated by the paper (all arrival times are 0)"],
     ["Unsuited to time-sensitive use", "Paper p. 2", "Cycle timer and partial results", "Not evaluated by the paper (no wall-clock times reported)"]],
    [2000, 2300, 2000, 2726]);
h3("B. DBDAA to DBDAA-WQ");
tab("f2", "Flaws of DBDAA, the fix and its measured effect.",
    ["Flaw", "Evidence", "Fix", "Measured effect"],
    [["F1 Table 8 compares DBDAA's first cycle with Classic's full run", "Cycle-1 counts 10/36/70 reproduced exactly; complete runs need 10/38/84", "Every count covers a complete run", "Like-for-like comparison"],
     ["F2 Different counting rules for the two algorithms", "85/100/125 only with restart and full scan; equal counting gives 60/58/85", "Realistic textbook baseline; both conventions reported", "Fair baseline"],
     ["F3 The metric hides real work (scans, sorting)", "Slower than Classic in all 45 cells; sort = 81–91% of the extra time", "Same order built by a linear-time radix sort", "Loose, n = 3,200: 493.8 → 159.4 µs"],
     ["F4 Worst-case bound covers one cycle only", "Adversarial: n cycles, n(n+1)/2 checks", "Repeat failures wait on their blocking resource; ≤ n(d+2) checks", "527.6× faster, 999.9× fewer comparisons (n = 6,400)"],
     ["F5 No UNSAFE verdict", "1,000,104 comparisons in 100,000 cycles without stopping", "Cycle that wakes nobody proves UNSAFE; diagnostics", "Correct on 15,231 unsafe states; 2.9× faster than DBDAA with an exit"],
     ["F6 Constants inside big-O", "Paper Table 9", "Bound stated as O(n·d·(c + log n))", "—"],
     ["F7 Narrow evaluation, no timing", "Paper p. 8, Tables 2–4", "Generators, n to 6,400, d to 64, medians, repeats", "Spread below 1%"]],
    [2100, 2400, 2350, 2176]);
p("The evaluation also corrected four conclusions of the earlier work session:");
ul(["The count gaps were explained by F1 and F2, not by tie-breaking.",
    "The sort is the dominant cost, contrary to the earlier conclusion.",
    "The dbdaa.c timings included console output.",
    "The image validation_screenshot.png in the original archive is not a genuine terminal capture, because its text does not match what the programs print. It was not used."]);
h2("6.2 Benefits of our improved algorithm");
ul(["**No regression on the paper's data:** identical safe sequences and decision comparisons (10 / 38 / 84); time within +4.5%, −3.7% and −0.9%.",
    "**2.6–3.3× faster than DBDAA from loose to high contention at n = 6,400** (2.8–3.1× at n = 3,200), with identical comparison counts. The gain is already 1.5–1.9× at n = 100 and grows with n.",
    "**114.7× faster under tight contention at n = 6,400** (2.36 ms against 270.4 ms), with 172× fewer decision comparisons.",
    "**Adversarial worst case removed:** at most n(d+2) checks instead of n(n+1)/2. At n = 6,400 it is 527.6× faster (1.9 ms against 1,004 ms), with 999.9× fewer decision comparisons.",
    "**A correct UNSAFE verdict with diagnostics** on all 15,231 unsafe states tested, for example \"P7 waits for R1 (needs 457, 456 free)\". At n = 3,200 it is 2.9× faster than DBDAA with an exit added.",
    "**Faster than the classical algorithm where that algorithm is quadratic:** from n ≥ 100 under tight and adversarial inputs (107.8× and 75.1× at n = 6,400), n ≥ 400 under high contention and n ≥ 1,600 under moderate contention.",
    "**Stable results:** three independent runs agree within 1%."]);
h2("6.3 Limitations and threats to validity");
ul(["**Loose contention:** the classical Banker's algorithm remains the fastest. DBDAA-WQ runs at 0.34× its speed, although DBDAA ran at 0.11×.",
    "**Very small systems:** at n = 10 DBDAA-WQ gives no gain over DBDAA (0.96–1.01×), and the classical algorithm is 3–9× faster than both.",
    "**Many resource types:** DBDAA-WQ keeps DBDAA's paired check, so its cost grows as O(d²). Replacing the check was measured as an ablation but was outside the scoped change.",
    "**Workloads:** synthetic generators model contention through dependency structure. Results on real allocation traces may differ.",
    "**Hardware:** timings come from one machine and compiler. Ratios measured within the same run are what is compared, and they were stable across runs.",
    "**Dynamic arrivals:** arrivals during a check, DBDAA's \"real-time\" claim, were evaluated neither by the paper nor here."]);

h1("7. Conclusion");
p("The classical Banker's algorithm is simple and, when contention is loose, still the fastest safety check measured in this study. Its quadratic cost appears only when processes depend on one another's releases. DBDAA reduces the number of counted comparisons, but its published evaluation compares unequal amounts of work. The comparisons it does not count make it slower than the classical algorithm in every configuration measured. Its worst case is quadratic, and it cannot report an unsafe state. Profiling showed that these costs come from DBDAA's queue discipline, not from its check. DBDAA-WQ changes only that discipline: a linear-time sort produces the same queue, and processes that fail repeatedly wait on the resource they lack. It matches DBDAA exactly on the paper's data, is several times to several hundred times faster as contention and size grow, has a proven O(n·d) bound on checks and reports unsafe states with diagnostics. Three directions remain for future work:");
ul(["replacing the paired check with an O(d) test for systems with many resource types;",
    "evaluating dynamic arrivals during a check;",
    "evaluating the algorithms on allocation traces from real systems."]);

h1("8. References");
ref("Begum, M., Faruque, O., Miah, M. W. R., & Das, B. C. (2020). An improved safety detection algorithm towards deadlock avoidance. In __2020 IEEE 10th Symposium on Computer Applications & Industrial Electronics (ISCAIE)__ (pp. 73–78). IEEE.");
ref("Bondarenko, Y. V., & Azeez, A. E. (2021). Algorithm and model for improve the avoiding of deadlock with increasing efficiency of resource allocation in cloud environment. __Journal of Physics: Conference Series, 1902__(1), 012054. https://doi.org/10.1088/1742-6596/1902/1/012054");
ref("Coffman, E. G., Jr., Elphick, M. J., & Shoshani, A. (1971). System deadlocks. __ACM Computing Surveys, 3__(2), 67–78. https://doi.org/10.1145/356586.356588");
ref("Cormen, T. H., Leiserson, C. E., Rivest, R. L., & Stein, C. (2022). __Introduction to algorithms__ (4th ed.). MIT Press.");
ref("Holt, R. C. (1972). Some deadlock properties of computer systems. __ACM Computing Surveys, 4__(3), 179–196. https://doi.org/10.1145/356603.356607");
ref("Silberschatz, A., Galvin, P. B., & Gagne, G. (2002). __Operating system concepts__ (6th ed.). Wiley.");
ref("Song, D., Li, Y., & Song, T. (2021). Modified Banker's algorithm with dynamically release resources. In __2021 International Conference on Communications, Information System and Computer Engineering (CISCE)__ (pp. 566–569). IEEE.");
ref("Zohora, M. F., Farhin, F., & Kaiser, M. S. (2024). DBDAA: A real-time approach to dynamic Banker's deadlock avoidance algorithm with optimized time complexity. __PLOS ONE, 19__(9), e0310807. https://doi.org/10.1371/journal.pone.0310807");

/* ============================ RENDERING ============================== */
const num = {F: {}, T: {}};
let fi = 0, ti = 0;
for (const b of B) { if (b.k === "fig") num.F[b.key] = ++fi; if (b.k === "tab") num.T[b.key] = ++ti; }
const resolve = s => s.replace(/\{([FT]):(\w+)\}/g, (_, t, k) => {
  if (!num[t][k]) throw new Error("unknown reference " + t + ":" + k);
  return String(num[t][k]);
});

/* inline markup: **bold**, __italic__ */
function runs(text, base = {}) {
  const out = [];
  for (const part of resolve(text).split(/(\*\*[^*]+\*\*|__[^_]+__)/)) {
    if (!part) continue;
    if (part.startsWith("**")) out.push(new TextRun({...base, text: part.slice(2, -2), bold: true}));
    else if (part.startsWith("__")) out.push(new TextRun({...base, text: part.slice(2, -2), italics: true}));
    else out.push(new TextRun({...base, text: part}));
  }
  return out;
}
const body = {spacing: {after: 120, line: 360}, alignment: AlignmentType.JUSTIFIED};
const grey = {style: BorderStyle.SINGLE, size: 4, color: "A6A6A6"};
const cellBorders = {top: grey, bottom: grey, left: grey, right: grey};

function pngSize(file) {
  const b = fs.readFileSync(file);
  return {w: b.readUInt32BE(16), h: b.readUInt32BE(20), data: b};
}

function render(b) {
  switch (b.k) {
    case "h1": return [new Paragraph({heading: HeadingLevel.HEADING_1, pageBreakBefore: true, children: [new TextRun(b.t)]})];
    case "h2": return [new Paragraph({heading: HeadingLevel.HEADING_2, children: [new TextRun(b.t)]})];
    case "h3": return [new Paragraph({heading: HeadingLevel.HEADING_3, children: [new TextRun(b.t)]})];
    case "p": return [new Paragraph({...body, children: runs(b.t)})];
    case "li": return [new Paragraph({...body, spacing: {after: 60, line: 360}, numbering: {reference: "bul", level: 0}, children: runs(b.t)})];
    case "ref": return [new Paragraph({spacing: {after: 140, line: 300}, indent: {left: 720, hanging: 720}, children: runs(b.t)})];
    case "code": return b.lines.map((ln, i) => new Paragraph({
      spacing: {before: i === 0 ? 80 : 0, after: i === b.lines.length - 1 ? 160 : 0, line: 240},
      shading: {type: ShadingType.CLEAR, fill: "F2F2F2", color: "auto"}, indent: {left: 120, right: 120},
      keepNext: i < b.lines.length - 1, keepLines: true,
      children: [new TextRun({text: ln, font: "Consolas", size: 17})]}));
    case "fig": {
      const im = pngSize(R(b.file));
      const w = b.w, h = Math.round(w * im.h / im.w);
      return [new Paragraph({keepNext: true, spacing: {before: 120, after: 60}, alignment: AlignmentType.CENTER,
                children: [new ImageRun({type: "png", data: im.data, transformation: {width: w, height: h},
                  altText: {title: "Figure " + num.F[b.key], description: b.cap, name: b.key}})]}),
              new Paragraph({spacing: {after: 200}, alignment: AlignmentType.CENTER,
                children: [new TextRun({text: `Figure ${num.F[b.key]}. `, bold: true, size: 21}), ...runs(b.cap, {size: 21})]})];
    }
    case "tab": {
      const W = b.widths, total = W.reduce((a, c) => a + c, 0);
      const cell = (t, j, head) => new TableCell({
        width: {size: W[j], type: WidthType.DXA}, borders: cellBorders, verticalAlign: VerticalAlign.CENTER,
        margins: {top: 50, bottom: 50, left: 90, right: 90},
        children: [new Paragraph({keepNext: head, alignment: head ? AlignmentType.CENTER : AlignmentType.LEFT,
          children: runs(String(t), {size: 20, bold: head || undefined})})]});
      return [new Paragraph({keepNext: true, spacing: {before: 160, after: 80},
                children: [new TextRun({text: `Table ${num.T[b.key]}. `, bold: true, size: 21}), ...runs(b.cap, {size: 21})]}),
              new Table({width: {size: total, type: WidthType.DXA}, columnWidths: W,
                rows: [new TableRow({tableHeader: true, cantSplit: true, children: b.head.map((t, j) => cell(t, j, true))}),
                       ...b.rows.map(r => new TableRow({cantSplit: true, children: r.map((t, j) => cell(t, j, false))}))]}),
              new Paragraph({spacing: {after: 120}, children: []})];
    }
    case "br": return [new Paragraph({children: [new PageBreak()]})];
  }
  throw new Error("unknown block " + b.k);
}

/* ---------------------------- title page ----------------------------- */
const logo = pngSize(path.join(__dirname, "assets", "logo.png"));
const titleLine = (label, value) => new Paragraph({spacing: {after: 100}, alignment: AlignmentType.CENTER,
  children: [new TextRun({text: label, bold: true}), new TextRun(value)]});
const title = [
  new Paragraph({spacing: {before: 600, after: 400}, alignment: AlignmentType.CENTER,
    children: [new ImageRun({type: "png", data: logo.data, transformation: {width: 180, height: Math.round(180 * logo.h / logo.w)},
      altText: {title: "University logo", description: "University logo", name: "logo"}})]}),
  new Paragraph({spacing: {after: 200}, alignment: AlignmentType.CENTER,
    children: [new TextRun({text: "Deadlock Avoidance Beyond DBDAA", bold: true, size: 48})]}),
  new Paragraph({spacing: {after: 600}, alignment: AlignmentType.CENTER,
    children: [new TextRun({text: "An evidence-based evaluation of the Banker's algorithm and DBDAA, and an improved algorithm (DBDAA-WQ)", size: 28})]}),
  titleLine("Submitted by: ", "Huzaifa Ali"),
  titleLine("Course: ", "Operating Systems"),
  titleLine("Submitted to: ", "Mr. Nasir Ayub"),
  titleLine("Date: ", "16 December 2026"),
];
const toc = [
  new Paragraph({pageBreakBefore: true, spacing: {after: 240}, children: [new TextRun({text: "Table of Contents", bold: true, size: 32})]}),
  new TableOfContents("Table of Contents", {hyperlink: true, headingStyleRange: "1-2"}),
];

const hstyle = (id, name, size, color, extra = {}, para = {}) => ({
  id, name, basedOn: "Normal", next: "Normal", quickFormat: true,
  run: {font: "Times New Roman", size, bold: true, color, ...extra},
  paragraph: {keepNext: true, ...para}});

const doc = new Document({
  creator: "Huzaifa Ali", title: "Deadlock Avoidance Beyond DBDAA - Project Report",
  description: "OS course research project report", features: {updateFields: true},
  styles: {
    default: {document: {run: {font: "Times New Roman", size: 24}}},
    paragraphStyles: [
      hstyle("Heading1", "heading 1", 32, NAVY, {}, {spacing: {before: 0, after: 240}, outlineLevel: 0}),
      hstyle("Heading2", "heading 2", 27, NAVY, {}, {spacing: {before: 280, after: 120}, outlineLevel: 1}),
      hstyle("Heading3", "heading 3", 24, "262626", {italics: true}, {spacing: {before: 200, after: 80}, outlineLevel: 2}),
    ],
  },
  numbering: {config: [{reference: "bul", levels: [{level: 0, format: LevelFormat.BULLET, text: "•", alignment: AlignmentType.LEFT,
    style: {paragraph: {indent: {left: 720, hanging: 360}}}}]}]},
  sections: [{
    properties: {page: {size: {width: 11906, height: 16838}, margin: {top: 1440, right: 1440, bottom: 1440, left: 1440, header: 708, footer: 708}}},
    headers: {default: new Header({children: [new Paragraph({alignment: AlignmentType.RIGHT,
      border: {bottom: {style: BorderStyle.SINGLE, size: 4, color: "A6A6A6", space: 4}},
      children: [new TextRun({text: "Deadlock Avoidance Beyond DBDAA — Project Report", italics: true, color: "595959", size: 18})]})]})},
    footers: {default: new Footer({children: [new Paragraph({alignment: AlignmentType.CENTER,
      children: [new TextRun({text: "Page ", size: 20}), new TextRun({children: [PageNumber.CURRENT], size: 20})]})]})},
    children: [...title, ...toc, ...B.flatMap(render)],
  }],
});

const out = path.join(__dirname, "Project_Report_DBDAA-WQ.docx");
Packer.toBuffer(doc).then(buf => { fs.writeFileSync(out, buf); console.log("wrote", out, (buf.length / 1024).toFixed(0), "KB;",
  fi, "figures,", ti, "tables"); });
