@echo off
cd /d "%~dp0"
set "EXE=PS2Recomp\out\build\ps2xRuntime\Release\ps2EntryRunner.exe"
if not exist "%EXE%" (
  echo The game is not made yet. Run Install.cmd first.
  pause
  exit /b 1
)
start "" "%EXE%" "%~dp0game\SLUS_202.12"
