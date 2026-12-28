# Names the cache that Unit_Tests.yml and win_CI.yml keep the Windows dependency bundle in: by its version and by the
# SHA-256 GitHub gives for the file, so a bundle that is replaced under the same version is fetched again.
$ErrorActionPreference = 'Stop'
$tag = (Get-Content "$PSScriptRoot\..\xlights\ci_scripts\deps_version.txt" -Raw).Trim()
$release = gh api "repos/xLightsSequencer/xLights-dependencies/releases/tags/$tag" | ConvertFrom-Json
$digest = ($release.assets | Where-Object { $_.name -eq 'xLights-windows-dependencies-x64.zip' }).digest
if (-not $digest) { throw "GitHub gives no SHA-256 for the $tag bundle" }
$key = "key=xl-deps-$tag-$($digest -replace '^sha256:')"
if ($env:GITHUB_OUTPUT) { $key | Out-File $env:GITHUB_OUTPUT -Append -Encoding ascii }
Write-Host $key
