# Installe Need for Speed III a partir du telechargement d'Abandonware France (NFS3FR.ISO ou son .7z),
# dans le dossier ou se trouve ce script, puis ajoute NFS3 en ligne (deja dans ce dossier).
param([switch]$SansRaccourci)
$ErrorActionPreference = 'Stop'
$d = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location -LiteralPath $d
function Fin($t, $ok) { Write-Host ""; Write-Host $t -ForegroundColor ($(if ($ok) { 'Green' } else { 'Red' })); Write-Host ""; Read-Host "Appuie sur Entree pour fermer" | Out-Null; exit ([int](-not $ok)) }

Write-Host "=== Installation de Need for Speed III + NFS3 en ligne ===" -ForegroundColor Cyan
Write-Host "Dossier : $d"

if (-not (Test-Path -LiteralPath (Join-Path $d 'NFS3.EXE'))) {
    # 1. l'image du CD : NFS3FR.ISO, sinon on la sort du .7z telecharge
    $iso = Get-ChildItem -LiteralPath $d -Filter *.iso | Select-Object -First 1
    if (-not $iso) {
        $sz = Get-ChildItem -LiteralPath $d -Filter *.7z | Select-Object -First 1
        if (-not $sz) { Fin "Je ne trouve ni NFS3FR.ISO ni le fichier .7z telecharge sur Abandonware France.`nMets-le dans ce dossier, puis relance INSTALLER.bat." $false }
        Write-Host "Decompression de $($sz.Name) (1 a 2 minutes)..."
        & tar.exe -xf $sz.FullName -C $d 2>$null
        $iso = Get-ChildItem -LiteralPath $d -Filter *.iso | Select-Object -First 1
        if (-not $iso) { Fin "Windows n'a pas su ouvrir le .7z.`nFais clic droit dessus > Extraire tout (ou utilise 7-Zip) dans ce dossier, puis relance INSTALLER.bat." $false }
    }
    if ($iso.Name -ne 'NFS3FR.ISO') { Rename-Item -LiteralPath $iso.FullName 'NFS3FR.ISO'; $iso = Get-Item -LiteralPath (Join-Path $d 'NFS3FR.ISO') }

    # 2. copie du jeu depuis le CD
    Write-Host "Copie du jeu depuis le CD virtuel (1 a 2 minutes)..."
    & tar.exe -xf $iso.FullName -C $d 2>$null
    if (-not (Test-Path -LiteralPath (Join-Path $d 'NFS3.EXE'))) {
        $img = Mount-DiskImage -ImagePath $iso.FullName -PassThru
        try {
            $l = ($img | Get-Volume).DriveLetter
            Copy-Item -Path "$($l):\*" -Destination $d -Recurse -Force
        } finally { Dismount-DiskImage -ImagePath $iso.FullName | Out-Null }
    }
    if (-not (Test-Path -LiteralPath (Join-Path $d 'NFS3.EXE'))) { Fin "La copie du jeu depuis NFS3FR.ISO a echoue." $false }
}

# 3. les fichiers venant d'un CD sont en lecture seule : le jeu ne pourrait pas sauvegarder
Get-ChildItem -LiteralPath $d -Recurse -File | Where-Object { $_.IsReadOnly } | ForEach-Object { $_.IsReadOnly = $false }

# 4. install.win : la langue et les dossiers du jeu (normalement ecrit par l'installation d'origine)
$w = "french","local",".\GameData\",".\GameData\Tracks\",".\GameData\Tracks\Tutor\",".\GameData\CarModel\",".\GameData\Render\pc\",
     ".\GameData\DashHud\",".\GameData\Audio\pc\",".\GameData\Audio\SFX\",".\GameData\Audio\Speech\English\",".\GameData\Audio\Speech\German\",
     ".\GameData\Audio\Speech\French\",".\GameData\Audio\Speech\French\",".\GameData\Audio\Speech\French\",".\FeData\art\",".\FeData\text\",
     ".\FeData\text\",".\FeData\save\",".\FeData\stats\",".\FeData\config\",".\FeData\audio\",".\FeData\Art\Slides\",".\FeData\Art\Track\",
     ".\FeData\Art\Showcase\",".\FeData\movies\",".\FeData\stats\prh\"
[IO.File]::WriteAllText((Join-Path $d 'install.win'), (($w -join "`r`n") + "`r`n"), [Text.Encoding]::ASCII)

# 5. raccourci sur le Bureau
if (-not $SansRaccourci) {
    $sh = New-Object -ComObject WScript.Shell
    $lnk = $sh.CreateShortcut((Join-Path ([Environment]::GetFolderPath('Desktop')) 'Need for Speed III.lnk'))
    $lnk.TargetPath = Join-Path $d 'Lancer NFS3.bat'
    $lnk.WorkingDirectory = $d
    $lnk.IconLocation = (Join-Path $d 'NFS3.ICO') + ',0'
    $lnk.Save()
}
Fin "Installation terminee ! Lance le jeu avec le raccourci « Need for Speed III » du Bureau (ou Lancer NFS3.bat)." $true