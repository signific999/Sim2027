# Exercise live HLSL functions with constant inputs. Fail if DXC could not
# evaluate a check or the resulting integer identifies a failed condition.
param([string]$Dxc = "dxc.exe")
$ErrorActionPreference = "Stop"
$shaders = Join-Path $PSScriptRoot "../../shaders"
$test = Join-Path $PSScriptRoot "flora_test.hlsl"
foreach ($reach in -6,0,3) {
    $assembly = & $Dxc -T ps_6_0 -E check -D "INFLUENCE=$reach" -I $shaders $test
    if ($LASTEXITCODE) { throw "Could not compile the flora test" }
    $output = @($assembly | Select-String 'call void @dx.op.storeOutput.i32')
    if ($output.Count -ne 1 -or $output[0] -notmatch ', i32 0\)') {
        throw "Flora test failed with influence $reach at $output"
    }
}
Write-Output "Tree, frond, alpha and displacement checks passed for rotor, idle and wheel sources."
