# SPDX-License-Identifier: MPL-2.0
# Rejoue des gestes dans l'emulateur, trois a la fois, et rassemble les ecrans : out\fm1\planche-<Nom>.png
# Un scenario par ligne : nom | duree en ms | touches (T:ID appuie, T:ID^ relache, T:e0:+3 potard)
param([Parameter(Mandatory)][string]$Scenarios, [string]$Nom = 'pages')
$ErrorActionPreference = 'Stop'
$out = Join-Path (Split-Path $PSScriptRoot) 'out\fm1'
$l = @(Get-Content $Scenarios -Encoding UTF8 | Where-Object { $_ -match '\|' } | ForEach-Object { , ($_ -split '\|' | ForEach-Object { $_.Trim() }) })
$jobs = @()
foreach ($s in $l) {
    while (@($jobs | Where-Object { $_.State -eq 'Running' }).Count -ge 3) { Start-Sleep -Milliseconds 100 }
    $jobs += Start-Job -Name $s[0] { param($p, $s) powershell -NoProfile -ExecutionPolicy Bypass -File $p -Essai $s[1] -Touches $s[2] -Nom $s[0] 2>&1 | Where-Object { $_ -match 'starved|fault|panic|code' } } -ArgumentList "$PSScriptRoot\build-fm1.ps1", $s
}
$jobs | Wait-Job | ForEach-Object { $t = $_.Name; Receive-Job $_ | Where-Object { $_ -notmatch 'starved: 0 ' } | ForEach-Object { "$t : $_" } }
$jobs | Remove-Job
Add-Type -AssemblyName System.Drawing
$col = [Math]::Min(4, $l.Count); $lig = [Math]::Ceiling($l.Count / $col)
$img = New-Object Drawing.Bitmap (250 * $col), ([int](268 * $lig)); $g = [Drawing.Graphics]::FromImage($img); $g.Clear([Drawing.Color]::DimGray); $f = New-Object Drawing.Font 'Consolas', 9; $i = 0
$g.InterpolationMode = 'NearestNeighbor'; $g.PixelOffsetMode = 'Half'
foreach ($s in $l) {
    $x = 250 * ($i % $col) + 5; $y = 268 * [Math]::Floor($i / $col) + 22; $i++
    $g.DrawString($s[0], $f, [Drawing.Brushes]::White, $x, $y - 18)
    $e = [Drawing.Image]::FromFile("$out\$($s[0])\ecran.png")
    $g.DrawImage($e, (New-Object Drawing.Rectangle $x, $y, 240, 240), (New-Object Drawing.Rectangle 370, 42, 480, 480), 'Pixel'); $e.Dispose()
}
$g.Dispose(); $img.Save("$out\planche-$Nom.png"); $img.Dispose(); "$out\planche-$Nom.png"
