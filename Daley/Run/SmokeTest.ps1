# Smoke test: launch Daley, get into the tower defense state, let it run, then kill it.
# Main menu: starts an endless run from the console, with a seed so the map is always the same. This replaces your save once the game auto saves. Mod selection screen pauses the game: M = close it without picking.
param([int]$RunSeconds = 15, [uint32]$Seed = 1, [string]$ScreenshotPath = "")

Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class SmokeKeys {
    [DllImport("user32.dll")] public static extern void keybd_event(byte vk, byte scan, uint flags, UIntPtr extra);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr hWnd, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
}
"@

function Send-HeldKey([System.Diagnostics.Process]$proc, [byte]$vk) {
    $proc.Refresh()
    [SmokeKeys]::SetForegroundWindow($proc.MainWindowHandle) | Out-Null
    Start-Sleep -Milliseconds 200
    [SmokeKeys]::keybd_event($vk, 0, 0, [UIntPtr]::Zero)   # down
    Start-Sleep -Milliseconds 150                          # hold across a few frames
    [SmokeKeys]::keybd_event($vk, 0, 2, [UIntPtr]::Zero)   # up
}

$run = $PSScriptRoot
$p = Start-Process -FilePath "$run\Daley_Debug_x64.exe" -WorkingDirectory $run -PassThru
Start-Sleep -Seconds 1
Send-HeldKey $p 0xC0   # ` opens the console
foreach ($c in "StartSeededEndless $Seed".ToCharArray()) {
    [SmokeKeys]::PostMessageW($p.MainWindowHandle, 0x102, [IntPtr][int]$c, [IntPtr]::Zero) | Out-Null   # WM_CHAR
    Start-Sleep -Milliseconds 15
}
Send-HeldKey $p 0x0D   # Enter
Send-HeldKey $p 0xC0   # ` closes the console
Start-Sleep -Seconds 1
Send-HeldKey $p 0x4D   # M
if ($p.WaitForExit($RunSeconds * 1000)) {
    "EXITED early, code $($p.ExitCode)"
} else {
    "Still running $RunSeconds s after closing the mod selection screen"
    if ($ScreenshotPath) {
        Add-Type -AssemblyName System.Drawing, System.Windows.Forms
        $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
        $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
        $g = [System.Drawing.Graphics]::FromImage($bmp)
        $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
        $bmp.Save($ScreenshotPath, [System.Drawing.Imaging.ImageFormat]::Png)
        $g.Dispose(); $bmp.Dispose()
    }
    Stop-Process -Id $p.Id -Force
}
