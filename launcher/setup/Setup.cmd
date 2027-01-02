@echo off
rem Sets the game up without the launcher: puts it together with your disc's files in the folder GauntletDL-Native beside this file.
rem Drop your disc image on this file, or: Setup.cmd "disc.iso" ["game folder"]
setlocal
set "DISC=%~1"
if "%DISC%"=="" set /p "DISC=Path of your disc image (.iso, .gcm or .ciso): "
set "DISC=%DISC:"=%"
if "%~2"=="" (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup\setup.ps1" -Root "%~dp0." -Disc "%DISC%"
) else (
  powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup\setup.ps1" -Root "%~dp0." -Disc "%DISC%" -Data "%~2"
)
pause
