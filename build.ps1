# SPDX-License-Identifier: MPL-2.0
# SINETEK, labo de sons : -Setup (Zig), -Test (tests en parallele), -Golden (empreintes), -Wav, -Demo (boucles), -Morceau (trois minutes), -Kicks (les kicks gras : mesures et WAV), -Subs (les subs dub), -Bench, -Web
param([switch]$Setup, [switch]$Test, [switch]$Golden, [switch]$Wav, [switch]$Demo, [switch]$Morceau, [switch]$Kicks, [switch]$Subs, [switch]$Bench, [switch]$Web)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = $PSScriptRoot
$tools = Join-Path $env:LOCALAPPDATA 'sinetek-tools'
$zig = Join-Path $tools 'zig-x86_64-windows-0.17.1\zig.exe'
$out = Join-Path $root 'out'
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $tools 'cache'
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $tools 'cache-local'
New-Item -ItemType Directory -Force $out | Out-Null

function Install-Zig {
    if (Test-Path $zig) { return }
    New-Item -ItemType Directory -Force $tools | Out-Null
    $zip = Join-Path $tools 'zig.zip'
    curl.exe -sSL --fail -o $zip 'https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip'
    if ($LASTEXITCODE) { throw 'Telechargement de Zig impossible' }
    $sha = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLower()
    if ($sha -ne 'b03f477a1943673e02aca0f570e8030dffd536ce1f45cbc4d3326ec31159562e') { throw "Zig : SHA-256 inattendu $sha" }
    tar.exe -xf $zip -C $tools
    Remove-Item $zip -Confirm:$false
}
function Invoke-Cc([string[]]$CcArgs) {
    $ErrorActionPreference = 'Continue'
    & $zig cc @CcArgs
    if ($LASTEXITCODE) { throw "Compilation en echec ($LASTEXITCODE)" }
}
function Get-Sources([string]$Dir, [string]$Filter) {
    Get-ChildItem (Join-Path $root $Dir) -Filter $Filter -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName }
}
$inc = "-I$(Join-Path $root 'core')"

if ($Setup) { Install-Zig; "zig $(& $zig version)" }
if (-not (Test-Path $zig)) { throw 'Zig absent : lancer .\build.ps1 -Setup' }

if ($Test) {
    $exe = Join-Path $out 'test.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', '-Werror', '-fsanitize=undefined', $inc, '-o', $exe) + @(Get-Sources 'tests' 'test_*.c') + @(Get-Sources 'core' '*.c'))
    $gold = Join-Path $root 'tests\golden.txt'
    if ($Golden) { & $exe --golden $gold; if ($LASTEXITCODE) { throw 'Empreintes non ecrites' } }
    $jobs = foreach ($s in (& $exe --list)) {
        $log = Join-Path $out "test-$s.log"
        $p = Start-Process $exe -ArgumentList $s, "`"$gold`"" -NoNewWindow -PassThru -RedirectStandardOutput $log -RedirectStandardError "$log.err"
        $null = $p.Handle
        [pscustomobject]@{ Name = $s; P = $p; Log = $log }
    }
    $bad = 0
    foreach ($j in $jobs) {
        $j.P.WaitForExit()
        if ($j.P.ExitCode) { $bad++ }
        Get-Content $j.Log, "$($j.Log).err"
        if ($j.P.ExitCode) { "$($j.Name) ECHEC (code $($j.P.ExitCode))" }
    }
    if ($bad) { throw "$bad suite(s) en echec" }
    "TOUT EST VERT : $(@($jobs).Count) suites"
}
if ($Wav) {
    $exe = Join-Path $out 'render.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\render.c')) + @(Get-Sources 'core' '*.c'))
    New-Item -ItemType Directory -Force (Join-Path $out 'wav') | Out-Null
    & $exe (Join-Path $out 'wav')
    if ($LASTEXITCODE) { throw 'Rendu WAV en echec' }
}
if ($Demo) {
    $exe = Join-Path $out 'demo.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\demo.c')) + @(Get-Sources 'core' '*.c'))
    New-Item -ItemType Directory -Force (Join-Path $out 'wav') | Out-Null
    & $exe (Join-Path $out 'wav')
    if ($LASTEXITCODE) { throw 'Rendu des boucles en echec' }
}
if ($Morceau) {
    $exe = Join-Path $out 'morceau.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\morceau.c')) + @(Get-Sources 'core' '*.c'))
    New-Item -ItemType Directory -Force (Join-Path $out 'wav') | Out-Null
    & $exe (Join-Path $out 'wav')
    if ($LASTEXITCODE) { throw 'Rendu du morceau en echec' }
    $exe = Join-Path $out 'samples.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\samples.c')) + @(Get-Sources 'core' '*.c'))
    & $exe (Join-Path $out 'wav')
    if ($LASTEXITCODE) { throw 'Rendu des samples en echec' }
    $exe = Join-Path $out 'live.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\live.c')) + @(Get-Sources 'core' '*.c'))
    & $exe (Join-Path $out 'wav')
    if ($LASTEXITCODE) { throw 'Rendu du live en echec' }
}
if ($Kicks) {
    $exe = Join-Path $out 'kicks.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\kicks.c')) + @(Get-Sources 'core' '*.c'))
    New-Item -ItemType Directory -Force (Join-Path $out 'kicks') | Out-Null
    & $exe (Join-Path $out 'kicks')
    if ($LASTEXITCODE) { throw 'Rendu des kicks en echec' }
}
if ($Subs) {
    $exe = Join-Path $out 'subs.exe'
    Invoke-Cc (@('-O2', '-std=c99', '-Wall', $inc, '-o', $exe, (Join-Path $root 'tools\subs.c')) + @(Get-Sources 'core' '*.c'))
    New-Item -ItemType Directory -Force (Join-Path $out 'subs') | Out-Null
    & $exe (Join-Path $out 'subs')
    if ($LASTEXITCODE) { throw 'Rendu des subs en echec' }
}
if ($Bench) {
    $exe = Join-Path $out 'bench.exe'
    Invoke-Cc (@('-O2', '-std=gnu99', '-w', $inc, '-o', $exe, (Join-Path $root 'tools\bench.c'), (Join-Path $root 'tools\bench_ref.c')) + @(Get-Sources 'core' '*.c'))
    & $exe
}
if ($Web) {
    $wasm = Join-Path $out 'lab.wasm'
    Invoke-Cc (@('-target', 'wasm32-freestanding', '-O2', '-std=c99', '-Wall', '-nostdlib', '-Wl,--no-entry', '-Wl,--export-dynamic', '-fvisibility=hidden', '-DLAB_WASM', $inc, '-o', $wasm) + @(Get-Sources 'core' '*.c'))
    $utf8 = New-Object System.Text.UTF8Encoding $false
    $read = { param($n) [IO.File]::ReadAllText((Join-Path $root "web\$n"), $utf8) }
    $html = (& $read 'lab.html').Replace('/*@SEQCSS@*/', (& $read 'seq.css')).Replace('<!--@SEQHTML@-->', ((& $read 'seq.html') -split '<!--@BAS@-->')[0]).Replace('<!--@SEQHTML2@-->', ((& $read 'seq.html') -split '<!--@BAS@-->')[1]).Replace('/*@WORKLET@*/', (& $read 'worklet.js')).Replace('/*@UI@*/', (& $read 'ui.js').Replace('/*@SEQ@*/', ((& $read 'seq.js') + (& $read 'smp.js') + (& $read 'usb.js') + (& $read 'live.js')))).Replace('@WASM@', [Convert]::ToBase64String([IO.File]::ReadAllBytes($wasm)))
    $dst = Join-Path $out 'sinetek-labo.html'
    [IO.File]::WriteAllText($dst, $html, $utf8)
    "$dst : $([math]::Round((Get-Item $dst).Length / 1KB)) Ko"
}
