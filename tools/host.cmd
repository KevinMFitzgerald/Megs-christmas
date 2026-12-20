@echo off
setlocal
if not exist .pio\host mkdir .pio\host
if not defined VSCMD_VER (
  for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCROOT=%%i"
)
if not defined VSCMD_VER call "%VCROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
for /d %%d in (".pio\libdeps\megchristmas\Adafruit GFX Library*") do if exist "%%d\glcdfont.c" set "FONTDIR=%%d"
cl.exe /nologo /EHsc /std:c++17 /O2 /D_CRT_SECURE_NO_WARNINGS /Itests\fakes /Iinclude /I.pio\libdeps\megchristmas\ArduinoJson\src /I"%FONTDIR%" /Fo.pio\host\ %*
