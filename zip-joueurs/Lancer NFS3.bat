@echo off
rem NFS3 en ligne : monte le CD virtuel (NFS3FR.ISO) puis lance Need for Speed III.
rem La premiere fois, si le jeu n'est pas encore dans ce dossier, il est copie depuis l'ISO.
cd /d "%~dp0"
if not exist "NFS3FR.ISO" (
  for %%f in (*.iso) do if not exist "NFS3FR.ISO" ren "%%f" "NFS3FR.ISO"
)
if not exist "NFS3FR.ISO" if not exist "NFS3.EXE" (
  echo Mets l'image du jeu NFS3FR.ISO dans ce dossier, a cote de ce fichier, puis relance.
  pause & exit /b 1
)
set LECTEUR=
if exist "NFS3FR.ISO" (
  echo Montage du CD virtuel NFS3FR.ISO...
  for /f %%l in ('powershell -NoProfile -ExecutionPolicy Bypass -Command "$p=(Resolve-Path 'NFS3FR.ISO').Path; $i=Get-DiskImage -ImagePath $p; if(-not $i.Attached){$i=Mount-DiskImage -ImagePath $p -PassThru}; ($i | Get-Volume).DriveLetter"') do set LECTEUR=%%l
)
if not exist "NFS3.EXE" (
  if not defined LECTEUR (
    echo Impossible de monter NFS3FR.ISO.
    pause & exit /b 1
  )
  echo Premier lancement : copie du jeu depuis le CD virtuel, 1 a 2 minutes...
  robocopy "%LECTEUR%:\." "%~dp0." /E /XC /XN /XO /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
  attrib -r "%~dp0*" /s /d >nul 2>&1
  if not exist "NFS3.EXE" (
    echo La copie du jeu a echoue.
    pause & exit /b 1
  )
  echo Jeu installe.
)
echo Le CD virtuel reste monte : ne l'ejecte pas pendant que tu joues.
start "" "%~dp0NFS3.EXE"
