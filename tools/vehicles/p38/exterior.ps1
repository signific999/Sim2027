# Run from . (or your repository root) in PowerShell.
# The original files are kept outside the generated asset tree.
param([switch]$Install)
$ErrorActionPreference = "Stop"
$air = 'vehicles/P38'
$stage = "build/p38/exterior"
$blender = "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe"
$tools = 'tools/vehicles/p38'
$vswhere = "\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe"
$vswhere = $env:SystemDrive + $vswhere
$studio = & $vswhere -latest -products * -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$studio) { throw 'Visual Studio 2022 C++ build tools are required' }
if (!(Test-Path "$air/source/paint/liveries/Default/texture.png")) { throw 'Missing original paint masters' }
New-Item -ItemType Directory -Force -Path $stage | Out-Null
& "$studio\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation
& cl.exe /utf-8 /nologo /std:c++20 /EHsc /O2 /fp:fast /openmp /Fo:build\p38\exterior.obj /Fe:build\p38\exterior.exe "$tools/exterior.cpp"
if ($LASTEXITCODE -ne 0) { throw 'Exterior compiler failed' }
$env:OMP_NUM_THREADS = '10'
$names = ([xml](Get-Content "$air/P-38.veh" -Raw)).SelectNodes('//XMLMeshLivery') | ForEach-Object { $_.GetAttribute('Name') }
& .\build\p38\exterior.exe $stage $names
if ($LASTEXITCODE -ne 0) { throw 'Exterior material bake failed' }
foreach ($file in 'p-38-1.blend','P-38.veh','texture.png','P38Wheel.fbx','HUDGlass.fbx','HUDGlass2.fbx') {
    Copy-Item -LiteralPath "$air/$file" -Destination $stage
}
foreach ($dir in 'Airfoils','p-38.fbm','source') {
    New-Item -ItemType Directory -Path "$stage/$dir" -Force | Out-Null
    Get-ChildItem "$air/$dir" -File | Copy-Item -Destination "$stage/$dir"
}
Copy-Item "$air/textures/*" -Destination "$stage/textures" -Exclude 'Airframe_normal.png','Nose*.png'
Copy-Item "$stage/liveries/Default/Nose*.png" -Destination "$stage/textures"
& $blender --background "$stage/p-38-1.blend" --python-exit-code 1 --python "$tools/cockpit.py"
if ($LASTEXITCODE -ne 0) { throw 'Blender export failed' }
python "$tools/verify.py" --root $stage
if ($LASTEXITCODE -ne 0) { throw 'Staging validation failed' }
if ($Install) {
    foreach ($id in $names) {
        foreach ($file in 'texture.png','texture_orm.png','Nose.png','Nose_orm.png') {
            Copy-Item -LiteralPath "$stage/liveries/$id/$file" -Destination "$air/liveries/$id"
        }
    }
    foreach ($path in 'textures/Nose.png','textures/Nose_orm.png','textures/Nose_normal.png','textures/Airframe_normal.png','P38-detail.fbx','p-38.fbx','P-38-VR.blend') {
        Copy-Item -LiteralPath "$stage/$path" -Destination "$air/$path"
    }
    python "$tools/verify.py"
    if ($LASTEXITCODE -ne 0) { throw 'Installed vehicle validation failed' }
}
