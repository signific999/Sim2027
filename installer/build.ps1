param([string]$dir='build\ContentPreview')
$ErrorActionPreference='Stop'
$csc="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
foreach($target in 'winexe','exe'){
    $name=if($target -eq 'winexe'){'Sim2027-Setup'}else{'Sim2027-Setup-CLI'}
    & $csc /nologo /optimize+ /platform:x64 "/target:$target" "/out:$dir\$name.exe" "/resource:$dir\catalog.xml,catalog.xml" /reference:System.IO.Compression.dll /reference:System.Xml.Linq.dll installer\Setup.cs
    if($LASTEXITCODE){throw 'Installer build failed'}
}
