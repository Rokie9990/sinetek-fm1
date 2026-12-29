# SPDX-License-Identifier: MPL-2.0
# Fabrique le firmware FM-1 (rien n'est installe sur une machine) : fm1\build\sinetek.fwsc
# -Essai MS "TOUCHES" NOM : le fait tourner dans l'emulateur et garde l'ecran (PNG) dans out\fm1
# -Fabrique -Site : la version pour l'emulateur (un seul coeur, plus legere a emuler), a ne pas installer : out\sinetek-site.fwsc
param([switch]$Site, [switch]$Fabrique, [int]$Essai = 0, [string]$Touches = '', [string]$Nom = 'essai', [switch]$Strict, [int]$MHz = 0, [string]$Flash = '', [string]$Puce = '', [int]$Coupe = 0)
$ErrorActionPreference = 'Stop'
$ici = $PSScriptRoot; $racine = Split-Path $ici; $t = Join-Path $env:LOCALAPPDATA 'sinetek-tools'
function Get-Seul([string]$d) { (Get-ChildItem (Join-Path $t $d) -Directory | Select-Object -First 1).FullName }
$base = Get-Seul 'fm1-base-2026-12-28'                    # tidelands/fm1-base 7bc43d48, felucca-bsp e2b245b0
if ($Site) {                                             # la meme source, copiee avec SITE defini
    $c = "$racine\out\site\sinetek"; New-Item -ItemType Directory -Force "$c\out" | Out-Null
    foreach ($d in 'core', 'fm1', 'tools') { New-Item -ItemType Directory -Force "$c\$d" | Out-Null; Copy-Item "$racine\$d\*" "$c\$d" -Recurse -Force }
    $u = New-Object Text.UTF8Encoding $false; $h = "$c\fm1\app.h"
    [IO.File]::WriteAllText($h, [IO.File]::ReadAllText($h, $u).TrimEnd() + "`n#define SITE 1`n#define APP_LOOP 1`nvoid app_loop(void);`n", $u)
    & "$c\fm1\build-fm1.ps1" -Fabrique
    Copy-Item "$c\fm1\build\sinetek.fwsc" "$racine\out\sinetek-site.fwsc" -Force; "$racine\out\sinetek-site.fwsc"; return
}
if ($Fabrique) {
    $env:ZIG_GLOBAL_CACHE_DIR = "$t\cache"; $env:ZIG_LOCAL_CACHE_DIR = "$t\cache-local"
    New-Item -ItemType Directory -Force "$ici\gen", "$racine\out\fm1" | Out-Null
    if (-not (Test-Path "$ici\gen\banque.h")) {
        & "$t\zig-x86_64-windows-0.17.1\zig.exe" cc -O2 -std=c99 "-I$racine\core" -o "$racine\out\banque.exe" "$racine\tools\banque.c" (Get-ChildItem "$racine\core\*.c").FullName
        if ($LASTEXITCODE) { throw 'banque : compilation en echec' }
        & "$racine\out\banque.exe" "$ici\gen\banque.h"
    }
    $env:PYTHONUTF8 = '1'; $env:PYTHONPATH = "$t\pylibs"; $env:PYTHONDONTWRITEBYTECODE = '1'
    if (-not (Test-Path "$ici\gen\anim.h") -or (Get-Item "$ici\gen\anim.h").LastWriteTime -lt (Get-Item "$ici\demarrage.gif").LastWriteTime) {
        & "$t\python\python.exe" "$racine\tools\anim.py" "$ici\demarrage.gif" "$ici\gen\anim.h"
        if ($LASTEXITCODE) { throw 'animation : conversion en echec' }
    }
    $env:FM1B_OPEN_TC = Join-Path (Get-Seul 'pi32v2-llvm') 'bin'; $env:AC79_SDK = "$t\ac79-sdk"
    $log = "$racine\out\fm1\fabrique.log"
    cmd /c "`"$t\python\python.exe`" `"$base\tools\build.py`" `"$ici`" > `"$log`" 2>&1"
    if ($LASTEXITCODE) { Get-Content $log -Tail 40 -Encoding UTF8; throw 'firmware : fabrication en echec' }
    Get-Content $log -Encoding UTF8 | Where-Object { $_ -match '^\s+ok|^package|warning' } | ForEach-Object { $_ -replace [regex]::Escape($racine), '' }
}
if ($Essai) {
    $w = "$racine\out\fm1\$Nom"; New-Item -ItemType Directory -Force "$w\work" | Out-Null
    $env:FM1_BENCH_KEYS = $Touches; $env:FM1_BENCH_NOKEYS = $(if ($Touches) { $null } else { '1' }); $env:FM1_BENCH_PANEL = "$w\ecran.ppm"; $env:FM1_BENCH_WAV = "$w\son.raw"; $env:FM1_BENCH_JSON = "$w\mesure.json"
    $env:FM1_STRICT = $(if ($Strict) { '1' } else { $null })
    $a = @('--fwsc', "$ici\build\sinetek.fwsc", '--bench', $Essai); if ($MHz) { $a += '--mhz', $MHz }; if ($Flash) { $a += '--flash', $Flash }; if ($Puce) { $a += '--flash-chip', $Puce }; $env:FM1_FLASH_CUT = $(if ($Coupe) { $Coupe } else { $null })
    Push-Location $w; $e = Join-Path (Get-Seul 'fm1-emu') 'fm1-live.exe'
    $q = ($a | ForEach-Object { "`"$_`"" }) -join ' '; cmd /c "`"$e`" $q > journal.txt 2>&1"; $code = $LASTEXITCODE; Pop-Location
    Get-Content "$w\journal.txt" | Where-Object { $_ -match 'steady|starved|emulated|EMU|fault|panic' }
    if ($code) { Get-Content "$w\journal.txt" -Tail 15; throw "emulateur : code $code" }
    Add-Type -AssemblyName System.Drawing
    $b = [IO.File]::ReadAllBytes("$w\ecran.ppm"); $h = [Text.Encoding]::ASCII.GetString($b, 0, 20) -split '\s+'; $l = [int]$h[1]; $n = [int]$h[2]; $o = $b.Length - 3 * $l * $n
    for ($i = $o; $i -lt $b.Length; $i += 3) { $x = $b[$i]; $b[$i] = $b[$i + 2]; $b[$i + 2] = $x }
    $img = New-Object Drawing.Bitmap $l, $n, ([Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $d = $img.LockBits((New-Object Drawing.Rectangle 0, 0, $l, $n), 'WriteOnly', $img.PixelFormat)
    for ($y = 0; $y -lt $n; $y++) { [Runtime.InteropServices.Marshal]::Copy($b, $o + 3 * $l * $y, [IntPtr]($d.Scan0.ToInt64() + $d.Stride * $y), 3 * $l) }
    $img.UnlockBits($d); $img.Save("$w\ecran.png"); $img.Dispose(); Remove-Item "$w\ecran.ppm"
    "$w\ecran.png"
}
