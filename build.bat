@echo off
rem TurkceYama build. Static CRT (/MT) on purpose: the game folder holds the Xbox title's own
rem msvcp140/vcruntime140, which a PC DLL must not pick up.
setlocal
cd /d "%~dp0"
where cl >nul 2>nul
if errorlevel 1 (
  for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VSDIR=%%i
)
if not "%VSDIR%"=="" call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
where cl >nul 2>nul || (echo MSVC not found & exit /b 1)
if not exist out mkdir out
set CF=/nologo /O2 /MT /EHsc /W3 /std:c++17 /utf-8 /D_CRT_SECURE_NO_WARNINGS /Foout\ /Fdout\
lib /nologo /def:sdk\ScriptHookVI.def /machine:x64 /out:out\ScriptHookVI.lib >nul || exit /b 1
cl %CF% /LD /Isdk src\turkce_yama.cpp /Feout\TurkceYama.asi /link /nologo out\ScriptHookVI.lib || exit /b 1
cl %CF% /DTRYAMA_TEST src\turkce_yama.cpp /Feout\turkce_yama_test.exe /link /nologo || exit /b 1
echo BUILD OK
