[CmdletBinding()]
param([switch]$Publish)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot\..\.."
$out = Join-Path $PWD 'dist\native'
$exe = "$out\CatCursor.exe"
$helper = "$out\CatCursor.Update.exe"
$version = (Get-Item $exe).VersionInfo.ProductVersion
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Use version X.Y.Z' }
$tag = "v$version"
$key = [Security.Cryptography.CngKey]::Open('Beround-1.CatCursor.Release')
$rsa = [Security.Cryptography.RSACng]::new($key)
try {
    $signature = $rsa.SignData([IO.File]::ReadAllBytes($exe),
        [Security.Cryptography.HashAlgorithmName]::SHA256,
        [Security.Cryptography.RSASignaturePadding]::Pkcs1)
    [IO.File]::WriteAllBytes("$exe.sig", $signature)
} finally {
    $rsa.Dispose()
    $key.Dispose()
}
$test = Start-Process -FilePath $helper -ArgumentList 'verify CatCursor.exe CatCursor.exe.sig' -WorkingDirectory $out -WindowStyle Hidden -Wait -PassThru
if ($test.ExitCode -ne 0) { throw 'Signature verification failed' }
$zip = "$out\CatCursor-Windows-x64.zip"
Compress-Archive -Path $exe,$helper,LICENSE -DestinationPath $zip -Force
if ($Publish) {
    $repo = 'Beround-1/CatCursor'
    $head = git rev-parse HEAD
    $remote = gh api "repos/$repo/commits/main" --jq .sha
    if (!$head -or $head -ne $remote -or (git status --porcelain)) {
        throw 'Push clean sources to main before publishing'
    }
    gh release create $tag $exe "$exe.sig" $zip --repo $repo --target $head --latest --title "CatCursor $version (Windows x64, RU)" --generate-notes
    if ($LASTEXITCODE) { throw 'Release failed' }
}
