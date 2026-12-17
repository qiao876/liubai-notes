param([Parameter(Mandatory)][string]$Directory,[string]$Strip='C:\qiao\Qt\Tools\mingw1310_64\bin\strip.exe')
$ErrorActionPreference='Stop'
$root=[IO.Path]::GetFullPath($Directory)
$workspace=[IO.Path]::GetDirectoryName($PSScriptRoot)
if(!$root.StartsWith($workspace+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'Runtime must be inside workspace'}
function Remove-RuntimeItem([string]$Relative){
 $target=[IO.Path]::GetFullPath((Join-Path $root $Relative))
 if(!$target.StartsWith($root+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'Unexpected runtime target'}
 if(Test-Path -LiteralPath $target){
  $item=Get-Item -LiteralPath $target -Force
  if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Refusing runtime link'}
  if($item.PSIsContainer -and (Get-ChildItem -LiteralPath $target -Recurse -Force | Where-Object {$_.Attributes -band [IO.FileAttributes]::ReparsePoint})){throw 'Refusing nested runtime link'}
  Remove-Item -LiteralPath $target -Recurse -Force
 }
}
foreach($style in @('FluentWinUI3','Fusion','Imagine','Material','Universal','Windows')){
 Remove-RuntimeItem "qml/QtQuick/Controls/$style"
 foreach($suffix in @('','StyleImpl')){Remove-RuntimeItem "Qt6QuickControls2$style$suffix.dll"}
}
# Windows 10+ already supplies D3DCompiler_47; use the operating-system copy.
foreach($relative in @('qmltooling','dxcompiler.dll','D3Dcompiler_47.dll','opengl32sw.dll','Qt6Quick3DUtils.dll')){Remove-RuntimeItem $relative}
Remove-RuntimeItem 'qml/FluentUI/Font/FluentIcons.ttf'
foreach($subdir in @('qml/FluentUI','qml/Qt5Compat')){
 Get-ChildItem -LiteralPath (Join-Path $root $subdir) -File -Recurse | Where-Object {$_.Extension -in @('.debug','.a','.qrc')} | ForEach-Object {Remove-RuntimeItem ([IO.Path]::GetRelativePath($root,$_.FullName))}
}
foreach($relative in @('FluentNotes.exe','qml/FluentUI/fluentuiplugin.dll','qml/Qt5Compat/GraphicalEffects/qtgraphicaleffectsplugin.dll','qml/Qt5Compat/GraphicalEffects/private/qtgraphicaleffectsprivateplugin.dll')){
 & $Strip --strip-unneeded (Join-Path $root $relative)
 if($LASTEXITCODE -ne 0){throw "Strip failed: $relative"}
}
Write-Host 'Removed unused styles, debug artifacts and optional graphics runtimes; stripped project binaries.'
