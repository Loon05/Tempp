@echo off
cd /d "%~dp0"
setlocal EnableExtensions DisableDelayedExpansion
set "N=%~1"
if "%N%"=="" set "N=1"
if not "%N%"=="1" if not "%N%"=="2" if not "%N%"=="3" set "N=1"

set "EXEDIR="
if exist "bin\Win32\Release\RadarSim.exe" if exist "bin\Win32\Release\C2Center.exe" set "EXEDIR=bin\Win32\Release"
if not defined EXEDIR if exist "bin\Win32\Debug\RadarSim.exe" if exist "bin\Win32\Debug\C2Center.exe" set "EXEDIR=bin\Win32\Debug"
if not defined EXEDIR if exist "bin\Release\RadarSim.exe" if exist "bin\Release\C2Center.exe" set "EXEDIR=bin\Release"
if not defined EXEDIR if exist "bin\Debug\RadarSim.exe" if exist "bin\Debug\C2Center.exe" set "EXEDIR=bin\Debug"

if not defined EXEDIR (
    echo.
    echo [ERROR] RadarSim.exe and C2Center.exe were not found together in any of:
    echo   bin\Win32\Release
    echo   bin\Win32\Debug
    echo   bin\Release
    echo   bin\Debug
    echo.
    echo Build first, then run this script again:
    echo   MSBuild C2_RADARSIM.sln -p:Configuration=Release -p:Platform=Win32
    echo.
    endlocal & exit /b 1
)

echo Using exe folder: %EXEDIR%
if not exist "run_demo" mkdir "run_demo"

for /L %%K in (1,1,%N%) do (
    if not exist "run_demo\radar%%K" mkdir "run_demo\radar%%K"
    copy /Y "%EXEDIR%\RadarSim.exe" "run_demo\radar%%K\RadarSim.exe" >nul
    call :WRITERADAR %%K
)

if not exist "run_demo\c2" mkdir "run_demo\c2"
copy /Y "%EXEDIR%\C2Center.exe" "run_demo\c2\C2Center.exe" >nul
call :WRITEC2

set "PORTWARN="
netstat -ano | findstr /r /c:":8000 .*LISTENING" >nul
if not errorlevel 1 set "PORTWARN=1"
netstat -ano | findstr /i "UDP" | findstr /c:":8000" >nul
if not errorlevel 1 set "PORTWARN=1"
if defined PORTWARN echo [WARN] Port 8000 appears busy. Continuing anyway.

for /L %%K in (1,1,%N%) do (
    start "RadarSim %%K" /D "%CD%\run_demo\radar%%K" RadarSim.exe
    if %%K LSS %N% ping -n 3 127.0.0.1 >nul
)
ping -n 3 127.0.0.1 >nul
start "C2Center" /D "%CD%\run_demo\c2" C2Center.exe

echo.
echo === Demo started ===
echo Radars: %N%
if "%N%"=="1" echo Ports: 8000
if "%N%"=="2" echo Ports: 8000, 8100
if "%N%"=="3" echo Ports: 8000, 8100, 8200
echo Folder: %CD%\run_demo
echo Close C2Center window first, then close RadarSim windows.
echo Change radar count with: run_in_one.bat 3
echo.
endlocal & exit /b 0

:WRITERADAR
set "K=%~1"
set /a SIC=10+K
set /a PORT=8000+100*(K-1)
if "%K%"=="1" set "LAT=21.03"
if "%K%"=="1" set "LON=105.85"
if "%K%"=="2" set "LAT=20.88"
if "%K%"=="2" set "LON=106.05"
if "%K%"=="3" set "LAT=20.73"
if "%K%"=="3" set "LON=106.25"
set "INI=run_demo\radar%K%\radar.ini"
> "%INI%" echo [Radar]
>> "%INI%" echo SAC=1
>> "%INI%" echo SIC=%SIC%
>> "%INI%" echo Name=Radar-%K%
>> "%INI%" echo BindIp=0.0.0.0
>> "%INI%" echo RequestPort=%PORT%
>> "%INI%" echo AllowedUids=1,2,3,4
>> "%INI%" echo TimeScale=1
>> "%INI%" echo TrackUpdatePeriodSec=5
>> "%INI%" echo ClockOffsetSec=0
>> "%INI%" echo SeedTracks=4
>> "%INI%" echo CenterLat=%LAT%
>> "%INI%" echo CenterLon=%LON%
>> "%INI%" echo RangeKm=0
>> "%INI%" echo BoundLatMin=5
>> "%INI%" echo BoundLatMax=26
>> "%INI%" echo BoundLonMin=102
>> "%INI%" echo BoundLonMax=112
exit /b 0

:WRITEC2
set "C2INI=run_demo\c2\c2center.ini"
> "%C2INI%" echo [Center]
>> "%C2INI%" echo Uid=2
>> "%C2INI%" echo BindIp=0.0.0.0
>> "%C2INI%" echo TimeScale=1
for /L %%J in (1,1,%N%) do call :APPENDRADAR %%J
>> "%C2INI%" echo [View]
>> "%C2INI%" echo CenterLat=21.03
>> "%C2INI%" echo CenterLon=105.85
>> "%C2INI%" echo RangeKm=0
exit /b 0

:APPENDRADAR
set /a PORT=8000+100*(%~1-1)
>> "%C2INI%" echo [Radar%~1]
>> "%C2INI%" echo Name=Radar-%~1
>> "%C2INI%" echo Ip=127.0.0.1
>> "%C2INI%" echo Port=%PORT%
>> "%C2INI%" echo Enabled=1
exit /b 0
