# capture_console.ps1 - run a .bat in a real Windows console window (conhost)
# and save a genuine pixel capture of that window via Win32 PrintWindow.
param([Parameter(Mandatory)][string]$Bat, [Parameter(Mandatory)][string]$Out,
      [int]$Cols = 132, [int]$Lines = 46, [int]$TimeoutSec = 900, [int]$WinW = 1700, [int]$WinH = 1000)
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class CapW {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int hh, bool repaint);
  public delegate bool EnumCb(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumCb cb, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetWindowText(IntPtr h, System.Text.StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  public static IntPtr FindContaining(string part) {
    IntPtr found = IntPtr.Zero;
    EnumWindows((h, l) => {
      var sb = new System.Text.StringBuilder(512); GetWindowText(h, sb, 512);
      if (IsWindowVisible(h) && sb.ToString().Contains(part)) { found = h; return false; }
      return true; }, IntPtr.Zero);
    return found; }
}
"@
$done = [IO.Path]::Combine($env:TEMP, "capdone_" + [Guid]::NewGuid().ToString("N") + ".txt")
$title = "dbdaa-capture-" + [Guid]::NewGuid().ToString("N").Substring(0, 8)
$arg = "/k title $title& call `"$Bat`" & echo done> `"$done`""
$p = Start-Process -FilePath "$env:WINDIR\System32\conhost.exe" -ArgumentList "cmd.exe $arg" -PassThru
$t0 = Get-Date
while (-not (Test-Path $done)) { Start-Sleep -Milliseconds 300; if (((Get-Date) - $t0).TotalSeconds -gt $TimeoutSec) { break } }
Start-Sleep -Milliseconds 900
$h = [IntPtr]::Zero
for ($k = 0; $k -lt 25 -and $h -eq [IntPtr]::Zero; $k++) {
  $h = [CapW]::FindContaining($title)
  if ($h -eq [IntPtr]::Zero) { Start-Sleep -Milliseconds 200 }
}
if ($h -eq [IntPtr]::Zero) { Write-Error "no console window handle"; exit 1 }
[CapW]::MoveWindow($h, 0, 0, $WinW, $WinH, $true) | Out-Null   # conhost clamps to the buffer size
[CapW]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 700
$r = New-Object CapW+RECT
[CapW]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $hh = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap $w, $hh
$g = [System.Drawing.Graphics]::FromImage($bmp)
$hdc = $g.GetHdc(); [CapW]::PrintWindow($h, $hdc, 2) | Out-Null; $g.ReleaseHdc($hdc); $g.Dispose()
$bmp.Save($Out, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
Get-CimInstance Win32_Process -Filter "Name='cmd.exe'" | Where-Object { $_.CommandLine -like "*$title*" } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
Remove-Item $done -ErrorAction SilentlyContinue
Write-Output "captured $Out ($w x $hh)"
