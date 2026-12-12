# Compile l'installateur (un seul .exe, fichiers du mod inclus dedans) avec le compilateur C#
# fourni par Windows. Il faut avant : dll\build.cmd (bin\wsock32.dll) et cnc-ddraw
# (https://github.com/FunkyFr3sh/cnc-ddraw, licence MIT) copie dans installateur\ressources\ddraw.dll.
$ErrorActionPreference = 'Stop'
$ici = Split-Path -Parent $MyInvocation.MyCommand.Path
$racine = Split-Path -Parent $ici
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe'
$out = Join-Path $racine 'bin'
New-Item -ItemType Directory -Force $out | Out-Null
& $csc /nologo /target:winexe /platform:anycpu /optimize+ /codepage:65001 "/out:$out\Installer NFS3 en ligne.exe" `
    /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:System.Core.dll `
    "/resource:$out\wsock32.dll,wsock32.dll" "/resource:$ici\ressources\ddraw.dll,ddraw.dll" "/resource:$racine\config\ddraw.ini,ddraw.ini" `
    "/win32manifest:$ici\installateur.manifest" "$ici\Installateur.cs"
if ($LASTEXITCODE -ne 0) { throw "Compilation ratee" }
Write-Host "OK : $out\Installer NFS3 en ligne.exe"
