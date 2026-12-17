"""Create the final submission zip (code, results, docs, report, demo). Run from the project root."""
import os, zipfile
NAME = "OS_DeadlockProject_Huzaifa_Final.zip"
INCLUDE = ["README.md", "PROJECT_STATE.md", ".gitignore", "src", "src_original", "analysis", "scripts", "web",
           "report", "docs", "results", "paper"]
SKIP_DIRS = {"__pycache__", ".git", "build"}
SKIP_FILES = {"dl_core.wasm"}
n = 0
with zipfile.ZipFile(NAME, "w", zipfile.ZIP_DEFLATED) as z:
    for item in INCLUDE:
        if os.path.isfile(item):
            z.write(item, f"OS_DeadlockProject/{item}"); n += 1; continue
        for root, dirs, files in os.walk(item):
            dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
            for f in files:
                if f in SKIP_FILES or f.endswith((".exe", ".pdb", ".pyc")) or f.startswith("~$"):
                    continue
                path = os.path.join(root, f)
                z.write(path, "OS_DeadlockProject/" + path.replace(os.sep, "/")); n += 1
print(f"{NAME}: {n} files, {os.path.getsize(NAME) / 1e6:.1f} MB")
