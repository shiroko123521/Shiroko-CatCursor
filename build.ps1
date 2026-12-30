$ErrorActionPreference = "Stop"
$projDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$buildDir = Join-Path $projDir "build"
$tmpDir = Join-Path $buildDir "tmp"
New-Item -ItemType Directory -Force -Path $buildDir, $tmpDir | Out-Null

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = $null
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * -property installationPath
}
$vcvars = if ($vsPath) { Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat" } else { $null }

if ($vcvars -and (Test-Path $vcvars)) {
    # MSVC build (same toolchain the upstream native project uses).
    $bat = Join-Path $buildDir "compile.bat"
    @"
@echo off
set TEMP=$tmpDir
set TMP=$tmpDir
call "$vcvars" >nul
if errorlevel 1 exit /b 1
rc.exe /nologo /I "$projDir\src" /fo "$buildDir\resource.res" "$projDir\src\resource.rc"
if errorlevel 1 exit /b 1
cl.exe /nologo /std:c++20 /EHsc /O2 /Oi /Ot /GL /fp:fast /MT /utf-8 /W4 /DUNICODE /D_UNICODE /DNDEBUG ^
  /Fo"$buildDir\main.obj" /Fe"$projDir\CatCursor.exe" ^
  "$projDir\src\main.cpp" "$buildDir\resource.res" ^
  /link /SUBSYSTEM:WINDOWS /LTCG /OPT:REF /OPT:ICF /MANIFEST:NO gdiplus.lib winhttp.lib bcrypt.lib ws2_32.lib
"@ | Set-Content -Path $bat -Encoding ASCII

    cmd /c "`"$bat`""
    if ($LASTEXITCODE -ne 0) { throw "MSVC build failed with exit code $LASTEXITCODE" }
} else {
    # Portable MinGW-w64 build.  Put g++.exe/windres.exe on PATH, or point
    # MINGW_BIN at the bin directory of a WinLibs/MSYS2/MinGW toolchain.
    $mingwBin = $env:MINGW_BIN
    if (-not $mingwBin) {
        $g = Get-Command g++.exe -ErrorAction SilentlyContinue
        if ($g) { $mingwBin = Split-Path -Parent $g.Source }
    }
    if (-not $mingwBin -or -not (Test-Path (Join-Path $mingwBin "g++.exe"))) {
        throw "Neither MSVC (vcvars64.bat) nor MinGW (g++.exe) was found. Install Visual Studio Build Tools, or set MINGW_BIN to a MinGW bin directory."
    }
    $env:PATH = "$mingwBin;$env:PATH"
    $env:TEMP = $tmpDir
    $env:TMP = $tmpDir
    $res = Join-Path $buildDir "resource.res.o"
    & (Join-Path $mingwBin "windres.exe") -I (Join-Path $projDir "src") -i (Join-Path $projDir "src\resource.rc") -o $res
    if ($LASTEXITCODE -ne 0) { throw "windres failed with exit code $LASTEXITCODE" }
    # GCC's MinGW runtime auto-links its own default-manifest.o (asInvoker). 
    # Put an empty MANIFEST-neutral object in a -B prefix directory so our
    # app.manifest (requireAdministrator: every launch requests elevation) is embedded through resource.rc.
    $manifestStub = Join-Path $buildDir "manifest-stub.c"
    "void catcursor_manifest_anchor(void) {}" | Set-Content -Path $manifestStub -Encoding ASCII
    & (Join-Path $mingwBin "g++.exe") -c $manifestStub -o (Join-Path $buildDir "default-manifest.o")
    if ($LASTEXITCODE -ne 0) { throw "manifest stub compile failed with exit code $LASTEXITCODE" }
    $gccPrefix = $buildDir.TrimEnd('\') + '\'
    & (Join-Path $mingwBin "g++.exe") -std=c++20 -O2 -municode -mwindows -DUNICODE -D_UNICODE -DNDEBUG `
      -I (Join-Path $projDir "src") (Join-Path $projDir "src\main.cpp") $res `
      -B $gccPrefix `
      -o (Join-Path $projDir "CatCursor.exe") `
      -luser32 -lgdi32 -lshell32 -lpsapi -ladvapi32 -ldwmapi -lole32 -luuid -luxtheme -lcomdlg32 -lgdiplus -lwinhttp -lbcrypt -lws2_32 `
      -static -static-libgcc -static-libstdc++ -s
    if ($LASTEXITCODE -ne 0) { throw "MinGW build failed with exit code $LASTEXITCODE" }
}

$exe = Join-Path $projDir "CatCursor.exe"
$info = Get-Item $exe
Write-Host ("Built successfully: {0} ({1:N1} KB)" -f $info.FullName, ($info.Length / 1024.0))
