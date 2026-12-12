@echo off
rem Lance Need for Speed III : monte le CD virtuel (NFS3FR.ISO) puis lance le jeu
cd /d "%~dp0"
echo Montage du CD virtuel NFS3FR.ISO...
powershell -NoProfile -ExecutionPolicy Bypass -Command "$p='%~dp0NFS3FR.ISO'; $i=Get-DiskImage -ImagePath $p; if(-not $i.Attached){Mount-DiskImage -ImagePath $p | Out-Null}"
timeout /t 2 /nobreak >nul
start "" "%~dp0NFS3.EXE"
