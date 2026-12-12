# Patch 1080p pour NFS3.EXE (version francaise, Poursuite Infernale 1998)
# Neutralise deux filtres du menu des resolutions (format 4:3 et limite de 4 Mo de memoire video),
# pour que le jeu propose aussi 1280x720, 1920x1080, etc. 10 octets changes, rien d'autre.
# Usage : clic droit > Executer avec PowerShell, ou
#   powershell -ExecutionPolicy Bypass -File patch-1080p.ps1 "C:\chemin\vers\NFS3.EXE"
param([string]$Exe = (Join-Path (Get-Location) "NFS3.EXE"))

$ErrorActionPreference = "Stop"
if (-not (Test-Path $Exe)) { Write-Host "NFS3.EXE introuvable : $Exe"; exit 1 }

# Octet d'origine -> octet patche, par position dans le fichier
$patch = @(
    @{ Pos = 0xBE1F8; Avant = 0x0F,0x85,0x65,0x00,0x00,0x00 },   # 0x4BEDF8 : saut "pas 4:3"
    @{ Pos = 0xBE230; Avant = 0x7C,0x31 },                       # 0x4BEE30 : saut "plus de 4 Mo"
    @{ Pos = 0xBE2E6; Avant = 0x75,0x47 }                        # 0x4BEEE6 : saut "pas 4:3"
)
$b = [IO.File]::ReadAllBytes($Exe)
if ($b.Length -ne 1589248) { Write-Host "Taille inattendue : ce n'est pas le NFS3.EXE attendu, rien n'est change."; exit 1 }

$dejaFait = $true; $original = $true
foreach ($p in $patch) {
    for ($i = 0; $i -lt $p.Avant.Count; $i++) {
        $o = $b[$p.Pos + $i]
        if ($o -ne 0x90) { $dejaFait = $false }
        if ($o -ne $p.Avant[$i]) { $original = $false }
    }
}
if ($dejaFait) { Write-Host "NFS3.EXE est deja patche."; exit 0 }
if (-not $original) { Write-Host "Octets inattendus : autre version de NFS3.EXE, rien n'est change."; exit 1 }

$sauve = "$Exe.original"
if (-not (Test-Path $sauve)) { Copy-Item $Exe $sauve; Write-Host "Sauvegarde : $sauve" }
foreach ($p in $patch) { for ($i = 0; $i -lt $p.Avant.Count; $i++) { $b[$p.Pos + $i] = 0x90 } }
[IO.File]::WriteAllBytes($Exe, $b)
Write-Host "Patch 1080p applique. Pour revenir en arriere : remplace NFS3.EXE par NFS3.EXE.original."
