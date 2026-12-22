@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "DOTNET_CLI_TELEMETRY_OPTOUT=1"
set "DOTNET_CLI_WORKLOAD_UPDATE_NOTIFY_DISABLE=1"
set "DOTNET_NOLOGO=1"
set "BUILD=%TEMP%\FrontierOffline-%RANDOM%-%RANDOM%"
if exist "%BUILD%" goto error
echo Project Frontier - lokalna kopia i kontrola zapisu edytora Unity.
echo Bez zmiany gry, bez nicku, bez uruchamiania silnika.
echo Najpierw zakoncz Play w Unity.
dotnet build FrontierOffline.csproj --artifacts-path "%BUILD%" -c Release --disable-build-servers --nologo -v:q || goto error
dotnet "%BUILD%\bin\FrontierOffline\release\FrontierOffline.dll" --copy "..\..\Content\FrontierData\Campaign.json" || goto error
pause
exit /b 0
:error
echo Nie ukonczono kontroli. Nie wykonano importu do gry.
pause
exit /b 1
