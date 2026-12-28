# Puts ccache.exe in .ccache-bin at the top of the checkout, for the Windows builds on GitHub Actions
# (the runner image has none). One fixed version, checked against its SHA-256.
$ErrorActionPreference = 'Stop'
$version = '4.14.4'
$sha256 = 'e3084bd3660319dd27d561edb95e33a926b11ca1617985ea50ed8a2ec24fe80e'

$name = "ccache-$version-windows-x86_64"
$dest = Join-Path (Split-Path -Parent $PSScriptRoot) '.ccache-bin'
$zip = Join-Path ([System.IO.Path]::GetTempPath()) "$name.zip"
curl.exe -fsSL --retry 5 --retry-all-errors -o $zip "https://github.com/ccache/ccache/releases/download/v$version/$name.zip"
if ($LASTEXITCODE -ne 0) { throw "ccache download failed ($LASTEXITCODE)" }
if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $sha256) { throw "$name.zip is not the expected file" }
Expand-Archive $zip $dest -Force
Copy-Item "$dest\$name\ccache.exe" $dest -Force
# As cl.exe it stands in for the compiler: msbuild has no other way to put it in front (build_scripts\msw\ccache.props).
New-Item -ItemType Directory -Force "$dest\cl" | Out-Null
Copy-Item "$dest\$name\ccache.exe" "$dest\cl\cl.exe" -Force
& "$dest\ccache.exe" --version | Select-Object -First 1
