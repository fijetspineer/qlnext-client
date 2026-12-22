# Builds the program and packs it for a release: dist\qlnext-<version>.zip
param([string]$Out = "$env:LOCALAPPDATA\Temp\qlnext-build")
$root = Split-Path $PSScriptRoot
$version = [regex]::Match([IO.File]::ReadAllText("$root\CMakeLists.txt"), 'VERSION (\d+\.\d+\.\d+) LANGUAGES').Groups[1].Value
& "$root\build.ps1" -Out $Out
if ($LASTEXITCODE) { exit 1 }
# Nothing about the computer it was built on may end up in the download.
$text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$Out\qlnext.exe"))
foreach ($private in $env:USERNAME, $env:COMPUTERNAME, $root, ($root -replace '\\', '/')) {
    if ($private -and $private.Length -gt 3 -and $text.Contains($private)) {
        Write-Output "STOPPED: the program contains '$private'"
        exit 1
    }
}
$stage = "$Out\release\qlnext-$version"
if (Test-Path "$Out\release") { Remove-Item "$Out\release" -Recurse -Force }
New-Item -ItemType Directory -Force $stage, "$root\dist" | Out-Null
Copy-Item "$Out\qlnext.exe", "$root\LICENSE" $stage
Copy-Item "$root\README.md" "$stage\README.txt"
Compress-Archive $stage "$root\dist\qlnext-$version.zip" -Force
Write-Output "packed -> dist\qlnext-$version.zip"
