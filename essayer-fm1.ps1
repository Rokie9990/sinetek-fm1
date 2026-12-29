# SPDX-License-Identifier: MPL-2.0
# Ouvre SINETEK dans l'emulateur FM-1 de ce PC. Avec un fichier de la page web, ses samples et son projet sont d'abord envoyes a
# la FM-1 emulee, par les memes messages USB que ceux de la page, puis sauves. Rien n'est installe sur une vraie machine.
# La memoire de la FM-1 emulee reste dans out\fm1\ma-fm1.bin d'une fois sur l'autre ; celle d'avant l'envoi dans ma-fm1-avant.bin.
param([string]$Projet = '', [switch]$SansFenetre)
$ErrorActionPreference = 'Stop'
$t = Join-Path $env:LOCALAPPDATA 'sinetek-tools'
$emu = (Get-ChildItem "$t\fm1-emu" -Recurse -Filter 'fm1-live.exe' | Select-Object -First 1).FullName
$fw = "$PSScriptRoot\out\sinetek-site.fwsc"      # la version legere, faite pour l'emulateur
$d = "$PSScriptRoot\out\fm1"; $flash = "$d\ma-fm1.bin"; $marque = "$d\ma-fm1.txt"
New-Item -ItemType Directory -Force "$d\work" | Out-Null
$sha = (Get-FileHash $fw -Algorithm SHA256).Hash
if ((Test-Path $flash) -and (-not (Test-Path $marque) -or (Get-Content $marque) -ne $sha)) {
    $vieux = "$d\ma-fm1-$(Get-Date -Format 'yyyyMMdd-HHmmss').bin"; Move-Item $flash $vieux
    "Le firmware a change : la memoire d'avant est gardee dans $vieux"
}
Set-Content $marque $sha -Encoding ascii
if ($Projet) {
    $Projet = (Resolve-Path -LiteralPath $Projet).Path; $m = "$d\envoi.txt"
    $ms, $attendu = & "$t\python\python.exe" "$PSScriptRoot\tools\envoi.py" $Projet $m
    if ($LASTEXITCODE) { throw "$Projet ne vient pas de la page web : utilise ENREGISTRER LE PROJET." }
    if (Test-Path $flash) { Copy-Item $flash "$d\ma-fm1-avant.bin" -Force }
    'Envoi a la FM-1 emulee, une demi-minute au plus...'
    $sauve = [int]$ms + 200
    $env:FM1_USB_SEND = "@$m"; $env:FM1_NO_PLAY = '1'; $env:FM1_BENCH_KEYS = "${sauve}:SAVE,$($sauve + 80):SAVE^"
    Push-Location $d
    try { cmd /c "`"$emu`" --fwsc `"$fw`" --shot $($sauve + 3000) --usb --flash `"$flash`" > envoi.log 2>&1"; $code = $LASTEXITCODE } finally { Pop-Location; $env:FM1_USB_SEND = $env:FM1_NO_PLAY = $env:FM1_BENCH_KEYS = $null }
    foreach ($a in $attendu) { if ($code -or -not (Select-String -Path "$d\envoi.log" -SimpleMatch "usb in:  $a" -Quiet)) { throw "La FM-1 emulee n'a pas tout pris : voir $d\envoi.log" } }
    'Tout est recu et sauve.'
}
if (-not $SansFenetre) { Push-Location $d; cmd /c "start `"`" /b /wait /high `"$emu`" --fwsc `"$fw`" --flash `"$flash`" --latency 60"; Pop-Location }
