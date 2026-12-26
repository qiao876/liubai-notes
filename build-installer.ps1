param([string]$Compiler = "$PSScriptRoot/tools/installer-builder/ISCC.exe")
$ErrorActionPreference='Stop'
if(!(Test-Path -LiteralPath $Compiler)){throw 'Inno Setup compiler not found. Specify -Compiler with the path to ISCC.exe.'}
if(!(Test-Path -LiteralPath "$PSScriptRoot/FluentNotes/FluentNotes.exe")){throw 'Run build-notes.ps1 first.'}
$version=(Get-Content -LiteralPath "$PSScriptRoot/VERSION" -Raw).Trim()
if((Get-Item -LiteralPath "$PSScriptRoot/FluentNotes/FluentNotes.exe").VersionInfo.ProductVersion -ne $version){throw 'Application version mismatch. Run build-notes.ps1 before packaging.'}
& $Compiler "$PSScriptRoot/packaging/FluentNotes.iss"
if($LASTEXITCODE -ne 0){throw 'Installer compilation failed'}
$installer=Join-Path $PSScriptRoot "dist/FluentNotes-Setup-$version-x64.exe"
# Inno Setup pads version strings to a fixed width with spaces.
if((Get-Item -LiteralPath $installer).VersionInfo.ProductVersion.Trim() -ne $version){throw 'Installer version mismatch.'}
$hash=(Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $([IO.Path]::GetFileName($installer))" | Set-Content -LiteralPath "$installer.sha256" -Encoding ascii
Write-Host "Installer ready: $installer"
