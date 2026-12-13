@echo off
rem NFS3 en ligne : monte le CD virtuel (NFS3FR.ISO) puis lance Need for Speed III
cd /d "%~dp0"
if not exist "%~dp0NFS3.EXE" (
  echo NFS3.EXE est introuvable : copie ces fichiers dans le dossier du jeu.
  pause & exit /b 1
)
if exist "%~dp0NFS3FR.ISO" (
  echo Montage du CD virtuel NFS3FR.ISO...
  powershell -NoProfile -ExecutionPolicy Bypass -Command "$p='%~dp0NFS3FR.ISO'; $i=Get-DiskImage -ImagePath $p; if(-not $i.Attached){Mount-DiskImage -ImagePath $p | Out-Null}"
  timeout /t 2 /nobreak >nul
) else (
  echo Pas de NFS3FR.ISO dans le dossier : le jeu demande son CD, mets-le dans le lecteur.
  timeout /t 3 /nobreak >nul
)
echo Le CD virtuel reste monte : ne l'ejecte pas pendant que tu joues.
start "" "%~dp0NFS3.EXE"