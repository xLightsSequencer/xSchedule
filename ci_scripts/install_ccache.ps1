# Puts ccache.exe in .ccache-bin at the top of the checkout and in the PATH, for the Windows builds on GitHub Actions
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
if ($env:GITHUB_PATH) { $dest | Out-File $env:GITHUB_PATH -Append -Encoding utf8 }

# cl.exe only starts the parts of the compiler that do the work, and ccache by itself looks at cl.exe alone. Give it
# one name for all of them, so nothing compiled before an update of Visual Studio is used after it. Both builds use
# the default toolset; the runner has older ones too, and hashing those takes time.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$toolset = (Get-Content "$vs\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
$parts = 'cl.exe', 'c1.dll', 'c1xx.dll', 'c2.dll' | ForEach-Object { Get-Item "$vs\VC\Tools\MSVC\$toolset\bin\Host*\x64\$_" }
if (@($parts).Count -lt 4) { throw "Visual Studio's compiler was not found in '$vs'" }
$check = 'string:' + (($parts | Sort-Object FullName | Get-FileHash -Algorithm SHA256 | ForEach-Object { $_.Hash.Substring(0, 16) }) -join '-')
if ($env:GITHUB_ENV) { "CCACHE_COMPILERCHECK=$check" | Out-File $env:GITHUB_ENV -Append -Encoding ascii }
Write-Host "CCACHE_COMPILERCHECK=$check"
