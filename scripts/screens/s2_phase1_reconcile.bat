@echo off
prompt dbdaa-research$G 
set PATH=%~dp0..\..\build;%PATH%
if not exist "%TEMP%\dbdaa_screens" mkdir "%TEMP%\dbdaa_screens"
cd /d "%TEMP%\dbdaa_screens"
setfont 12
mode con cols=176 lines=400
echo on
phase1_reconcile.exe
@echo off
