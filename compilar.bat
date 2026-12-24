@echo off
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "CMAKE="
set "ISCC="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`) do set "CMAKE=%%i"
if not defined CMAKE goto :sinvs
where git >nul 2>nul || goto :singit

"%CMAKE%" -B build || goto :error
"%CMAKE%" --build build --config Release --parallel || goto :error

for %%d in ("%ProgramFiles(x86)%\Inno Setup 6" "%ProgramFiles%\Inno Setup 7" "%ProgramFiles(x86)%\Inno Setup 7" "%LOCALAPPDATA%\Programs\Inno Setup 6" "%LOCALAPPDATA%\Programs\Inno Setup 7") do if exist "%%~d\ISCC.exe" set "ISCC=%%~d\ISCC.exe"
if not defined ISCC goto :sininno
"%ISCC%" installer.iss || goto :error
echo.
echo LISTO: abre Installer.exe
pause
exit /b 0

:sinvs
echo Falta Visual Studio con "Desarrollo para el escritorio con C++".
goto :fin
:singit
echo Falta Git: https://git-scm.com
goto :fin
:sininno
echo El plugin se ha compilado, pero falta Inno Setup: https://jrsoftware.org/isdl.php
goto :fin
:error
echo Ha fallado. Copia el mensaje de error que aparece arriba.
:fin
pause
exit /b 1
