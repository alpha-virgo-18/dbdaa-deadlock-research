@echo off
prompt dbdaa-research$G 
cd /d "%~dp0..\.."
echo on
python -m ziglang version
python -m ziglang cc -O2 -std=c11 -o build\phase1_reconcile.exe src\phase1_reconcile.c
python -m ziglang cc -O2 -std=c11 -o build\phase2_contention.exe src\phase2_contention.c
python -m ziglang cc -O2 -std=c11 -o build\phase3_profile.exe src\phase3_profile.c
python -m ziglang cc -O2 -std=c11 -o build\phase4_verify.exe src\phase4_verify.c
python -m ziglang cc -O2 -std=c11 -o build\phase4_select.exe src\phase4_select.c
python -m ziglang cc -O2 -std=c11 -o build\phase5_benchmark.exe src\phase5_benchmark.c
python -m ziglang cc -target wasm32-freestanding -O2 -nostdlib -Wl,--no-entry -o web\dl_core.wasm src\wasm_api.c
dir /b build\phase*.exe web\dl_core.wasm
@echo off
