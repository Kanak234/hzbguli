@echo off
setlocal
rem Hazaribagh Galiz 2.0.1.0: Shipping build -> Microsoft Store MSIX. Nothing is uploaded by this file.
cd /d "%~dp0"
set "UE=C:\Program Files\Epic Games\UE_5.8"
set "OUT=%~dp0Build\Win64_v2_0_1_Shipping"
set "MSIX=%~dp0Store\HazaribaghGaliz_2.0.1.0_x64.msix"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" goto noue
if not exist "%~dp0Temp" mkdir "%~dp0Temp"
rem Start from an empty output folder, so no old file or save data can end up in the Store package.
if exist "%OUT%" rmdir /s /q "%OUT%"
echo [1/2] Shipping build ban raha hai. Isme kuch minute lagenge, window band mat karna...
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0HazaribaghGaliz.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -cook -allmaps -build -stage -pak -archive -archivedirectory="%OUT%" -unattended -utf8output -nocompileeditor > "%~dp0Temp\store_2_0_1_build.log" 2>&1
if errorlevel 1 goto failed
echo [2/2] MSIX ban raha hai...
python "%~dp0Tools\build_msix.py" > "%~dp0Temp\store_2_0_1_msix.log" 2>&1
if errorlevel 1 goto failed
if not exist "%MSIX%" goto failed
echo.
echo HO GAYA: Store\HazaribaghGaliz_2.0.1.0_x64.msix
explorer /select,"%MSIX%"
pause
exit /b 0
:noue
echo Unreal Engine 5.8 nahi mila.
pause
exit /b 1
:failed
echo.
echo FAIL hua. Claude ko bolo "build fail hua". Logs Temp folder mein hain.
pause
exit /b 1
