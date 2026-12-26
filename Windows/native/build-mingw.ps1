$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$out = '../../dist/native'
npm.cmd ci --ignore-scripts --no-audit --no-fund
if ($LASTEXITCODE) { throw 'npm ci failed' }
node bake.cjs $out
if ($LASTEXITCODE) { throw 'Frame generation failed' }
& "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:winexe /platform:x64 /optimize+ /resource:public.xml,public.xml /r:System.Web.Extensions.dll /out:../../dist/native/CatCursor.Update.exe Updater.cs
if ($LASTEXITCODE) { throw 'Updater compilation failed' }
windres app.rc -O coff -o "$out/app.o"
if ($LASTEXITCODE) { throw 'Resources failed' }
# app.rc supplies the DPI manifest. Avoid adding a second one from WinLibs.
(g++ -dumpspecs).Replace('%{!shared:%:if-exists(default-manifest.o%s)}','') | Set-Content "$out/local.specs" -Encoding ascii
g++ "-specs=$out/local.specs" -std=c++17 -O2 -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -static -s -municode -mwindows -DUNICODE -D_UNICODE "-I$out" main.cpp "$out/app.o" -o "$out/CatCursor.exe" -lgdi32 -lole32 -lwindowscodecs -lshcore -luuid -lmsimg32
if ($LASTEXITCODE) { throw 'CatCursor compilation failed' }
Set-Location ../..
