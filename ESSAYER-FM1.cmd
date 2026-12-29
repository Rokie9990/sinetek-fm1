@echo off
rem Double-clic : ouvre la FM-1 emulee. Fichier de projet depose dessus : y envoie d'abord ses samples.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0essayer-fm1.ps1" -Projet "%~1"
if errorlevel 1 pause
