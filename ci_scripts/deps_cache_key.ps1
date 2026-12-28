# Names the cache that Unit_Tests.yml and win_CI.yml keep the Windows dependency bundle in: by its version, by the
# SHA-256 GitHub gives for the file, so a bundle that is replaced under the same version is fetched again, and by the
# script that unpacks it, because the cache holds the unpacked files.
$ErrorActionPreference = 'Stop'
$tag = (Get-Content "$PSScriptRoot\..\xlights\ci_scripts\deps_version.txt" -Raw).Trim()
foreach ($try in 1..3) {
    $json = gh api "repos/xLightsSequencer/xLights-dependencies/releases/tags/$tag"
    if ($LASTEXITCODE -eq 0) { break }
    if ($try -eq 3) { throw "Could not read the $tag release from GitHub" }
    Start-Sleep -Seconds 10
}
$release = $json | ConvertFrom-Json
$digest = ($release.assets | Where-Object { $_.name -eq 'xLights-windows-dependencies-x64.zip' }).digest
if (-not $digest) { throw "GitHub gives no SHA-256 for the $tag bundle" }
$script = (Get-FileHash "$PSScriptRoot\..\xlights\ci_scripts\fetch_dependencies.ps1" -Algorithm SHA256).Hash.Substring(0, 8)
$key = "key=xl-deps-$tag-$($digest -replace '^sha256:')-$script"
if ($env:GITHUB_OUTPUT) { $key | Out-File $env:GITHUB_OUTPUT -Append -Encoding ascii }
Write-Host $key
