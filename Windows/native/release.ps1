[CmdletBinding()]
param([switch]$Publish)
$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot\..\.."
$out = Join-Path $PWD 'dist\native'
$exe = "$out\AniPets.exe"
$helper = "$out\AniPets.Update.exe"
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
$test = Start-Process -FilePath $helper -ArgumentList 'verify AniPets.exe AniPets.exe.sig' -WorkingDirectory $out -WindowStyle Hidden -Wait -PassThru
if ($test.ExitCode -ne 0) { throw 'Signature verification failed' }
$zip = "$out\AniPets-Windows-x64.zip"
Compress-Archive -Path $exe,$helper,LICENSE,README.md -DestinationPath $zip -Force
if ($Publish) {
    $repo = 'Beround-1/AniPets'
    $head = git rev-parse HEAD
    $remote = gh api "repos/$repo/commits/main" --jq .sha
    if (!$head -or $head -ne $remote -or (git status --porcelain)) {
        throw 'Push clean sources to main before publishing'
    }
    gh release create $tag $exe "$exe.sig" $zip --repo $repo --target $head --latest --title "AniPets $version (Windows x64, RU)" --notes-file RELEASE.md
    if ($LASTEXITCODE) { throw 'Release failed' }
    # Older updaters look for these two filenames at the original address.
    $legacy = 'Beround-1/CatCursor'
    $mirror = Join-Path $out 'compat'
    New-Item -ItemType Directory -Path $mirror -Force | Out-Null
    Copy-Item $exe "$mirror\CatCursor.exe" -Force
    Copy-Item "$exe.sig" "$mirror\CatCursor.exe.sig" -Force
    $legacyHead = gh api "repos/$legacy/commits/main" --jq .sha
    if ($LASTEXITCODE -or $legacyHead -ne $head) {
        throw 'Primary release published. Sync the compatibility repository before mirroring.'
    }
    gh release create $tag "$mirror\CatCursor.exe" "$mirror\CatCursor.exe.sig" --repo $legacy --target $head --latest --title "AniPets $version" --notes-file RELEASE.md
    if ($LASTEXITCODE) { throw 'Primary release published. Compatibility mirror failed.' }
}
