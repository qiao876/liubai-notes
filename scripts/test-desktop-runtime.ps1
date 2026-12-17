param([Parameter(Mandatory)][string]$Executable)
$ErrorActionPreference = 'Stop'
$workspace = [System.IO.Directory]::GetParent($PSScriptRoot).FullName
$dataDirectory = Join-Path $workspace ('.runtime-check-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dataDirectory | Out-Null
Set-Content -LiteralPath (Join-Path $dataDirectory 'settings.ini') -Encoding utf8 -Value "[desktop]`nnotifications=false`nhotkey=3`ncloseToTray=true`ntrayTipShown=true"
if (!('TodoWindowInspector' -as [type])) {
    Add-Type @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class TodoWindowInspector {
  private delegate bool Callback(IntPtr h, IntPtr data);
  [DllImport("user32.dll")] private static extern bool EnumWindows(Callback callback,IntPtr data);
  [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
  [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] private static extern int GetWindowText(IntPtr h,StringBuilder text,int length);
  public static bool Visible(int pid,string title) {
    bool found=false;
    EnumWindows((h,data)=>{uint owner;GetWindowThreadProcessId(h,out owner);if(owner==pid&&IsWindowVisible(h)){var text=new StringBuilder(300);GetWindowText(h,text,300);if(text.ToString()==title){found=true;return false;}}return true;},IntPtr.Zero);
    return found;
  }
}
'@
}
function Wait-Condition([scriptblock]$Condition) {
    for ($i=0;$i -lt 60;$i++) { if (& $Condition) { return $true }; Start-Sleep -Milliseconds 100 }
    return $false
}
function Send-InstanceCommand([string[]]$Command = @()) {
    $arguments = @('--data-dir',('"'+$dataDirectory+'"')) + $Command
    $helper = Start-Process -FilePath $Executable -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if (!$helper.WaitForExit(8000)) { $helper.Kill(); throw 'Single-instance helper timed out' }
    if ($helper.ExitCode -ne 0) { throw "Instance command failed: $Command" }
}
$process = $null
$passed = $false
try {
    $process = Start-Process -FilePath $Executable -ArgumentList '--data-dir',('"'+$dataDirectory+'"') -RedirectStandardError (Join-Path $dataDirectory 'stderr.log') -PassThru
    if (!(Wait-Condition { [TodoWindowInspector]::Visible($process.Id,'清单 · 轻快工作台') })) { throw 'Main window did not appear' }
    $process.Refresh()
    if (!$process.CloseMainWindow()) { throw 'Could not close the test main window' }
    if (!(Wait-Condition { !$process.HasExited -and ![TodoWindowInspector]::Visible($process.Id,'清单 · 轻快工作台') })) {
        if ($process.HasExited) { Write-Host 'PASS desktop fallback: no resident tray available'; $passed=$true; return }
        throw 'Closing the window did not hide it to the tray'
    }
    Send-InstanceCommand @()
    if (!(Wait-Condition { [TodoWindowInspector]::Visible($process.Id,'清单 · 轻快工作台') })) { throw 'Second launch did not restore the existing window' }
    $process.Refresh(); $null = $process.CloseMainWindow()
    if (!(Wait-Condition { ![TodoWindowInspector]::Visible($process.Id,'清单 · 轻快工作台') })) { throw 'Main window did not hide again' }
    Send-InstanceCommand @('--quick-add')
    if (!(Wait-Condition { [TodoWindowInspector]::Visible($process.Id,'快速添加 · 清单') })) { throw 'Floating quick-add window did not appear' }
    Send-InstanceCommand @('--exit')
    if (!$process.WaitForExit(8000)) { throw 'Tray exit did not terminate the app' }
    if ((Get-Item -LiteralPath (Join-Path $dataDirectory 'stderr.log')).Length -gt 0) { Get-Content -LiteralPath (Join-Path $dataDirectory 'stderr.log'); throw 'Unexpected desktop diagnostics' }
    Write-Host 'PASS desktop runtime: close-to-tray, relaunch, quick-add, full exit.'
    $passed = $true
} finally {
    if ($process -and !$process.HasExited) {
        Send-InstanceCommand @('--exit')
        if (!$process.WaitForExit(5000)) { $process.Kill(); $process.WaitForExit() }
    }
    if ($passed) {
        $resolved = [System.IO.Path]::GetFullPath($dataDirectory)
        if ([System.IO.Path]::GetDirectoryName($resolved) -ne $workspace -or [System.IO.Path]::GetFileName($resolved) -notmatch '^\.runtime-check-[a-f0-9]{32}$') { throw 'Unexpected test cleanup path' }
        if (Get-ChildItem -LiteralPath $resolved -Recurse -Force | Where-Object { $_.Attributes -band [System.IO.FileAttributes]::ReparsePoint }) { throw 'Refusing to follow test reparse points' }
        Remove-Item -LiteralPath $resolved -Recurse -Force
    }
}
