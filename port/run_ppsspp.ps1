# Runs the built EBOOT in PPSSPP, saves screenshots to build/, then closes it.
param(
	[int]$SecondsPerShot = 4,
	[int]$Shots = 2,
	[string]$Eboot = "$PSScriptRoot\dist\TH02PSP\EBOOT.PBP",
	[string]$Name = 'screenshot'
)
$ErrorActionPreference = 'Stop'
$port = $PSScriptRoot
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class Win {
	[DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr w, IntPtr dc, uint flags);
	[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out Rect r);
	[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
	public struct Rect { public int L, T, R, B; }
}
'@
[Win]::SetProcessDPIAware() | Out-Null
$emulator = Start-Process "$port\..\tools\ppsspp\PPSSPPWindows64.exe" -PassThru -ArgumentList '--windowed', "`"$Eboot`""
try {
	foreach ($shot in 1..$Shots) {
		Start-Sleep $SecondsPerShot
		$emulator.Refresh()
		if ($emulator.HasExited) { throw "PPSSPP exited early with code $($emulator.ExitCode)" }
		$r = New-Object Win+Rect
		[Win]::GetWindowRect($emulator.MainWindowHandle, [ref]$r) | Out-Null
		$bitmap = New-Object Drawing.Bitmap ($r.R - $r.L), ($r.B - $r.T)
		$graphics = [Drawing.Graphics]::FromImage($bitmap)
		$dc = $graphics.GetHdc()
		[Win]::PrintWindow($emulator.MainWindowHandle, $dc, 2) | Out-Null
		$graphics.ReleaseHdc($dc)
		$bitmap.Save("$port\build\$Name$shot.png")
	}
} finally {
	if (-not $emulator.HasExited) { Stop-Process -Id $emulator.Id }
}
