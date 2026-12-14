Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public class Win32C {
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr hWnd, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr param);
    public delegate bool EnumProc(IntPtr hWnd, IntPtr param);
    public struct RECT { public int Left, Top, Right, Bottom; }

    // 主窗口 = 该进程里面积最大的可见顶层窗口（MainWindowHandle 有时会抓到 199x34 的辅助窗口）
    public static IntPtr LargestWindow(uint targetPid) {
        IntPtr best = IntPtr.Zero;
        long bestArea = 0;
        EnumWindows(delegate(IntPtr h, IntPtr p) {
            uint pid; GetWindowThreadProcessId(h, out pid);
            if (pid != targetPid || !IsWindowVisible(h)) return true;
            RECT r; GetWindowRect(h, out r);
            long area = (long)(r.Right - r.Left) * (r.Bottom - r.Top);
            if (area > bestArea) { bestArea = area; best = h; }
            return true;
        }, IntPtr.Zero);
        return best;
    }
}
"@

[Win32C]::SetProcessDPIAware() | Out-Null

$exe = "D:\qtwork\mqtt_monitor\build\release\IotMqttMonitor.exe"
$outDir = "D:\aaa用户\2026下\课程学习\Qt应用开发\2026秋季 Qt课程设计材料\课程设计_第15题_MQTT平台"
$env:PATH = "D:\software\Qt\Qt5.12.11\5.12.11\mingw73_64\bin;" + $env:PATH

function Shot([string[]]$extra, [string]$out, [int]$waitSec) {
    $p = Start-Process -FilePath $exe -ArgumentList $extra -PassThru
    $h = [IntPtr]::Zero
    for ($i = 0; $i -lt 40; $i++) {
        Start-Sleep -Milliseconds 500
        $p.Refresh()
        if ($p.HasExited) { "exit=$($p.ExitCode)"; return }
        $h = [Win32C]::LargestWindow([uint32]$p.Id)
        if ($h -ne [IntPtr]::Zero) {
            $r0 = New-Object Win32C+RECT
            [Win32C]::GetWindowRect($h, [ref]$r0) | Out-Null
            if (($r0.Right - $r0.Left) -ge 900) { break }
        }
    }
    if ($h -eq [IntPtr]::Zero) { "no hwnd"; return }

    # 固定窗口尺寸，保证每张图比例一致
    [Win32C]::SetWindowPos($h, [IntPtr](-1), 20, 20, 1258, 827, 0x0040) | Out-Null
    Start-Sleep -Seconds $waitSec

    $rect = New-Object Win32C+RECT
    [Win32C]::GetWindowRect($h, [ref]$rect) | Out-Null
    $w = $rect.Right - $rect.Left
    $hh = $rect.Bottom - $rect.Top

    $bmp = New-Object System.Drawing.Bitmap $w, $hh
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    $ok = [Win32C]::PrintWindow($h, $hdc, 2)
    $g.ReleaseHdc($hdc)
    $g.Dispose()
    $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    "ok=$ok ${w}x${hh} -> $(Split-Path $out -Leaf)"

    $p | Stop-Process -Force
    Start-Sleep -Milliseconds 1200
}

function ShotRetry([string[]]$extra, [string]$out, [int]$waitSec) {
    for ($k = 1; $k -le 3; $k++) {
        $r = Shot $extra $out $waitSec
        if ($r -match "1258x827") { return $r }
        Start-Sleep -Milliseconds 800
    }
    return "FAILED $(Split-Path $out -Leaf)"
}

ShotRetry @("--page","0") "$outDir\P3_总览看板.png" 10
ShotRetry @("--page","1") "$outDir\P3_设备管理.png" 8
ShotRetry @("--page","2","--topic","iot/esp32-01/telemetry") "$outDir\P3_消息监控.png" 14
ShotRetry @("--page","3","--demo-cmd","--demo-broadcast") "$outDir\P3_命令与应答.png" 14
ShotRetry @("--page","4","--demo-events") "$outDir\P3_事件与告警.png" 8
