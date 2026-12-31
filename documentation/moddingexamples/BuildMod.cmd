@echo off
rem Drop a mod's folder onto this file: it builds the mod and puts it into mods. A mod with only files is just copied.
setlocal
if "%~1"=="" goto nothing
for %%i in ("%~1\.") do set "SRC=%%~fi"
for %%i in ("%~1\.") do set "NAME=%%~nxi"
for %%i in ("%~dp0..\..") do set "ROOT=%%~fi"
if defined BR3_MODS_DIR (set "MODS=%BR3_MODS_DIR%") else set "MODS=%ROOT%\mods"
set "TO=%MODS%\%NAME%"
if not exist "%SRC%\mod.ini" goto noini
set "DLL=%NAME%.dll"
for /f "usebackq tokens=1,* delims==" %%a in ("%SRC%\mod.ini") do if /i "%%a"=="dll" set "DLL=%%b"
set FILES=
for %%f in ("%SRC%\*.c" "%SRC%\*.cpp") do call set FILES=%%FILES%% "%%~f"
if not defined FILES if exist "%SRC%\files\" goto copyfiles
if not defined FILES goto nofiles
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS goto nocompiler
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul
set "WORK=%TEMP%\br3_mod_%NAME%"
if not exist "%WORK%" mkdir "%WORK%"
pushd "%WORK%"
cl /nologo /LD /MD /O2 /W3 /EHsc /utf-8 /std:c++20 /D_CRT_SECURE_NO_WARNINGS /I "%ROOT%\PS2Recomp\ps2xRuntime\src\lib\modding_framework\include" %FILES% /Fe:"%WORK%\%DLL%"
set "CODE=%errorlevel%"
popd
if not "%CODE%"=="0" goto failed
if not exist "%TO%" mkdir "%TO%"
copy /y "%WORK%\%DLL%" "%TO%\" >nul
if errorlevel 1 goto locked
:copyfiles
if not exist "%TO%" mkdir "%TO%"
copy /y "%SRC%\mod.ini" "%TO%\" >nul
for %%e in (mot obj mtl png wav ogg mp3 flac cfg wfp ttm ti) do if exist "%SRC%\*.%%e" copy /y "%SRC%\*.%%e" "%TO%\" >nul
if not exist "%SRC%\files\" goto done
robocopy "%SRC%\files" "%TO%\files" /e /njh /njs /ndl /nfl /np >nul
if errorlevel 8 goto locked
:done
echo.
echo %NAME% is in "%TO%". Start the game again to use it.
if not defined BR3_NO_PAUSE pause
exit /b 0
:nothing
echo Drop a mod's folder onto this file.
goto stop
:noini
echo There is no mod.ini in "%SRC%".
goto stop
:nofiles
echo There is no .c or .cpp file and no folder "files" in "%SRC%".
goto stop
:nocompiler
echo The C++ compiler of Visual Studio was not found.
goto stop
:failed
echo The mod has mistakes, see above. Nothing was changed.
goto stop
:locked
echo Could not write to "%TO%". Close the game first.
:stop
if not defined BR3_NO_PAUSE pause
exit /b 1
