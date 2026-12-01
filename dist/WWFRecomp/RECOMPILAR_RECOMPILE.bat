@echo off
rem Recompila el juego desde tus ROMs / Recompiles the game from your ROMs
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build_recomp.ps1" %*
pause
