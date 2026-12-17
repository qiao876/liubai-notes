$ErrorActionPreference = 'Stop'
$source = Join-Path (Split-Path -Parent $PSScriptRoot) 'third-party/FluentUI'
$patch = Join-Path $PSScriptRoot 'patches/fluentui-notes-distribution.patch'
& git -C $source apply --reverse --check $patch 2>$null
if ($LASTEXITCODE -eq 0) {
    Write-Host 'FluentUI distribution patch already applied.'
    return
}
& git -C $source apply --check $patch
if ($LASTEXITCODE -ne 0) { throw 'FluentUI source does not match the distribution patch. No files were changed.' }
& git -C $source apply $patch
if ($LASTEXITCODE -ne 0) { throw 'Cannot apply FluentUI distribution patch.' }
