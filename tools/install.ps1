# Makes the game out of your own copy of Bloody Roar 3 (US, SLUS-20212). Install.cmd runs this.
#   1. looks for Microsoft's C++ compiler, the only program it needs, and offers to download it when it is missing
#   2. copies the files of your disc into game\
#   3. builds the recompiler and translates the game's program to C++, on your PC, from your copy
#   4. builds the game and the renderer
# Nothing else is downloaded: the parts of other projects are in third_party.
# What is done already is skipped, so after an error just run it again.
#
# -Game     your .cue, .bin or .iso, a folder with the disc's files, or the drive with the disc. When left out, the one
#           next to Install.cmd is used; with none or several there, it asks
# -Jobs     how many files are compiled at once (default: what your processor and memory can take)
# -Rebuild  translates the game again, for example after changing recomp\config.toml
param([string]$Game = $env:BR3_GAME, [int]$Jobs = 0, [switch]$Rebuild)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$Root = Split-Path -Parent $PSScriptRoot
$Disc = "$Root\game"
$Logs = "$Root\logs"
$Source = "$Root\PS2Recomp"
$Build = "$Source\out\build"
$Renderer = "$Root\third_party\pcsx2"
$Started = [Diagnostics.Stopwatch]::StartNew()

# The one version of the game all of this is made for.
$ElfName = 'SLUS_202.12'
$ElfHash = '897C5003EBDCCA7F92B09B4EFA376215B0FC8D29FF2751729EA9459CCD518423'
$DiscParts = 'IMAGE00.DAT', 'IMAGE00.TBL', 'MODULES', 'STR'

function Step($text) { Write-Host ''; Write-Host "==> $text" -ForegroundColor Cyan }
function Say($text) { Write-Host "    $text" }

# Runs a program with everything it prints in logs\NAME.log, showing only how far it is.
function Run([string]$name, [string]$exe, [string[]]$arguments) {
    $log = "$Logs\$name.log"
    $clock = [Diagnostics.Stopwatch]::StartNew(); $shown = -5; $files = 0
    # Windows PowerShell takes warnings a program prints for errors of its own; only the exit code counts.
    $ErrorActionPreference = 'Continue'
    $writer = New-Object IO.StreamWriter($log, $false, (New-Object Text.UTF8Encoding($false)))
    try {
        & $exe @arguments 2>&1 | ForEach-Object {
            # An empty line of the error output arrives as the name of its type.
            $writer.WriteLine($(if ("$_" -eq 'System.Management.Automation.RemoteException') { '' } else { "$_" }))
            if ("$_" -match '^\s*[\w.\-]+\.(cpp|cc|c|cxx)\s*$') { $files++ }
            if ($clock.Elapsed.TotalSeconds - $shown -ge 2) {
                $shown = $clock.Elapsed.TotalSeconds
                Write-Host -NoNewline ("`r    working... {0} min {1:00} s, {2} files compiled   " -f [int][math]::Floor($clock.Elapsed.TotalMinutes), $clock.Elapsed.Seconds, $files)
            }
        }
        $code = $LASTEXITCODE
    } finally { $writer.Dispose() }
    if ($shown -ge 0) { Write-Host "`r$(' ' * 70)`r" -NoNewline }
    if ($code) {
        Select-String -Path $log -Pattern '(: (fatal )?error |CMake Error|^\s*(fatal|error):)' | ForEach-Object { $_.Line.Trim() } | Select-Object -Unique | Select-Object -First 8 | ForEach-Object { Say $_.Substring(0, [math]::Min(300, $_.Length)) }
        throw "$name did not work (code $code). Everything it said is in $log"
    }
    Say ("{0}: done in {1} min {2:00} s" -f $name, [int][math]::Floor($clock.Elapsed.TotalMinutes), $clock.Elapsed.Seconds)
}

function Test-Program([string]$exe, [string[]]$arguments, [string]$pattern) {
    $ErrorActionPreference = 'Continue'
    try { $said = & $exe @arguments 2>&1 | Out-String } catch { return $null }
    if ($said -match $pattern) { return $Matches[1] }
    return $null
}

$VsInstaller = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer"

# The folder of the newest Visual Studio or Build Tools (2022 or newer) that vswhere finds with these arguments.
function Find-VisualStudio([string[]]$arguments) {
    if (-not (Test-Path "$VsInstaller\vswhere.exe")) { return $null }
    & "$VsInstaller\vswhere.exe" -latest -version '[17.0,' @arguments -property installationPath | Select-Object -First 1
}
function Find-Compiler { Find-VisualStudio @('-products', '*', '-requires', 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64') }

function Find-CMake([string]$vs) {
    # Visual Studio brings a CMake that knows it, which another one may be too old for.
    $places = @(); if ($vs) { $places += "$vs\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" }
    $places += @(Get-Command cmake -CommandType Application -ErrorAction SilentlyContinue | ForEach-Object Source) + "$env:ProgramFiles\CMake\bin\cmake.exe"
    foreach ($p in $places) {
        if (-not (Test-Path $p)) { continue }
        $v = Test-Program $p @('--version') 'version (\d+\.\d+\.\d+)'
        if ($v -and [version]$v -ge [version]'3.21') { return $p }
    }
}

function Confirm-Download([string]$what) {
    Write-Host ''
    Write-Host "    $what missing. It is free and comes from Microsoft." -ForegroundColor Yellow
    Say 'This can download and install it for you. It needs several GB on drive C, and Windows'
    Say 'will ask for permission. By installing it you accept Microsoft''s license terms:'
    Say 'https://visualstudio.microsoft.com/license-terms/'
    # Where nobody can answer, the answer is no.
    try { $answer = Read-Host '    Download and install it now? (Y/N)' } catch { return $false }
    return "$answer".Trim() -match '^(y|yes)$'
}

# Gets Microsoft's small setup program, which downloads the rest. Only one that Microsoft signed is used.
function Get-Setup {
    $folder = Join-Path ([IO.Path]::GetTempPath()) "br3_$([guid]::NewGuid().ToString('N'))"
    New-Item -ItemType Directory $folder | Out-Null
    $file = "$folder\vs_buildtools.exe"
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    try { Invoke-WebRequest 'https://aka.ms/vs/stable/vs_buildtools.exe' -OutFile $file -UseBasicParsing }
    catch { throw "the download did not work ($($_.Exception.Message)). Check the internet connection and run Install.cmd again, or see `"Getting the compiler`" in README.md" }
    if (-not (Test-Microsoft $file)) { throw 'the downloaded file is not signed by Microsoft, so it was not started. See "Getting the compiler" in README.md' }
    return $file
}
function Test-Microsoft([string]$file) {
    $signed = Get-AuthenticodeSignature -LiteralPath $file
    return $signed.Status -eq 'Valid' -and $signed.SignerCertificate.Subject -match '(^|, )O=Microsoft Corporation(,|$)'
}

# Runs one of Microsoft's setup programs as administrator and gives back its exit code.
function Start-Setup([string]$file, [string]$arguments) {
    try { $p = Start-Process -FilePath $file -ArgumentList $arguments -Verb RunAs -PassThru }
    catch { throw 'the installation was not started, because Windows did not get the permission. Run Install.cmd again to try once more.' }
    $null = $p.Handle # without this the exit code is lost
    $p.WaitForExit()
    return $p.ExitCode
}

# Installs the compiler and CMake, or adds what is missing to a Visual Studio that is there.
function Install-Compiler([string]$vs) {
    $options = '--passive --norestart'
    # Only the parts the game needs: the C++ tools with what they cannot do without, the compiler, the Windows SDK and CMake.
    $workload = (@('Workload.VCTools', 'Component.VC.Tools.x86.x64', 'Component.Windows11SDK.26100', 'Component.VC.CMake.Project') | ForEach-Object { "--add Microsoft.VisualStudio.$_" }) -join ' '
    $buildTools = Find-VisualStudio @('-products', 'Microsoft.VisualStudio.Product.BuildTools')
    $setup = $null
    try {
        if ($vs) { $file = "$VsInstaller\setup.exe"; $arguments = "modify --installPath `"$vs`" --add Microsoft.VisualStudio.Component.VC.CMake.Project $options" }
        elseif ($buildTools) { $file = "$VsInstaller\setup.exe"; $arguments = "modify --installPath `"$buildTools`" $workload $options" }
        else {
            Say 'downloading Microsoft''s setup program'
            $file = $setup = Get-Setup
            $arguments = "$workload $options --wait"
        }
        Say 'Microsoft''s installer is working in its own window. This can take a while; the rest goes on by itself afterwards.'
        $code = Start-Setup $file $arguments
    } finally { if ($setup) { Remove-Item -LiteralPath (Split-Path $setup) -Recurse -Force -ErrorAction SilentlyContinue } }
    if ($code -in 3010, 1641) { throw 'the compiler is installed, but Windows has to restart first. Restart the PC, then run Install.cmd again.' }
    if ($code -in 1602, 5004) { throw 'the installation of the compiler was cancelled. Run Install.cmd again to try once more.' }
    if ($code) { throw "Microsoft's installer did not finish (code $code). Restart the PC and run Install.cmd again, or see `"Getting the compiler`" in README.md" }
}

function Find-Tools {
    $vs = Find-Compiler
    $script:CMake = Find-CMake $vs
    if (-not $vs -or -not $script:CMake) {
        $what = if ($vs) { 'CMake, a part of Visual Studio, is' } else { 'Microsoft''s C++ compiler is' }
        if (Confirm-Download $what) {
            Install-Compiler $vs
            $vs = Find-Compiler
            $script:CMake = Find-CMake $vs
        } else {
            Write-Host ''
            Write-Host '    The game cannot be made without it, so you need to install it yourself.' -ForegroundColor Yellow
            Write-Host "    The steps are in $Root\README.md: open `"Installation guide`", then see `"Getting the compiler`"." -ForegroundColor Yellow
            Write-Host '    Run Install.cmd again afterwards, or to download it from here after all.' -ForegroundColor Yellow
            throw "$what missing"
        }
    }
    $missing = @()
    if ($vs) { Say "C++ compiler: $vs" }
    else { $missing += 'Microsoft''s free C++ compiler. README.md has the steps, under "Getting the compiler". If you installed it just now, restart the PC first.' }
    if ($script:CMake) { Say "CMake: $script:CMake" }
    else { $missing += 'CMake: tick "C++ CMake tools for Windows" in the Visual Studio Installer, or get it from https://cmake.org/download/' }

    if ($missing) {
        Write-Host ''
        Write-Host '    Please install these first, then run Install.cmd again:' -ForegroundColor Yellow
        foreach ($m in $missing) { Write-Host "      - $m" -ForegroundColor Yellow }
        throw "$($missing.Count) program(s) missing"
    }
}

function Test-Elf([string]$file) { (Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $ElfHash }

# The image to use when none was given: the only one next to Install.cmd. A .cue and its .bin are one.
function Find-Image {
    foreach ($kind in '.cue', '.bin', '.iso') {
        $here = @(Get-ChildItem -LiteralPath $Root -File | Where-Object { $_.Extension -eq $kind })
        if ($here.Count -eq 1) { Say "using the disc image in this folder: $($here[0].Name)"; return $here[0].FullName }
        if ($here.Count) { Say "there are $($here.Count) $kind files in this folder"; return $null }
    }
}
function Request-Image {
    Say 'Choose the .cue, .bin or .iso of your Bloody Roar 3 disc in the window that opens.'
    Add-Type -AssemblyName System.Windows.Forms
    $ask = New-Object Windows.Forms.OpenFileDialog
    $ask.Title = 'Your copy of Bloody Roar 3 (US, SLUS-20212)'
    $ask.InitialDirectory = $Root
    $ask.Filter = "Disc image or the game's program (*.cue; *.bin; *.iso; $ElfName)|*.cue;*.bin;*.iso;$ElfName"
    $top = New-Object Windows.Forms.Form -Property @{ TopMost = $true }
    if ($ask.ShowDialog($top) -ne 'OK') { throw 'no game chosen' }
    return $ask.FileName
}

function Assert-Version([string]$elf) {
    if (-not (Test-Elf $elf)) { throw "the $ElfName on it is not the original one (a changed or damaged copy?), and everything here depends on the original." }
}
function Copy-FromImage([string]$path) {
    if ([IO.Path]::GetExtension($path) -eq '.cue') { $path = [DiscImage]::FromCue($path) }
    Say "opening $(Split-Path $path -Leaf)"
    $image = New-Object DiscImage $path
    try {
        $elf = $image.Find($ElfName)
        if (-not $elf) {
            $other = if ($image.Text('SYSTEM.CNF') -match '([A-Z]{4}_\d{3}\.\d{2})') { " It says it is $($Matches[1])." }
            throw "this is not the US version of Bloody Roar 3: there is no $ElfName on it.$other Other versions do not work."
        }
        # The program first: when it is the wrong one, nothing else is copied.
        $image.Extract($elf, "$Disc\$ElfName")
        try { Assert-Version "$Disc\$ElfName" } catch { Remove-Item -LiteralPath "$Disc\$ElfName"; throw }
        $all = ($image.Files | Measure-Object Size -Sum).Sum; $done = 0
        Say ('it is the right version; copying its {0} files ({1:0} MB)' -f $image.Files.Count, ($all / 1MB))
        foreach ($file in $image.Files) {
            Write-Host -NoNewline ("`r    {0:0} %   " -f (100 * $done / $all))
            $image.Extract($file, "$Disc\$($file.Name)")
            $done += $file.Size
        }
        Write-Host "`r$(' ' * 20)`r" -NoNewline
    } finally { $image.Dispose() }
}
function Copy-FromFolder([string]$from) {
    if (-not (Test-Path -LiteralPath "$from\$ElfName")) { throw "this is not the US version of Bloody Roar 3: there is no $ElfName in $from. Other versions do not work." }
    Assert-Version "$from\$ElfName"
    Say 'it is the right version; copying its files (about 560 MB)'
    # Saves and settings that lie in an unpacked folder stay there. Files on a disc are read-only, the copies are not.
    & "$env:SystemRoot\System32\robocopy.exe" "$from\." "$Disc" /E /A-:R /XD mc0 mc1 output pcsx2-gs '$RECYCLE.BIN' 'System Volume Information' /XF *.cue *.bin *.iso /R:1 /W:1 /NFL /NDL /NP "/LOG:$Logs\disc.log" | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "copying the disc's files did not work, see $Logs\disc.log" }
}

function Copy-Disc {
    if ((Test-Elf "$Disc\$ElfName") -and (Test-Path "$Disc\.complete")) { Say 'the disc''s files are here already'; return }
    if (-not $Game) { $script:Game = Find-Image }
    if (-not $Game) { $script:Game = Request-Image }
    if (-not (Test-Path -LiteralPath $Game)) { throw "there is no $Game" }
    $item = Get-Item -LiteralPath $Game
    New-Item -ItemType Directory -Force $Disc | Out-Null
    if ($item.PSIsContainer) { Copy-FromFolder $item.FullName.TrimEnd('\') }
    elseif ($item.Name -eq $ElfName) { Copy-FromFolder $item.DirectoryName }
    elseif ($item.Extension -in '.cue', '.bin', '.iso') { Copy-FromImage $item.FullName }
    else { throw 'please give a .cue, .bin or .iso, or a folder with the disc''s files' }
    if (-not (Test-Elf "$Disc\$ElfName")) { throw "the copy of $ElfName is damaged" }
    foreach ($part in $DiscParts) { if (-not (Test-Path "$Disc\$part")) { throw "the disc has no $part" } }
    Set-Content "$Disc\.complete" 'copied by tools\install.ps1'
}

# What was built knows the folder it was built in. In a moved or copied folder it is made again.
function Reset-Moved([string]$build, [string]$source) {
    $cache = "$build\CMakeCache.txt"
    if (-not (Test-Path $cache)) { return }
    $was = (Select-String -Path $cache -Pattern '^CMAKE_HOME_DIRECTORY:INTERNAL=(.+)$').Matches[0].Groups[1].Value
    if ($was -eq $source.Replace('\', '/')) { return }
    Say 'this folder was moved, so everything is built again'
    Remove-Item -LiteralPath $build -Recurse -Force
}
function Invoke-Configure {
    New-Item -ItemType Directory -Force "$Source\ps2xRuntime\src\runner" | Out-Null
    Reset-Moved $Build $Source
    Run 'configure' $script:CMake @('-S', $Source, '-B', $Build, '-A', 'x64', '-DPS2X_BUILD_STUDIO=OFF', '-DPS2X_BUILD_TEST=OFF', '-DPS2X_BUILD_ANALYZER=OFF', '-DPS2X_ENABLE_AGRESSIVE_LOGS=OFF')
}
function Build-Target([string]$target) {
    Run "build-$target" $script:CMake @('--build', $Build, '--config', 'Release', '--target', $target, '--parallel', "$Jobs", '--', '/v:m')
}

function Build-Renderer {
    Reset-Moved "$Renderer\build" $Renderer
    Run 'configure-renderer' $script:CMake @('-S', $Renderer, '-B', "$Renderer\build", '-A', 'x64')
    Run 'build-renderer' $script:CMake @('--build', "$Renderer\build", '--config', 'Release', '--target', 'recomp_gs', '--parallel', "$Jobs", '--', '/v:m')
    if (-not (Test-Path "$Renderer\build\recomp-gs-bin\recomp_gs.dll")) { throw "the renderer was not made, see $Logs\build-renderer.log" }
}

# The game's program as C++: made here from the disc's, never part of what is shared.
function Convert-Game {
    $runner = "$Source\ps2xRuntime\src\runner"
    $work = "$Root\recomp\work"
    $made = "$work\.done"
    $ours = 'zz_bloody_roar_3.cpp', 'br3_menu.cpp', 'br3_menu.h' | ForEach-Object { "$Root\recomp\$_" }
    $now = (@("$Root\recomp\config.toml", "$Root\recomp\functions.csv") + @(Get-ChildItem "$Source\ps2xRecomp" -Recurse -File | ForEach-Object FullName) | ForEach-Object { (Get-FileHash -LiteralPath $_).Hash }) -join ' '
    if (-not $Rebuild -and (Test-Path $made) -and (Get-Content $made -Raw).Trim() -eq $now) { Say 'the game is translated already' }
    else {
        if (Test-Path $work) { Remove-Item -LiteralPath $work -Recurse -Force }
        New-Item -ItemType Directory -Force "$work\output" | Out-Null
        Copy-Item "$Root\recomp\config.toml", "$Root\recomp\functions.csv", "$Disc\$ElfName" $work
        Push-Location $work
        try { Run 'translate' "$Build\ps2xRecomp\Release\ps2_recomp.exe" @('config.toml') } finally { Pop-Location }
        $count = [IO.Directory]::GetFiles("$work\output", '*.cpp').Count
        if ($count -lt 20000) { throw "only $count files came out of the recompiler, see $Logs\translate.log" }
        Set-Content $made $now
    }
    $code = @([IO.Directory]::GetFiles("$work\output", '*.cpp')) + $ours
    $names = New-Object 'Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($f in $code) { [void]$names.Add([IO.Path]::GetFileName($f)) }
    foreach ($f in [IO.Directory]::GetFiles($runner)) { if (-not $names.Contains([IO.Path]::GetFileName($f))) { [IO.File]::Delete($f) } }
    $changed = [Sources]::Copy($code, $runner) + [Sources]::Copy([IO.Directory]::GetFiles("$work\output", '*.h'), "$Source\ps2xRuntime\include")
    Say "$($code.Count) files, $changed of them new or changed"
}

try {
    $Host.UI.RawUI.WindowTitle = 'Bloody Roar 3: installing'
    New-Item -ItemType Directory -Force $Logs | Out-Null
    if ($Root -match '[^\x20-\x7e]') { throw "please move this folder to a place without special letters in its path, such as C:\BR3 (it is in $Root)" }
    if ($Root.Length -gt 90) { throw "the path of this folder is too long for the compiler. Please move it to a short one, such as C:\BR3 (it is in $Root)" }
    if (Get-Process ps2EntryRunner -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$Root\*" }) { throw 'the game is running; close it first' }
    if (-not $Jobs) {
        # One file for every 2 GB: 4 with 8 GB, 8 with 16 GB. Rounded, because Windows shows a little less than is built in.
        $memory = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 2GB)
        $Jobs = [math]::Max(1, [math]::Min([Environment]::ProcessorCount, $memory))
    }
    # Compiles the many files of one project at the same time, but no more than $Jobs altogether.
    $env:UseMultiToolTask = 'true'; $env:EnforceProcessCountAcrossBuilds = 'true'; $env:CL_MPCount = "$Jobs"
    # No build programs that stay behind: after a cancelled install they would keep their share of that number, and the next one would wait forever.
    $env:MSBUILDDISABLENODEREUSE = '1'

    if (-not (Test-Path "$Root\third_party\pcsx2")) { throw 'the third_party folder is missing. Please download everything again.' }

    Add-Type -Path "$PSScriptRoot\disc.cs"

    Step 'Programs needed'; Find-Tools
    Step 'Your copy of the game'; Copy-Disc
    # Once is enough when it is set up: building looks by itself whether that is still right.
    Step 'Recompiler'; Reset-Moved $Build $Source; if (-not (Test-Path "$Build\PS2RetroX.sln*")) { Invoke-Configure }; Build-Target 'ps2_recomp'
    Step 'Translating the game to C++'; Convert-Game
    Step 'Building the renderer'; Build-Renderer
    Step 'Building the game (the long part)'; Invoke-Configure; Build-Target 'ps2EntryRunner'
    Write-Host ''
    Write-Host ("==> Ready after {0} minutes. Start the game with Play.cmd." -f [int]$Started.Elapsed.TotalMinutes) -ForegroundColor Green
    exit 0
} catch {
    Write-Host ''
    Write-Host "It stopped: $($_.Exception.GetBaseException().Message)" -ForegroundColor Red
    exit 1
}
