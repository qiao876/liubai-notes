param([switch]$Measure,[string]$QtRoot='C:/qiao/Qt/6.10.1/mingw_64',[string]$CompilerBin='C:/qiao/Qt/Tools/mingw1310_64/bin')
$ErrorActionPreference='Stop'
if(!(Test-Path -LiteralPath "$PSScriptRoot/notes-build/LensRenderingTests.exe")){throw 'Run build-notes.ps1 before the real desktop lens tests.'}
$previousPath=$env:PATH
$previousLogging=$env:QT_FORCE_STDERR_LOGGING
try {
 $env:PATH="$QtRoot/bin;$CompilerBin;$previousPath"
 $env:QT_FORCE_STDERR_LOGGING='1'
 $results=Join-Path $PSScriptRoot 'previews/notes-lens-tests.txt'
 & "$PSScriptRoot/notes-build/LensRenderingTests.exe" -o "$results,txt"
 if($LASTEXITCODE -ne 0){Get-Content $results;throw 'Real desktop lens tests failed'}
 Get-Content $results -Tail 4
 $env:PATH="$env:SystemRoot/System32;$env:SystemRoot"
 foreach($mode in @('normal','compact','dark')) {
  $options='--demo --lens-test'
  if($mode -eq 'compact'){$options+=' --compact --smoke'}
  if($mode -eq 'dark'){$options+=' --lens-test-dark'}
  $options+=' --capture "'+$PSScriptRoot+'/previews/notes-lens-'+$mode+'.png"'
  $log=Join-Path $PSScriptRoot "lens-$mode.log"
  $process=Start-Process -FilePath "$PSScriptRoot/FluentNotes/FluentNotes.exe" -ArgumentList $options -WindowStyle Hidden -RedirectStandardError $log -PassThru
  if(!$process.WaitForExit(20000)){$process.Kill();throw 'Lens capture timeout'}
  if($process.ExitCode -ne 0 -or (Get-Item $log).Length -gt 0){Get-Content $log;throw "Lens capture failed: $mode ($($process.ExitCode))"}
  Write-Host "PASS real desktop lens: $mode"
 }
 foreach($material in @('porcelain','frost','liquid','fluorescent')) {
  $log=Join-Path $PSScriptRoot "material-$material.log"
  $options='--demo --lens-test --material '+$material+' --capture "'+$PSScriptRoot+'/previews/notes-material-'+$material+'.png"'
  $process=Start-Process -FilePath "$PSScriptRoot/FluentNotes/FluentNotes.exe" -ArgumentList $options -WindowStyle Hidden -RedirectStandardError $log -PassThru
  if(!$process.WaitForExit(20000)){$process.Kill();throw 'Material preview timeout'}
  if($process.ExitCode -ne 0 -or (Get-Item $log).Length -gt 0){Get-Content $log;throw "Material preview failed: $material"}
  Write-Host "PASS material preview: $material"
 }
 if($Measure) {
  $metrics=@()
  foreach($mode in @('lens','software')) {
   $options='--demo'
   if($mode -eq 'lens'){$options+=' --material liquid'}
   if($mode -eq 'software'){$options+=' --software-rendering'}
   $process=Start-Process -FilePath "$PSScriptRoot/FluentNotes/FluentNotes.exe" -ArgumentList $options -WindowStyle Hidden -PassThru
   try {
    Start-Sleep -Seconds 3
    $process.Refresh();$cpuStart=$process.TotalProcessorTime.TotalSeconds
    Start-Sleep -Seconds 3
    $process.Refresh()
    $metrics+=[pscustomobject]@{mode=$mode;workingSetMiB=[math]::Round($process.WorkingSet64/1MB,1);privateMiB=[math]::Round($process.PrivateMemorySize64/1MB,1);cpuOneCorePercent=[math]::Round(($process.TotalProcessorTime.TotalSeconds-$cpuStart)/3*100,1)}
   }finally{
    if(!$process.HasExited){$null=$process.CloseMainWindow();if(!$process.WaitForExit(3000)){$process.Kill();$process.WaitForExit()}}
   }
  }
  $metrics | ConvertTo-Json | Set-Content "$PSScriptRoot/previews/notes-lens-performance.json" -Encoding utf8
  $metrics | Format-Table
 }
}finally{$env:PATH=$previousPath;$env:QT_FORCE_STDERR_LOGGING=$previousLogging}
