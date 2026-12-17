param(
    [string]$QtRoot = 'C:\qiao\Qt\6.10.1\mingw_64',
    [string]$CompilerBin = 'C:\qiao\Qt\Tools\mingw1310_64\bin',
    [string]$Ninja = 'C:\qiao\Qt\Tools\Ninja\ninja.exe'
)
$ErrorActionPreference = 'Stop'
$previousPath = $env:PATH
$previousLogging = $env:QT_FORCE_STDERR_LOGGING
function Invoke-CMake([string[]]$Arguments) {
    & cmake @Arguments
    if ($LASTEXITCODE -ne 0) { throw 'FluentUI build failed' }
}
try {
    Set-Location $PSScriptRoot
    & "$PSScriptRoot/scripts/patch-fluentui.ps1"
    $env:PATH = "$QtRoot\bin;$CompilerBin;$previousPath"
    New-Item -ItemType Directory -Path notes-deps/runtime/qml -Force | Out-Null
    $common = @('-G', 'Ninja', "-DCMAKE_MAKE_PROGRAM=$Ninja", "-DCMAKE_CXX_COMPILER=$CompilerBin/g++.exe", "-DCMAKE_C_COMPILER=$CompilerBin/gcc.exe", "-DCMAKE_PREFIX_PATH=$QtRoot", '-DCMAKE_BUILD_TYPE=Release')
    Invoke-CMake (@('-S','third-party/FluentUI','-B','fluent-build','-DFLUENTUI_BUILD_EXAMPLES=OFF',"-DFLUENTUI_QML_PLUGIN_DIRECTORY=$PSScriptRoot/notes-deps/runtime/qml/FluentUI") + $common)
    Invoke-CMake @('--build','fluent-build','--target','fluentuiplugin','--parallel','4')
    Invoke-CMake (@('-S','third-party/qt5compat-everywhere-src-6.10.1','-B','qt5compat-build',"-DCMAKE_INSTALL_PREFIX=$PSScriptRoot/fluent-deps",'-DQT_BUILD_TESTS=OFF','-DQT_BUILD_EXAMPLES=OFF') + $common)
    # FluentUI needs GraphicalEffects; the unrelated Core5Compat codec library is not required.
    Invoke-CMake @('--build','qt5compat-build','--target','qtgraphicaleffectsplugin','qtgraphicaleffectsprivate','--parallel','4')
    Copy-Item -LiteralPath qt5compat-build/qml/Qt5Compat -Destination notes-deps/runtime/qml -Recurse -Force
    foreach ($plugin in @('notes-deps/runtime/qml/FluentUI/fluentuiplugin.dll','notes-deps/runtime/qml/Qt5Compat/GraphicalEffects/qtgraphicaleffectsplugin.dll','notes-deps/runtime/qml/Qt5Compat/GraphicalEffects/private/qtgraphicaleffectsprivateplugin.dll')) {
        & "$QtRoot/bin/windeployqt.exe" --release --no-translations --compiler-runtime --dir notes-deps/runtime $plugin
        if ($LASTEXITCODE -ne 0) { throw 'Dependency deployment failed' }
    }
    New-Item -ItemType Directory -Path notes-deps/runtime/licenses -Force | Out-Null
    Copy-Item -LiteralPath third-party/FluentUI/License -Destination notes-deps/runtime/licenses/FluentUI-MIT.txt -Force
    Copy-Item -LiteralPath third-party/FluentUI/THIRD_PARTY_COPYRIGHT.txt -Destination notes-deps/runtime/licenses/FluentUI-third-party.txt -Force
    Copy-Item -LiteralPath third-party/qt5compat-everywhere-src-6.10.1/LICENSES -Destination notes-deps/runtime/licenses/Qt5Compat -Recurse -Force
    Write-Host 'PASS independent FluentUI and Qt5Compat dependency build.'
    $oldFont = Join-Path $PSScriptRoot 'notes-deps/runtime/qml/FluentUI/Font/FluentIcons.ttf'
    if (Test-Path -LiteralPath $oldFont) { Remove-Item -LiteralPath $oldFont -Force }
} finally {
    $env:PATH = $previousPath
    $env:QT_FORCE_STDERR_LOGGING = $previousLogging
}
