param([string]$Compiler = "$PSScriptRoot/tools/installer-builder/ISCC.exe")
$ErrorActionPreference='Stop'
if(!(Test-Path -LiteralPath $Compiler)){throw 'Inno Setup compiler not found. Specify -Compiler with the path to ISCC.exe.'}
if(!(Test-Path -LiteralPath "$PSScriptRoot/FluentNotes/FluentNotes.exe")){throw 'Run build-notes.ps1 first.'}
& $Compiler "$PSScriptRoot/packaging/FluentNotes.iss"
if($LASTEXITCODE -ne 0){throw 'Installer compilation failed'}
$installer=Join-Path $PSScriptRoot 'dist/FluentNotes-Setup-1.1.1-x64.exe'
$hash=(Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $([IO.Path]::GetFileName($installer))" | Set-Content -LiteralPath "$installer.sha256" -Encoding ascii
Write-Host "Installer ready: $installer"
