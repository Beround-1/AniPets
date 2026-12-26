@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
)
set OUT=..\..\dist\native
if not exist "%OUT%" mkdir "%OUT%"
"%SystemRoot%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:winexe /platform:x64 /optimize+ /resource:public.xml,public.xml /r:System.Web.Extensions.dll /out:"%OUT%\CatCursor.Update.exe" Updater.cs || exit /b 1
if /i not "%1"=="quick" (
  call npm ci --no-audit --no-fund || exit /b 1
  node bake.cjs "%OUT%" || exit /b 1
)
rc /nologo /fo "%OUT%\app.res" app.rc || exit /b 1
cl /nologo /O2 /std:c++17 /utf-8 /W4 /EHsc /MT /DUNICODE /D_UNICODE /I"%OUT%" /Fo"%OUT%\main.obj" /Fe"%OUT%\CatCursor.exe" main.cpp "%OUT%\app.res" user32.lib gdi32.lib shell32.lib ole32.lib windowscodecs.lib shcore.lib msimg32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /OPT:REF /OPT:ICF
