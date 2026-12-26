# 管理窗口 + 悬浮窗联动测试：在临时目录启动 exe 副本，用窗口消息填写表单。
param([string]$Exe, [string]$Url, [string]$Key, [string]$Shots)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class W {
  public delegate bool E(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(E e, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="SendMessageW")] public static extern IntPtr SendS(IntPtr h, uint m, IntPtr w, string l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="SendMessageW")] public static extern IntPtr SendB(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32.dll", EntryPoint="SendMessageW")] public static extern IntPtr Send(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  public struct R { public int L, T, Rt, B; }
  public static IntPtr Find(string dir, string cls) {
    IntPtr f = IntPtr.Zero;
    EnumWindows((h, l) => { var s = new StringBuilder(99); GetClassNameW(h, s, 99);
      if (s.ToString() != cls) return true; uint p; GetWindowThreadProcessId(h, out p);
      try { if (System.Diagnostics.Process.GetProcessById((int)p).MainModule.FileName.StartsWith(dir, StringComparison.OrdinalIgnoreCase)) { f = h; return false; } } catch {}
      return true; }, IntPtr.Zero);
    return f;
  }
}
'@
[void][W]::SetProcessDpiAwarenessContext([IntPtr]-4)
$dir = Join-Path ([IO.Path]::GetTempPath().TrimEnd('\')) ("uwm-" + [guid]::NewGuid().ToString('N').Substring(0, 8))
[void](New-Item -ItemType Directory $dir); $dir = (Get-Item $dir).FullName
Copy-Item $Exe "$dir\UsageWidget.exe"
$off = 'Codex','Antigravity','Muse','DeepSeek','Claude' | ForEach-Object { "[$_]`r`nEnabled=0`r`n" }
[IO.File]::WriteAllText("$dir\UsageWidget.ini", "[General]`r`nLanguage=zh`r`nBgOpacity=255`r`nX=300`r`nY=300`r`n" + ($off -join ''), [Text.Encoding]::Unicode)
function Wait-For($what, [scriptblock]$f) { for ($i = 0; $i -lt 80; $i++) { $r = & $f; if ($r -and $r -ne [IntPtr]::Zero) { return $r }; Start-Sleep -Milliseconds 100 }; throw "timeout: $what" }
function Set-Text($id, $t) { [void][W]::SendS([W]::GetDlgItem($m, $id), 0xC, 0, $t) }
function Get-Text($id) { $b = [Text.StringBuilder]::new(9000); [void][W]::SendB([W]::GetDlgItem($m, $id), 0xD, 9000, $b); $b.ToString() }
function Click($id) { [void][W]::Send([W]::GetDlgItem($m, $id), 0xF5, 0, 0) }
function Pick($i) { [void][W]::Send([W]::GetDlgItem($m, 15), 0x14E, $i, 0); [void][W]::Send($m, 0x111, [IntPtr]((1 -shl 16) -bor 15), [W]::GetDlgItem($m, 15)) }
function Shot($h, $name) { $r = New-Object W+R; [void][W]::GetWindowRect($h, [ref]$r); $b = [Drawing.Bitmap]::new($r.Rt - $r.L, $r.B - $r.T); $g = [Drawing.Graphics]::FromImage($b); $dc = $g.GetHdc(); [void][W]::PrintWindow($h, $dc, 2); $g.ReleaseHdc($dc); $b.Save("$Shots\$name.png"); $g.Dispose(); $b.Dispose(); $r.B - $r.T }
function Assert($c, $msg) { if (-not $c) { throw "FAIL: $msg" } else { "ok  $msg" } }
function Tested { Wait-For 'test result' { $t = Get-Text 20; if ($t -and $t -notmatch '查询中') { $t } } }
$env:USAGEWIDGET_INSTANCE = 'manager-test'   # 不与正在使用的悬浮窗冲突
$p = Start-Process "$dir\UsageWidget.exe" -PassThru
try {
  $w = Wait-For 'widget' { [W]::Find($dir, 'UsageWidgetWnd') }
  Start-Sleep -Milliseconds 300
  $h0 = Shot $w 'live-empty'
  [void][W]::PostMessageW($w, 0x111, 13, 0)   # ID_SITES，与点击右键菜单相同
  $m = Wait-For 'manager' { [W]::Find($dir, 'UsageWidgetRelaySites') }
  Start-Sleep -Milliseconds 400
  Click 1; Assert ((Get-Text 20) -match '站点地址') '空表单不能保存'
  Set-Text 12 '我的中转站'; Set-Text 13 "$Url/ok/v1"; Set-Text 14 $Key; Click 30
  Assert ((Tested) -match '\$12\.34') "测试查询 usage: $(Get-Text 20)"
  Click 1; Assert ((Get-Text 20) -eq '已保存') '保存站点 1'
  Click 11; Pick 1; Set-Text 12 '额度站 & B'; Set-Text 13 "$Url/ok"; Set-Text 14 $Key; Set-Text 17 '500000'; Click 30
  Assert ((Tested) -match '\$10\.00.*\$2\.00.*vip') "测试查询 quota: $(Get-Text 20)"
  Click 1; Shot $m 'manager' | Out-Null
  Click 11; Pick 2; Assert ((Get-Text 16) -match 'extractor') '自定义以内置模板为起点'
  Set-Text 16 "({`r`n  request: { url: `"{{baseUrl}}/v1/usage`", headers: { Authorization: `"Bearer {{apiKey}}`" } },`r`n  extractor: (r) => ({ remaining: r.remaining * 2, unit: 'CNY' })`r`n})"
  Set-Text 12 '自定义站'; Set-Text 13 "$Url/ok"; Set-Text 14 $Key; Click 30
  Assert ((Tested) -match '24\.68') "测试查询 custom: $(Get-Text 20)"
  Click 1; Assert ((Get-Content "$dir\sites\3.js" -Raw) -match 'remaining \* 2') '自定义模板已写入文件'
  Start-Sleep -Milliseconds 900
  $h3 = Shot $w 'live-three'; Assert ($h3 -gt $h0) "悬浮窗已自动更新 ($h0 -> $h3 px)"
  $ini = [IO.File]::ReadAllText("$dir\UsageWidget.ini"); Assert (-not $ini.Contains($Key) -and $ini.Contains('我的中转站')) '配置无明文 Key，中文正常'
  # 粘贴测试：只在剪贴板为文字或空时进行，结束后还原
  Add-Type -AssemblyName System.Windows.Forms
  $clip = [Windows.Forms.Clipboard]; $data = $clip::GetDataObject()
  if (-not $data -or $data.GetFormats().Count -eq 0 -or $clip::ContainsText()) {
    $old = $clip::GetText(); $tpl = [IO.File]::ReadAllText("$PSScriptRoot\user-template.js")
    try {
      Click 11; Pick 1; Set-Text 13 "$Url/ok/v1/"; Set-Text 14 $Key
      $clip::SetText($tpl); [void][W]::Send([W]::GetDlgItem($m, 16), 0x302, 0, 0)
      $once = Get-Text 16; [void][W]::Send([W]::GetDlgItem($m, 16), 0x102, 0x16, 0)
      Assert ($once -eq (Get-Text 16) -and ($once -replace '\s') -eq ($tpl -replace '\s')) '粘贴模板会替换原内容，重复粘贴也不叠加'
      Assert ([W]::Send([W]::GetDlgItem($m, 15), 0x147, 0, 0) -eq [IntPtr]2) '粘贴后自动切到自定义'
      Click 30; Assert ((Tested) -match '\$12\.34') "测试查询粘贴的模板: $(Get-Text 20)"
    } finally { if ($old) { $clip::SetText($old) } else { $clip::Clear() } }
    [void][W]::Send([W]::GetDlgItem($m, 10), 0x186, 2, 0); [void][W]::Send($m, 0x111, [IntPtr]((1 -shl 16) -bor 10), [W]::GetDlgItem($m, 10))
  } else { 'skip 剪贴板中有非文字内容，跳过粘贴测试' }
  Click 31; Assert ((Get-Text 31) -match '确认') '删除需要二次确认'
  Click 31; Assert (-not (Test-Path "$dir\sites\3.js")) '删除站点 3'
  Start-Sleep -Milliseconds 500; $h2 = Shot $w 'live-two'; Assert ($h2 -lt $h3) '悬浮窗已移除该站点'
  $p.Refresh(); "mem private {0:n1} MB, working set {1:n1} MB" -f ($p.PrivateMemorySize64 / 1MB), ($p.WorkingSet64 / 1MB)
  [void][W]::PostMessageW($m, 0x10, 0, 0); [void][W]::PostMessageW($w, 0x111, 12, 0)
  Assert ($p.WaitForExit(4000)) '正常退出'
} finally {
  Get-Process UsageWidget -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$dir\*" } | Stop-Process -Force
  Start-Sleep -Milliseconds 300; Remove-Item $dir -Recurse -Force
}
