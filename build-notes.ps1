param([string]$QtRoot='C:\qiao\Qt\6.10.1\mingw_64',[string]$CompilerBin='C:\qiao\Qt\Tools\mingw1310_64\bin',[string]$Ninja='C:\qiao\Qt\Tools\Ninja\ninja.exe',[string]$OutputDirectory="$PSScriptRoot/FluentNotes")
$ErrorActionPreference='Stop'
$previousPath=$env:PATH
$previousLogging=$env:QT_FORCE_STDERR_LOGGING
try {
$outDir=[IO.Path]::GetFullPath($OutputDirectory)
if(!$outDir.StartsWith($PSScriptRoot+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){throw 'OutputDirectory must be inside the workspace.'}
if(!(Test-Path -LiteralPath "$PSScriptRoot/notes-deps/runtime/qml/FluentUI/qmldir")){throw 'Run build-dependencies.ps1 first.'}
New-Item -ItemType Directory -Force -Path "$PSScriptRoot/previews" | Out-Null
$env:PATH="$QtRoot\bin;$CompilerBin;$previousPath"
& cmake -S "$PSScriptRoot/notes-src" -B "$PSScriptRoot/notes-build" -G Ninja "-DCMAKE_MAKE_PROGRAM=$Ninja" "-DCMAKE_CXX_COMPILER=$CompilerBin/g++.exe" "-DCMAKE_PREFIX_PATH=$QtRoot" -DCMAKE_BUILD_TYPE=Release
if($LASTEXITCODE -ne 0){throw 'Configure failed'}
& cmake --build "$PSScriptRoot/notes-build" --parallel 4
if($LASTEXITCODE -ne 0){throw 'Build failed'}
& ctest --test-dir "$PSScriptRoot/notes-build" --output-on-failure
if($LASTEXITCODE -ne 0){Get-Content "$PSScriptRoot/notes-build/notes-results.txt" -ErrorAction SilentlyContinue;throw 'Notes tests failed'}
$outDir=[IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot/LICENSE" -Destination "$outDir/LICENSE" -Force
Copy-Item -LiteralPath "$PSScriptRoot/docs/USAGE.md" -Destination "$outDir/使用说明.md" -Force
New-Item -ItemType Directory -Force -Path "$outDir/docs" | Out-Null
Copy-Item -LiteralPath "$PSScriptRoot/docs/THIRD_PARTY_NOTICES.md" -Destination "$outDir/docs/THIRD_PARTY_NOTICES.md" -Force
Copy-Item -LiteralPath "$PSScriptRoot/docs/DEPENDENCY_SOURCES.md" -Destination "$outDir/docs/DEPENDENCY_SOURCES.md" -Force
New-Item -ItemType Directory -Force -Path "$outDir/licenses" | Out-Null
foreach($item in Get-ChildItem -LiteralPath "$PSScriptRoot/licenses") {
    Copy-Item -LiteralPath $item.FullName -Destination "$outDir/licenses" -Recurse -Force
}
foreach($source in Get-ChildItem -LiteralPath "$PSScriptRoot/notes-deps/runtime" -File -Recurse) {
    $relative=[IO.Path]::GetRelativePath("$PSScriptRoot/notes-deps/runtime",$source.FullName)
    $target=Join-Path $outDir $relative
    if((Test-Path -LiteralPath $target) -and (Get-FileHash -LiteralPath $target).Hash -eq (Get-FileHash -LiteralPath $source.FullName).Hash){continue}
    New-Item -ItemType Directory -Force -Path ([IO.Path]::GetDirectoryName($target)) | Out-Null
    Copy-Item -LiteralPath $source.FullName -Destination $target -Force
}
$deployedExe=Join-Path $outDir 'FluentNotes.exe'
$running=@(Get-Process FluentNotes -ErrorAction SilentlyContinue | Where-Object {$_.Path -eq $deployedExe})
if($running.Count -gt 0){
    $previousExe=Join-Path $outDir ('FluentNotes.previous-'+[guid]::NewGuid().ToString('N')+'.exe')
    Move-Item -LiteralPath $deployedExe -Destination $previousExe
    Write-Host 'The previous instance remains running. Exit it from the tray before launching the updated app.'
}
Copy-Item -LiteralPath "$PSScriptRoot/notes-build/FluentNotes.exe" -Destination $outDir -Force
& "$QtRoot/bin/windeployqt.exe" --release --no-translations --compiler-runtime --no-ffmpeg --exclude-plugins ffmpegmediaplugin --include-plugins windowsmediaplugin,qgif,qjpeg,qico --qmldir "$PSScriptRoot/notes-src/qml" --qmlimport "$PSScriptRoot/notes-deps/runtime/qml" "$outDir/FluentNotes.exe"
if($LASTEXITCODE -ne 0){throw 'Deployment failed'}
& "$PSScriptRoot/scripts/optimize-notes-runtime.ps1" -Directory $outDir -Strip "$CompilerBin/strip.exe"
$env:PATH="$env:SystemRoot\System32;$env:SystemRoot"
$env:QT_FORCE_STDERR_LOGGING='1'
foreach($mode in @('normal','compact','smoke','hardware','software')) {
$args=@('--demo','--capture',('"'+$PSScriptRoot+'/previews/notes-'+$mode+'.png"'))
if($mode -eq 'compact'){$args+='--compact'}
if($mode -eq 'smoke'){$args+='--smoke'}
if($mode -eq 'hardware'){$args+='--hardware-rendering'}
if($mode -eq 'software'){$args+='--software-rendering'}
$log=Join-Path $PSScriptRoot "notes-$mode.log"
$p=Start-Process -FilePath "$outDir/FluentNotes.exe" -ArgumentList $args -WindowStyle Hidden -RedirectStandardError $log -PassThru
if(!$p.WaitForExit(20000)){$p.Kill();throw 'Notes preview timed out'}
if($p.ExitCode -ne 0 -or (Get-Item $log).Length -gt 0){Get-Content $log;throw "Notes runtime failed: $mode"}
Write-Host "PASS standalone notes: $mode"
}
}finally{$env:PATH=$previousPath;$env:QT_FORCE_STDERR_LOGGING=$previousLogging}
