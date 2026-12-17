$ErrorActionPreference = 'Stop'
$workspace = Split-Path -Parent $PSScriptRoot
$dependencies = @(
    @{ Directory = 'FluentUI'; Url = 'https://github.com/zhuzichu520/FluentUI.git'; Revision = '7e33a2f672d18239ef49ab960075b1137a1d18e7' },
    @{ Directory = 'qt5compat-everywhere-src-6.10.1'; Url = 'https://github.com/qt/qt5compat.git'; Revision = 'dbc825317c030701bc454bcb5c332aa13dcdaf94' }
)
New-Item -ItemType Directory -Force -Path (Join-Path $workspace 'third-party') | Out-Null
foreach ($dependency in $dependencies) {
    $target = Join-Path $workspace ('third-party/' + $dependency.Directory)
    if (Test-Path -LiteralPath $target) {
        # Keep existing source trees, including local changes and generated translations.
        if (Test-Path -LiteralPath (Join-Path $target '.git')) {
            $revision = & git -C $target rev-parse HEAD
            if ($LASTEXITCODE -ne 0) { throw "Cannot read dependency revision: $target" }
        } elseif (Test-Path -LiteralPath (Join-Path $target '.tag')) {
            $revision = (Get-Content -LiteralPath (Join-Path $target '.tag') -Raw).Trim()
        } else {
            throw "Existing dependency has no revision metadata: $target"
        }
        if ($revision -ne $dependency.Revision) { throw "Dependency revision mismatch: $target" }
        Write-Host "Using existing pinned dependency: $($dependency.Directory)"
        continue
    }
    & git clone --no-checkout $dependency.Url $target
    if ($LASTEXITCODE -ne 0) { throw "Clone failed: $($dependency.Directory). Existing files were not removed." }
    & git -C $target checkout --detach $dependency.Revision
    if ($LASTEXITCODE -ne 0) { throw "Checkout failed: $($dependency.Directory)" }
}
