# Runs the game and writes its full Windows exit code (bash only sees the low byte) to Saved/Logs/Views-Exit.txt.
# usage: powershell -NoProfile -File Tools/run_exit.ps1 <seconds> <exe> <args...>
$Secs = [int]$args[0]; $Exe = $args[1]; $Rest = @($args | Select-Object -Skip 2)
$Out = Join-Path $PSScriptRoot '..\Saved\Logs\Views-Exit.txt'
$p = Start-Process -FilePath $Exe -ArgumentList $Rest -PassThru -NoNewWindow
$h = $p.Handle   # (kept, so the exit code can be read after it ends)
# (owner 2026-11-29: "I would like to see the test going on my screen" - the Claude window kept the front and the game
#  ran behind it.) While it runs, the game is brought to the front whenever the Claude app (or nothing) has it; a
#  window he picked himself is left alone.
Add-Type @"
using System; using System.Runtime.InteropServices;
public class ADPWin { [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); [DllImport("user32.dll")] public static extern int GetWindowThreadProcessId(IntPtr h, out int p); }
"@
$End = (Get-Date).AddSeconds($Secs)
while (-not $p.WaitForExit(2000)) {
  if ((Get-Date) -gt $End) { $p.Kill(); "timeout after $Secs s" | Out-File -Encoding utf8 $Out; exit 124 }
  try {
    $p.Refresh(); $gw = $p.MainWindowHandle
    if ($gw -ne [IntPtr]::Zero) {
      $fw = [ADPWin]::GetForegroundWindow(); $fp = 0; [void][ADPWin]::GetWindowThreadProcessId($fw, [ref]$fp)
      $fn = if ($fp) { (Get-Process -Id $fp -ErrorAction SilentlyContinue).ProcessName } else { '' }
      if ($fw -ne $gw -and ($fn -eq '' -or $fn -eq 'claude' -or $fn -eq 'Claude' -or $fn -eq 'explorer')) { [void][ADPWin]::ShowWindow($gw, 9); [void][ADPWin]::SetForegroundWindow($gw) }
    }
  } catch {}
}
$c = $p.ExitCode
$n = switch ('{0:X8}' -f $c) { 'C0000005' {'access violation'} 'C00000FD' {'stack overflow'} 'C0000409' {'fast fail / stack buffer'} 'C0000374' {'heap damaged'} 'C000007F' {'disk full'} 'C0000017' {'no memory'} 'C000001D' {'illegal instruction'} 'E06D7363' {'C++ exception'} '887A0005' {'GPU device removed'} '887A0006' {'GPU hung'} '80000003' {'breakpoint'} default {'?'} }
("{0} (0x{1:X8}, {2})" -f $c, $c, $n) | Out-File -Encoding utf8 $Out
exit ($c -band 255)
