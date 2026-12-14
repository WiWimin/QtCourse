Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Win32 {
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hWnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);
    public struct RECT { public int Left, Top, Right, Bottom; }
}
"@

[Win32]::SetProcessDPIAware() | Out-Null

$exe = "D:\qtwork\mqtt_monitor\build\release\IotMqttMonitor.exe"
$outDir = "D:\aaa用户\2026下\课程学习\Qt应用开发\2026秋季 Qt课程设计材料\课程设计_第15题_MQTT平台"
$env:PATH = "D:\software\Qt\Qt5.12.11\5.12.11\mingw73_64\bin;" + $env:PATH

function Shot([string[]]$extra, [string]$out, [int]$waitSec) {
    $p = Start-Process -FilePath $exe -ArgumentList $extra -PassThru
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 600
        $p.Refresh()
        if ($p.HasExited) { "程序已退出 ExitCode=$($p.ExitCode)"; return }
        $h = $p.MainWindowHandle
        if ($h -ne [IntPtr]::Zero) { break }
    }
    if ($h -eq [IntPtr]::Zero) { "未获取到窗口句柄"; return }

    [Win32]::SetWindowPos($h, [IntPtr](-1), 20, 20, 0, 0, 0x0001 -bor 0x0002 -bor 0x0040) | Out-Null
    Start-Sleep -Seconds $waitSec

    $rect = New-Object Win32+RECT
    [Win32]::GetWindowRect($h, [ref]$rect) | Out-Null
    $w = $rect.Right - $rect.Left
    $hh = $rect.Bottom - $rect.Top

    $bmp = New-Object System.Drawing.Bitmap $w, $hh
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $ok = [Win32]::PrintWindow($h, $hdc, 2)
    $g.ReleaseHdc($hdc)
    $g.Dispose()
    $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    "ok=$ok ${w}x${hh} -> $out"

    $p | Stop-Process -Force
    Start-Sleep -Milliseconds 900
}

Shot @("--page","0") "$outDir\P3_总览看板.png" 14
Shot @("--page","1") "$outDir\P3_设备管理.png" 8
Shot @("--page","2") "$outDir\P3_消息监控.png" 10
Shot @("--page","3","--demo-cmd") "$outDir\P3_命令与应答.png" 12
Shot @("--page","4") "$outDir\P3_事件与告警.png" 8
