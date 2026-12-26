[CmdletBinding()]
param([string]$Directory = (Join-Path $PSScriptRoot '..\..\dist\native'))
$ErrorActionPreference = 'Stop'
$out = (Resolve-Path $Directory).Path
$exe = Join-Path $out 'AniPets.exe'
$helper = Join-Path $out 'AniPets.Update.exe'
$zip = Join-Path $out 'AniPets-Windows-x64.zip'
$info = (Get-Item $exe).VersionInfo
if ($info.ProductName -ne 'AniPets' -or $info.ProductVersion -notmatch '^\d+\.\d+\.\d+$') {
    throw 'Invalid product name or version.'
}
$limit = 134217728
if ((Get-Item $exe).Length -gt $limit) { throw 'Executable exceeds the updater size limit.' }
$check = Start-Process -FilePath $helper -WorkingDirectory $out -ArgumentList 'verify AniPets.exe AniPets.exe.sig' -WindowStyle Hidden -Wait -PassThru
if ($check.ExitCode -ne 0) { throw 'Invalid update signature.' }
$files = @{
    'AniPets.exe' = $exe
    'AniPets.Update.exe' = $helper
    'README.md' = Join-Path $PSScriptRoot '..\..\README.md'
    'LICENSE' = Join-Path $PSScriptRoot '..\..\LICENSE'
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    foreach ($entry in $archive.Entries) {
        $name = $entry.FullName
        if ($files.Keys -cnotcontains $name) { throw "Unexpected or duplicate file: $name" }
        $stream = $entry.Open()
        try { $hash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
        finally { $stream.Dispose() }
        if ($hash -ne (Get-FileHash -LiteralPath $files[$name] -Algorithm SHA256).Hash) {
            throw "Archive mismatch: $name"
        }
        $files.Remove($name)
    }
    if ($files.Count) { throw "Missing files: $($files.Keys -join ', ')" }
} finally { $archive.Dispose() }
Write-Host "AniPets $($info.ProductVersion): signature, size and archive contents verified."
