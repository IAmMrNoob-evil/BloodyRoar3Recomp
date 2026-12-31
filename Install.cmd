@echo off
rem Makes the game from your own copy. You can also drop your .cue, .bin or .iso onto this file.
set "BR3_GAME=%~1"
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\install.ps1"
set "CODE=%errorlevel%"
if not defined BR3_NO_PAUSE pause
exit /b %CODE%
