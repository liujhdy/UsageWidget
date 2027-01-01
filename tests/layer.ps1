# 层级与缩放实测：会短暂触发一次“显示桌面”并恢复。用法：layer.ps1 -Exe <exe> [-X 悬浮窗横坐标]
param([string]$Exe, [int]$X = 1000)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class L {
  public delegate bool E(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(E e, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(P p);
  [DllImport("user32.dll")] public static extern int GetWindowLongW(IntPtr h, int i);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  public struct R { public int L, T, Rt, B; } public struct P { public int X, Y; }
  [DllImport("user32.dll")] static extern void keybd_event(byte k, byte s, uint f, UIntPtr e);
  public static void WinD() { foreach (var k in new byte[] { 0x5B, 0x44 }) keybd_event(k, 0, 0, UIntPtr.Zero); foreach (var k in new byte[] { 0x44, 0x5B }) keybd_event(k, 0, 2, UIntPtr.Zero); }
  public static string Cls(IntPtr h) { var s = new StringBuilder(99); GetClassNameW(h, s, 99); return s.ToString(); }
  public static IntPtr Find(uint pid) { IntPtr f = IntPtr.Zero; EnumWindows((h, l) => { uint p; GetWindowThreadProcessId(h, out p); if (p == pid && Cls(h) == "UsageWidgetWnd") { f = h; return false; } return true; }, IntPtr.Zero); return f; }
  public static int Z(IntPtr t) { int i = 0, r = -1; EnumWindows((h, l) => { if (h == t) { r = i; return false; } i++; return true; }, IntPtr.Zero); return r; }
}
'@
[void][L]::SetProcessDpiAwarenessContext([IntPtr]-4)
$dir = Join-Path ([IO.Path]::GetTempPath()) ("uwl-" + [guid]::NewGuid().ToString('N').Substring(0, 8)); [void](New-Item -ItemType Directory $dir)
Copy-Item $Exe "$dir\UsageWidget.exe"
$off = 'Codex','Antigravity','Muse','Claude' | ForEach-Object { "[$_]`r`nEnabled=0`r`n" }
[IO.File]::WriteAllText("$dir\UsageWidget.ini", "[General]`r`nBgOpacity=255`r`nDesktopOnly=1`r`nX=$X`r`nY=300`r`n[DeepSeek]`r`nEnabled=1`r`nApiKey=`r`n" + ($off -join ''), [Text.Encoding]::Unicode)
$script:bad = 0
function Check($c, $m) { if ($c) { "ok  $m" } else { $script:bad++; "FAIL $m" } }
function Pump($ms) { $t = [Environment]::TickCount + $ms; while ([Environment]::TickCount -lt $t) { [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 20 } }
function Rect { $r = New-Object L+R; [void][L]::GetWindowRect($w, [ref]$r); $r }
function Visible { $r = Rect; $q = New-Object L+P; $q.X = ($r.L + $r.Rt) / 2; $q.Y = ($r.T + $r.B) / 2; [L]::WindowFromPoint($q) -eq $w }
function OnDesktop { [L]::Cls([L]::GetForegroundWindow()) -in 'Progman', 'WorkerW' }
function Top { ([L]::GetWindowLongW($w, -20) -band 8) -ne 0 }
$env:USAGEWIDGET_INSTANCE = 'layer-test'   # 不与正在使用的悬浮窗冲突
$p = Start-Process "$dir\UsageWidget.exe" -PassThru; $form = $null; $shown = $false
try {
  $w = [IntPtr]::Zero
  for ($i = 0; $i -lt 50 -and $w -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $w = [L]::Find($p.Id) }
  if ($w -eq [IntPtr]::Zero) { throw '悬浮窗没有启动' }
  $form = New-Object Windows.Forms.Form -Property @{ StartPosition = 'Manual'; Left = $X - 50; Top = 250; Width = 900; Height = 600; Text = 'layer test' }
  $form.Show(); $form.Activate(); Pump 700
  Check (-not (Top)) '桌面模式不置顶'
  Check (-not (Visible)) '被普通窗口遮住'
  Check ([L]::Z($w) -gt [L]::Z($form.Handle)) '层级低于普通窗口'
  [L]::WinD(); $shown = $true
  for ($i = 0; $i -lt 20 -and -not (OnDesktop); $i++) { Pump 100 }
  Check (OnDesktop) "Win+D 已显示桌面（前台：$([L]::Cls([L]::GetForegroundWindow()))）"
  Pump 700
  Check (Visible) '显示桌面时可见'
  [L]::WinD(); $shown = $false; Pump 1000
  $form.Activate(); Pump 600
  Check (-not (Visible)) '恢复窗口后重新位于下方'
  [void][L]::SendMessageW($w, 0x111, [IntPtr]490, 0); Pump 200
  Check ((Top) -and (Visible)) '切换为始终置顶'
  [void][L]::SendMessageW($w, 0x111, [IntPtr]492, 0); Pump 300
  Check (-not (Top) -and -not (Visible)) '切回只在桌面显示'
  $r = Rect; $w0 = $r.Rt - $r.L
  [void][L]::SendMessageW($w, 0x111, [IntPtr]475, 0); $r = Rect
  Check ([Math]::Abs(($r.Rt - $r.L) - 1.5 * $w0) -le 1) "菜单 150%：$w0 -> $($r.Rt - $r.L) px"
  [void][L]::SendMessageW($w, 0x20A, [IntPtr]((120 -shl 16) -bor 8), 0); $r = Rect
  Check ([Math]::Abs(($r.Rt - $r.L) - 1.55 * $w0) -le 1) 'Ctrl+滚轮 +5%'
  $ini = [IO.File]::ReadAllText("$dir\UsageWidget.ini")
  Check ($ini -match 'DesktopOnly=1' -and $ini -match 'Scale=155') '设置已保存'
} finally {
  if ($shown -and (OnDesktop)) { [L]::WinD() }
  if ($form) { $form.Close() }
  if ($w) { [void][L]::PostMessageW($w, 0x111, [IntPtr]12, 0) }
  if (-not $p.WaitForExit(3000)) { $p.Kill(); $p.WaitForExit() }
  Remove-Item -Recurse -Force $dir
}
exit $script:bad
