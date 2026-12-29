# SPDX-License-Identifier: MPL-2.0
# Sert la page du labo, et elle seule, sur http://localhost:8791 (8792 pour les essais : la memoire du navigateur y est a part)
param([int]$Port = 8791)
$page = Join-Path (Split-Path $PSScriptRoot) 'out\sinetek-labo.html'
$l = New-Object Net.HttpListener
$l.Prefixes.Add("http://localhost:$Port/")
$l.Start()
"pret : http://localhost:$Port/"
while ($l.IsListening) {
    $c = $l.GetContext()
    if ($c.Request.Url.AbsolutePath -eq '/') {
        $b = [IO.File]::ReadAllBytes($page)
        $c.Response.ContentType = 'text/html; charset=utf-8'
        $c.Response.Headers.Add('Cache-Control', 'no-store')
        $c.Response.OutputStream.Write($b, 0, $b.Length)
    } else { $c.Response.StatusCode = 404 }
    $c.Response.Close()
}
