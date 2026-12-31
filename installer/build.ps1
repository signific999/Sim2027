param(
    [string]$dir='build\ContentPreview',
    [long]$Sequence=0,
    [int]$ManagerVersion=1,
    [string]$CertificateThumbprint='',
    [switch]$TestChannel,
    [Security.Cryptography.RSA]$TestKey=$null
)
$ErrorActionPreference='Stop'
$csc="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$dir=(Resolve-Path -LiteralPath $dir).Path
$catalog=Join-Path $dir 'catalog.xml'
$channel=Join-Path $dir 'channel.xml'
$feed=Join-Path $dir 'Sim2027-Update.dat'
$key=$null
$flags='/define:CONTENT_MANAGER'
if($Sequence -lt 0 -or $ManagerVersion -lt 1){throw 'Invalid version'}
if($TestChannel){
    if($CertificateThumbprint -or !(Test-Path "$dir\fixture\test-only")){throw 'Use isolated test output'}
    $flags='/define:CONTENT_MANAGER;MANAGER_TEST'
    if(!$TestKey){throw 'Tests must supply an ephemeral key'}
    $key=$TestKey
}elseif($CertificateThumbprint){
    if($CertificateThumbprint -notmatch '^[a-fA-F0-9]{40}$'){throw 'Expected signing certificate thumbprint'}
    Import-Module "$PSHOME\Modules\Microsoft.PowerShell.Security\Microsoft.PowerShell.Security.psd1"
    $cert=Get-Item -LiteralPath "Cert:\CurrentUser\My\$CertificateThumbprint"
    $pinned=New-Object System.Security.Cryptography.X509Certificates.X509Certificate2("$PSScriptRoot\Sim2027-Release.cer")
    if($pinned.Thumbprint -ne $cert.Thumbprint){throw 'Wrong signing certificate for Sim2027'}
    $key=[System.Security.Cryptography.X509Certificates.RSACertificateExtensions]::GetRSAPrivateKey($cert)
    if(!$key -or $key.KeySize -lt 3072){throw 'Use a dedicated RSA signing certificate of at least 3072 bits'}
}
if($key -and $Sequence -lt 1){throw 'Signed releases need an increasing Sequence'}
if(!$key -and (Test-Path $feed)){throw 'Use a separate output directory for offline builds'}
$utf8=New-Object System.Text.UTF8Encoding($false)
$pub=if($key){$key.ToXmlString($false)}else{''}
[IO.File]::WriteAllText($channel,"<channel sequence='$Sequence' manager='$ManagerVersion'>$pub</channel>",$utf8)
foreach($target in 'winexe','exe'){
    $name=if($target -eq 'winexe'){'Sim2027-Setup'}else{'Sim2027-Setup-CLI'}
    & $csc /nologo /optimize+ /platform:x64 $flags "/target:$target" "/out:$dir\$name.exe" "/resource:$catalog,catalog.xml" "/resource:$channel,channel.xml" /reference:System.IO.Compression.dll /reference:System.Xml.Linq.dll "$PSScriptRoot\Setup.cs" "$PSScriptRoot\Updates.cs"
    if($LASTEXITCODE){throw 'Installer build failed'}
    if($CertificateThumbprint){
        $signed=Set-AuthenticodeSignature -LiteralPath "$dir\$name.exe" -Certificate $cert -HashAlgorithm SHA256
        $actual=Get-AuthenticodeSignature -LiteralPath "$dir\$name.exe"
        if($actual.SignerCertificate.Thumbprint -ne $cert.Thumbprint -or $actual.Status -in 'NotSigned','HashMismatch'){
            throw "Installer signature failed: $($signed.StatusMessage)"
        }
        Write-Host "$name.exe signed by $($actual.SignerCertificate.Thumbprint) ($($actual.Status))"
    }
}
if($key){
    $sha=[Security.Cryptography.SHA256]::Create()
    try{$hash=[BitConverter]::ToString($sha.ComputeHash([IO.File]::ReadAllBytes("$dir\Sim2027-Setup.exe"))).Replace('-','').ToLowerInvariant()}finally{$sha.Dispose()}
    $doc=[xml][IO.File]::ReadAllText($catalog)
    $payload=$utf8.GetBytes("<release sequence='$Sequence' manager='$ManagerVersion' sha='$hash'>"+$doc.DocumentElement.OuterXml+'</release>')
    $signature=$key.SignData($payload,[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.RSASignaturePadding]::Pkcs1)
    $head=$utf8.GetBytes([Convert]::ToBase64String($signature)+"`n")
    [IO.File]::WriteAllBytes($feed,[byte[]]($head+$payload))
    if(!$TestChannel){$key.Dispose()}
}
