# Run from the repository root. Outputs under build-earth are disposable.
param(
    [ValidateSet("quick","matrix","approach","windows","forecast")][string]$Suite="quick",
    [ValidateRange(0,262144)][int]$Budget=0
)
$ErrorActionPreference="Stop"
$exe=".\build-earth\Release\Sim2027.exe"
if (!(Test-Path $exe)) { throw "Build Sim2027 in build-earth first" }
if ($Budget -and $Budget -lt 1024) { throw "Use at least 1024 MiB" }
python tools/diagnostics/earth_replay.py $Suite
if ($LASTEXITCODE) { throw "Route generation failed" }
$route="build-earth/$Suite.route"
Copy-Item build-earth/earth.route $route -Force
$expected=(Get-Content $route).Count
foreach ($name in "classic","shared") {
    $options=@("--earth-renderer",$name)
    if ($Budget -and $name -eq "shared") { $options+=@("--earth-budget",$Budget) }
    & $exe @options --earth-route $route
    if ($LASTEXITCODE) { throw "$name replay failed" }
    $rows=Import-Csv "build-earth/$name/frames.csv"
    if ($rows.Count -ne $expected) { throw "Incomplete $name replay" }
    if ($name -eq "shared" -and $Budget -and ($rows | Where-Object { [double]$_.policy_mib -gt $Budget })) {
        throw "Policy budget was ignored"
    }
}
python tools/diagnostics/earth_replay.py compare
if ($LASTEXITCODE) { throw "Earth comparison failed" }
Write-Output "Open build-earth/comparison.html. Archive this report before running another suite."
