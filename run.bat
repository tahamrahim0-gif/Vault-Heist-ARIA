@echo off
setlocal
cd /d "%~dp0"
title Vault Heist - build and run

if not exist "assets\.ready" goto unpack
if exist "assets\menu\f0240.jpg" goto ready
:unpack
echo Extracting game assets...
copy /b /y packs\vault.part00+packs\vault.part01+packs\vault.part02+packs\vault.part03+packs\vault.part04+packs\vault.part05+packs\vault.part06+packs\vault.part07 vault-assets.tar.gz >nul || goto buildfail
tar -xzf vault-assets.tar.gz || goto buildfail
del vault-assets.tar.gz
type nul >assets\.ready
:ready

rem ===== 1. compiler: MSYS2 if present (otherwise whatever g++ is already on PATH)
set "MSYS=C:\msys64"
if exist "%MSYS%\ucrt64\bin\g++.exe" set "PATH=%MSYS%\ucrt64\bin;%MSYS%\usr\bin;%PATH%"

if /i "%~1"=="rebuild" del /q vaultheist.exe 2>nul
if exist vaultheist.exe goto run

where g++ >nul 2>nul
if errorlevel 1 (
    echo.
    echo g++ was not found. Install MSYS2 ^(https://www.msys2.org^) or a MinGW g++, then run this again.
    echo.
    pause
    exit /b 1
)

rem ===== 2. find SFML (a folder that contains include\SFML\Graphics.hpp)
rem Put the SFML folder next to this file, or set SFML_DIR, or edit the list below.
set "SFML="
for %%D in ("%SFML_DIR%" "%~dp0SFML" "%~dp0SFML-2.6.1" "%~dp0SFML-2.6.0" "%~dp0SFML-2.5.1" "C:\SFML" "C:\SFML-2.6.1" "C:\SFML-2.5.1" "C:\Libraries\SFML" "%USERPROFILE%\SFML" "%USERPROFILE%\Downloads\SFML-2.6.1") do (
    if not defined SFML if exist "%%~D\include\SFML\Graphics.hpp" set "SFML=%%~D"
)

if defined SFML (
    echo Using SFML from: %SFML%
    echo Building the game ...
    g++ -std=c++17 -O2 main.cpp -o vaultheist.exe -I"%SFML%\include" -L"%SFML%\lib" -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
    if errorlevel 1 (
        echo Building without sound ...
        g++ -std=c++17 -O2 -DVH_NO_AUDIO main.cpp -o vaultheist.exe -I"%SFML%\include" -L"%SFML%\lib" -lsfml-graphics -lsfml-window -lsfml-system
    )
    if errorlevel 1 goto buildfail
    copy /y "%SFML%\bin\*.dll" . >nul 2>nul
    goto run
)

rem ===== 3. no SFML folder: use MSYS2's SFML (installs it once with pacman)
if exist "%MSYS%\usr\bin\pacman.exe" (
    if not exist "%MSYS%\ucrt64\include\SFML\Graphics.hpp" (
        echo Installing SFML with pacman ^(needs internet^) ...
        pacman -S --noconfirm --needed mingw-w64-ucrt-x86_64-sfml
    )
    if exist "%MSYS%\ucrt64\include\SFML\Graphics.hpp" (
        echo Building the game ...
        g++ -std=c++17 -O2 main.cpp -o vaultheist.exe -lsfml-graphics -lsfml-window -lsfml-system -lsfml-audio
        if errorlevel 1 (
            echo Building without sound ...
            g++ -std=c++17 -O2 -DVH_NO_AUDIO main.cpp -o vaultheist.exe -lsfml-graphics -lsfml-window -lsfml-system
        )
        if errorlevel 1 goto buildfail
        goto run
    )
)

echo.
echo ================================================================
echo  SFML was not found.
echo  1. Download SFML 2.6.1 for your compiler from https://www.sfml-dev.org/download/sfml/2.6.1/
echo     (GCC / MinGW version that matches your g++).
echo  2. Unzip it and put the folder next to run.bat, named  SFML
echo     so that this file exists:  SFML\include\SFML\Graphics.hpp
echo  3. Run run.bat again.
echo  Or set the SFML_DIR environment variable to that folder.
echo ================================================================
echo.
pause
exit /b 1

:buildfail
echo.
echo Build failed. Read the errors above.
pause
exit /b 1

:run
echo Starting Vault Heist ...
vaultheist.exe
if errorlevel 1 (
    echo.
    echo The game exited with an error. If a DLL is missing, copy the .dll files from SFML\bin next to vaultheist.exe.
    pause
)
endlocal
