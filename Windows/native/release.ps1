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
$zip = "$out\AniPets-Windows-x64.zip"
Compress-Archive -Path $exe,$helper,LICENSE,README.md -DestinationPath $zip -Force
& "$PSScriptRoot\check-release.ps1" -Directory $out
if ($Publish) {
    $repo = 'Beround-1/AniPets'
    $legacy = 'Beround-1/CatCursor'
    $head = git rev-parse HEAD
    if (!$head -or (git status --porcelain)) { throw 'Commit all changes before publishing.' }
    foreach ($target in @($repo,$legacy)) {
        $remote = gh api "repos/$target/commits/main" --jq .sha
        if ($LASTEXITCODE -or $head -ne $remote) {
            throw "Push main to $target before publishing."
        }
    }
    gh release create $tag $exe "$exe.sig" $zip --repo $repo --target $head --latest --title "AniPets $version (Windows x64, RU)" --notes-file RELEASE.md
    if ($LASTEXITCODE) { throw 'Release failed' }
    # Keep the old updater and direct download URLs working.
    $mirror = Join-Path $out 'compat'
    New-Item -ItemType Directory -Path $mirror -Force | Out-Null
    Copy-Item $exe "$mirror\CatCursor.exe" -Force
    Copy-Item "$exe.sig" "$mirror\CatCursor.exe.sig" -Force
    Copy-Item $zip "$mirror\CatCursor-Windows-x64.zip" -Force
    gh release create $tag "$mirror\CatCursor.exe" "$mirror\CatCursor.exe.sig" "$mirror\CatCursor-Windows-x64.zip" --repo $legacy --target $head --latest --title "AniPets $version" --notes-file RELEASE.md
    if ($LASTEXITCODE) { throw 'Primary release published. Compatibility mirror failed.' }
}
