# Configures and builds. Output goes to a short path because Windows limits object paths to 260 characters.
#   .\build.ps1                   build everything
#   .\build.ps1 -Install          build, then put the program in bin\
#   .\build.ps1 -Test             build, then run the tests that need only an installed Quake Live
#   .\build.ps1 -Test -Demos dir  also the ones that replay recorded matches (.dm_91) from that folder
param([string]$Out = "$env:LOCALAPPDATA\Temp\qlnext-build", [switch]$Install, [switch]$Test, [string]$Demos = '')
$src = $PSScriptRoot
foreach ($tool in 'cmake', 'ninja', 'g++') {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { Write-Output "BUILD FAILED: $tool was not found"; exit 1 }
}
if (-not (Test-Path "$Out\build.ninja")) { cmake -S $src -B $Out -G Ninja -DCMAKE_BUILD_TYPE=Release | Out-Null }
$log = cmake --build $Out
$code = $LASTEXITCODE
$root = [regex]::Escape(($src -replace '\\', '/') + '/')
$log | Where-Object { $_ -match '(error|warning|undefined reference|FAILED)' } |
    ForEach-Object { $_ -replace $root, '' } | Select-Object -Unique |
    ForEach-Object { if ($_.Length -gt 240) { $_.Substring(0, 240) } else { $_ } }
if ($code -ne 0) { Write-Output "BUILD FAILED ($code)"; exit $code }
Write-Output "build ok -> $Out"
if ($Install) {
    New-Item -ItemType Directory -Force "$src\bin" | Out-Null
    # A running program can be renamed but not overwritten.
    if (Test-Path "$src\bin\qlnext.exe") { Move-Item "$src\bin\qlnext.exe" "$src\bin\qlnext-previous.exe" -Force }
    Copy-Item "$Out\qlnext.exe" "$src\bin\"
    Write-Output "installed -> bin\qlnext.exe"
}
if ($Test) {
    $runs = @(@('test_assets'), @('test_audio'), @('test_ui', "$Out\ui"))
    if ($Demos) {
        $files = (Get-ChildItem $Demos -Filter *.dm_91).FullName
        $runs += , @('test_net', $Demos)
        $runs += , @('test_move', $Demos)
        $runs += , (@('test_view') + $files)
    }
    foreach ($run in $runs) {
        Write-Output "--- $($run[0])"
        $rest = @($run | Select-Object -Skip 1)
        & "$Out\$($run[0]).exe" @rest
        if ($LASTEXITCODE) { $code = 1 }
    }
    exit $code
}
