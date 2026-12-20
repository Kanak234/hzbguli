@echo off
REM ======================================================================================
REM Hazaribagh Galiz v1.1 "2172" — ONE-CLICK build:  compile -> neon materials -> Shipping -> MSIX
REM WHY: one double-click runs the whole
REM      pipeline in one double-click. Everything stays inside F:\Projects\HazaribaghGaliz.
REM OUTPUT: Store\HazaribaghGaliz_1.1.0.0_x64.msix   LOG: Saved\v11_build_log.txt
REM ======================================================================================
setlocal
set PROJ=F:\Projects\HazaribaghGaliz
set UPROJ=%PROJ%\HazaribaghGaliz.uproject
set LOG=%PROJ%\Saved\v11_build_log.txt

REM ---- 1) Find Unreal Engine 5.8 (common install spots; edit UE_ROOT here if yours differs)
set UE_ROOT=
for %%D in ("C:\Program Files\Epic Games\UE_5.8" "D:\Epic Games\UE_5.8" "F:\Epic Games\UE_5.8" "E:\Epic Games\UE_5.8" "D:\Program Files\Epic Games\UE_5.8" "F:\Program Files\Epic Games\UE_5.8") do (
  if exist "%%~D\Engine\Build\BatchFiles\RunUAT.bat" set UE_ROOT=%%~D
)
if "%UE_ROOT%"=="" (
  echo [ERROR] UE 5.8 not found. Open this .bat in Notepad and set UE_ROOT to your engine folder.
  pause & exit /b 1
)
echo Using engine: %UE_ROOT%
echo ==== v1.1 build %DATE% %TIME% ==== > "%LOG%"

REM ---- 2) Compile the editor module (needed for the commandlet)
echo [1/4] Compiling HazaribaghGalizEditor...
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" HazaribaghGalizEditor Win64 Development -Project="%UPROJ%" -WaitMutex >> "%LOG%" 2>&1
if errorlevel 1 ( echo [FAILED] Compile error. Check the log file %LOG% & pause & exit /b 1 )

REM ---- 3) Generate the new neon materials (MV_NeonCyan/Magenta/Amber/Lime/Beacon)
echo [2/4] Running HGCityBuilder commandlet (neon materials)...
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%UPROJ%" -run=HGCityBuilder -unattended -nop4 -nosplash >> "%LOG%" 2>&1
if errorlevel 1 ( echo [WARN] Commandlet returned an error - game still works with fallback neon. See log. )

REM ---- 4) Build + cook + package Shipping into Build\Windows
echo [3/4] Packaging Shipping build (this takes a while)...
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%UPROJ%" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -iostore -prereqs -archive -archivedirectory="%PROJ%\Build" -nop4 -utf8output >> "%LOG%" 2>&1
if errorlevel 1 ( echo [FAILED] Packaging error. Check the log file %LOG% & pause & exit /b 1 )

REM ---- 5) Pack the Microsoft Store MSIX (v1.1.0.0)
echo [4/4] Building MSIX...
python "%PROJ%\Tools\build_msix.py" >> "%LOG%" 2>&1
if errorlevel 1 ( echo [FAILED] MSIX step. Check the log file %LOG% & pause & exit /b 1 )

echo.
echo DONE:  %PROJ%\Store\HazaribaghGaliz_1.1.0.0_x64.msix
echo Next: test the game, then upload the MSIX in Partner Center.
echo DONE >> "%LOG%"
pause
