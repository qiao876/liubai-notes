param([string]$Compiler="$PSScriptRoot/../tools/installer-builder/ISCC.exe")
$ErrorActionPreference='Stop'
$workspace=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$testRoot=Join-Path $workspace ('.installer-check-'+[guid]::NewGuid().ToString('N'))
$installDir=Join-Path $testRoot 'Installed'
$registry='HKCU:/Software/Microsoft/Windows/CurrentVersion/Uninstall/{A29C838D-D1CD-4F90-A89C-590C52401A26}_is1'
if(Test-Path $registry){throw 'An earlier installer test is still registered; refusing to replace it.'}
New-Item -ItemType Directory -Path $testRoot | Out-Null
$dataFile=Join-Path $env:LOCALAPPDATA 'NoteStudio/FluentNotes/notes.json'
$before=if(Test-Path -LiteralPath $dataFile){(Get-FileHash -LiteralPath $dataFile).Hash}else{''}
$previousPath=$env:PATH
$previousLogging=$env:QT_FORCE_STDERR_LOGGING
function Run-TestProcess([string]$File,[string]$Arguments,[int]$Seconds=90) {
 $process=Start-Process -FilePath $File -ArgumentList $Arguments -WindowStyle Hidden -PassThru
 if(!$process.WaitForExit($Seconds*1000)){throw 'Installer test process timed out; left files for inspection.'}
 if($process.ExitCode -ne 0){throw "Installer test process returned $($process.ExitCode)"}
}
$passed=$false
try{
 & $Compiler '/DInstallerTest' ('/O'+$testRoot) "$workspace/packaging/FluentNotes.iss" *> "$testRoot/compile.log"
 if($LASTEXITCODE -ne 0){Get-Content "$testRoot/compile.log" -Tail 20;throw 'Test installer build failed'}
 $version=(Get-Content -LiteralPath "$workspace/VERSION" -Raw).Trim()
 $installer=Join-Path $testRoot "FluentNotes-Setup-$version-x64.exe"
 Run-TestProcess $installer ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOICONS /TASKS="" /DIR="'+$installDir+'" /LOG="'+$testRoot+'/install.log"')
 if(!(Test-Path -LiteralPath "$installDir/FluentNotes.exe") -or !(Test-Path $registry)){throw 'Installed application or uninstall registration missing'}
 if(Get-ChildItem -LiteralPath $installDir -Recurse -File | Where-Object {$_.Name -like 'FluentNotes.previous-*' -or $_.Name -in @('notes.json','notes.json.bak','app.lock')}){throw 'Unexpected personal or previous-version files in installer'}
 if((Get-FileHash "$installDir/FluentNotes.exe").Hash -ne (Get-FileHash "$workspace/FluentNotes/FluentNotes.exe").Hash){throw 'Installed program differs from release'}
 if((Get-Item -LiteralPath "$installDir/FluentNotes.exe").VersionInfo.ProductVersion -ne $version){throw 'Installed program version mismatch'}
 if((Get-ItemProperty -LiteralPath $registry).DisplayVersion -ne $version){throw 'Installed registration version mismatch'}
 foreach($required in @('Qt6Multimedia.dll','qml/QtMultimedia/qmldir','multimedia/windowsmediaplugin.dll','imageformats/qgif.dll','imageformats/qjpeg.dll','imageformats/qico.dll','licenses/Qt/sbom/qtmultimedia-6.10.1.spdx.json','Qt6QuickDialogs2.dll','qml/QtQuick/Dialogs/qmldir','使用说明.md','LICENSE','docs/THIRD_PARTY_NOTICES.md','docs/DEPENDENCY_SOURCES.md','licenses/FluentUI/LGPL-2.1.txt','licenses/Qt/LGPL-3.0-only.txt','licenses/MinGW/gcc/COPYING.RUNTIME')){
  if(!(Test-Path -LiteralPath (Join-Path $installDir $required))){throw "Missing installed license: $required"}
 }
 if(Test-Path -LiteralPath "$installDir/qml/FluentUI/Font/FluentIcons.ttf"){throw 'Installer contains the removed bundled font'}
 $icon=[System.Drawing.Icon]::ExtractAssociatedIcon("$installDir/FluentNotes.exe")
 if(!$icon -or $icon.Size.IsEmpty){throw "Missing Windows application icon"}
 $icon.Dispose()
 $env:PATH="$env:SystemRoot\System32;$env:SystemRoot";$env:QT_FORCE_STDERR_LOGGING='1'
 $app=Start-Process -FilePath "$installDir/FluentNotes.exe" -ArgumentList '--demo','--software-rendering','--capture',('"'+$testRoot+'/installed.png"') -WindowStyle Hidden -RedirectStandardError "$testRoot/runtime.log" -PassThru
 if(!$app.WaitForExit(20000)){throw 'Installed demo timed out'}
 if($app.ExitCode -ne 0 -or (Get-Item "$testRoot/runtime.log").Length -gt 0){Get-Content "$testRoot/runtime.log";throw 'Installed program failed'}
 New-Item -ItemType Directory -Path "$installDir/data" | Out-Null
 $fixture=Join-Path $installDir 'data/notes.json'
 $backup=Join-Path $installDir 'data/notes.json.bak'
 Set-Content -LiteralPath $fixture -Value '{"version":2,"notes":[{"id":"sample","title":"Upgrade test","body":"Keep me","updated":"2026-01-01T00:00:00.000Z","deadline":"","deleted":false,"notified":false,"durationSeconds":0,"totalCycles":1,"completedCycles":0,"preview":true}]}' -Encoding utf8
 Set-Content -LiteralPath $backup -Value '{"version":2,"notes":[]}' -Encoding utf8
 $fixtureHash=(Get-FileHash -LiteralPath $fixture).Hash
 $backupHash=(Get-FileHash -LiteralPath $backup).Hash
 $appearance=Join-Path $installDir "data/appearance.json"
 '{"version":1,"material":"fluorescent","theme":"light"}' | Set-Content -LiteralPath $appearance -Encoding utf8
 $appearanceHash=(Get-FileHash -LiteralPath $appearance).Hash
 New-Item -ItemType Directory -Force -Path "$installDir/qml/QtQuick/Controls/Fusion" | Out-Null
 Set-Content -LiteralPath "$installDir/qml/QtQuick/Controls/Fusion/obsolete.txt" -Value 'old unused runtime'
 Set-Content -LiteralPath "$installDir/dxcompiler.dll" -Value 'old unused runtime'
 # Reinstall to exercise an upgrade of the same AppId and path.
 Run-TestProcess $installer ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOICONS /TASKS="" /DIR="'+$installDir+'" /LOG="'+$testRoot+'/upgrade.log"')
 if((Get-FileHash -LiteralPath $fixture).Hash -ne $fixtureHash -or (Get-FileHash -LiteralPath $backup).Hash -ne $backupHash){throw "Upgrade changed local notes"}
 if((Get-FileHash -LiteralPath $appearance).Hash -ne $appearanceHash){throw 'Upgrade changed material preference'}
 if((Test-Path "$installDir/dxcompiler.dll") -or (Test-Path "$installDir/qml/QtQuick/Controls/Fusion")){throw 'Upgrade retained obsolete runtime files'}
 Run-TestProcess "$installDir/unins000.exe" ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /LOG="'+$testRoot+'/uninstall.log"')
 for($i=0;$i -lt 50 -and (Test-Path "$installDir/FluentNotes.exe");$i++){Start-Sleep -Milliseconds 100}
 if((Test-Path "$installDir/FluentNotes.exe") -or (Test-Path $registry)){throw 'Uninstall did not remove program files or registration'}
 if((Get-FileHash -LiteralPath $backup).Hash -ne $backupHash -or (Get-FileHash -LiteralPath $fixture).Hash -ne $fixtureHash){throw "Uninstall removed or changed local notes"}
 if(!(Test-Path -LiteralPath $appearance) -or (Get-FileHash -LiteralPath $appearance).Hash -ne $appearanceHash){throw 'Uninstall changed material preference'}
 $after=if(Test-Path -LiteralPath $dataFile){(Get-FileHash -LiteralPath $dataFile).Hash}else{''}
 if($before -ne $after){throw 'Personal note data changed during installer testing'}
 Copy-Item "$testRoot/installed.png" "$workspace/previews/notes-installed.png" -Force
 $passed=$true
 Write-Host 'PASS: isolated install, launch without Qt SDK, upgrade, uninstall, and personal-data preservation.'
}finally{
 $env:PATH=$previousPath;$env:QT_FORCE_STDERR_LOGGING=$previousLogging
 if($passed){
  $resolved=[IO.Path]::GetFullPath($testRoot)
  if([IO.Path]::GetDirectoryName($resolved) -ne $workspace -or [IO.Path]::GetFileName($resolved) -notmatch '^\.installer-check-[a-f0-9]{32}$'){throw 'Unexpected cleanup path'}
  if(Get-ChildItem -LiteralPath $resolved -Recurse -Force | Where-Object {$_.Attributes -band [IO.FileAttributes]::ReparsePoint}){throw 'Unexpected link in test directory'}
  # The uninstall helper can finish flushing its log after the stub exits.
  $uninstallLog=Join-Path $resolved 'uninstall.log'
  for($i=0;$i -lt 50 -and (Test-Path -LiteralPath $uninstallLog);$i++){
   try{$handle=[IO.File]::Open($uninstallLog,[IO.FileMode]::Open,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None);$handle.Dispose();break}catch [IO.IOException]{Start-Sleep -Milliseconds 100}
  }
  Remove-Item -LiteralPath $resolved -Recurse -Force
 }
}

