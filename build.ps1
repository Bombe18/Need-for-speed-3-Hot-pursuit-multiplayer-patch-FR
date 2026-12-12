# Compile NFS3 En ligne avec le compilateur C# fourni par Windows (.NET Framework 4).
# Rien a installer. Resultat : bin\NFS3 En ligne.exe
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework\v4.0.30319\csc.exe'
$out = Join-Path $root 'bin'
New-Item -ItemType Directory -Force $out | Out-Null
$src = Get-ChildItem (Join-Path $root 'src') -Filter *.cs | ForEach-Object { $_.FullName }
& $csc /nologo /target:winexe /platform:x86 /optimize+ "/out:$out\NFS3 En ligne.exe" `
    /r:System.Windows.Forms.dll /r:System.Drawing.dll /r:Microsoft.CSharp.dll /r:System.Core.dll $src
if ($LASTEXITCODE -ne 0) { throw "Compilation ratee" }
Write-Host "OK : $out\NFS3 En ligne.exe"
