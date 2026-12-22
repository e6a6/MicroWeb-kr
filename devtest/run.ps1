# MicroWeb 한글 지원 개발용 DOSBox-X 실행 스크립트
#
# 예)
#   .\devtest\run.ps1 -Profile cga  -Video a -Page devtest\pages\KOUTF8.HTM
#   .\devtest\run.ps1 -Profile lx   -Video b -Page devtest\pages\KOEUCKR.HTM -Screenshot out.png
#   .\devtest\run.ps1 -Profile vga  -Video i -Net -Page http://10.0.2.2:8000/KOUTF8.HTM
#
# Profile:
#   cga  - CGA CRT, 8088 급 속도, 640K, EMS/XMS 없음, 4:3 종횡비 보정(세로로 긴 픽셀)
#   lx   - HP 200LX 근사: CGA, 186 급 속도, 640K, EMS/XMS 없음, 종횡비 보정 없음(정사각 픽셀)
#   vga  - VGA, 286 급 속도, 4MB(EMS/XMS 있음)
#   fast - 반복 개발용, VGA, 최대 속도
#
# Video: MicroWeb -video= 문자 (a=CGA 640x200, b=Palmtop CGA, i=VGA 640x480 16색 ...)

param(
	[ValidateSet('cga', 'lx', 'vga', 'fast')]
	[string]$Profile = 'cga',
	[string]$Video = 'a',
	[string]$Page = 'devtest\pages\KOUTF8.HTM',
	[string]$Exe = 'project\DOS\MicroWeb.exe',
	[string]$Extra = '',
	[switch]$Net,
	[string]$Screenshot = '',
	[int]$Wait = 8,
	# 페이지가 뜬 뒤 에뮬레이터 안에서 차례로 칠 키 (예: '{TAB}', '{ENTER}', 'k', 'end')
	[string[]]$Keys = @(),
	[int]$KeyWait = 6,
	# 프로필의 CPU 속도 대신 쓸 값 (예: 'max'). 화면 캡처만 할 때 시간을 줄인다
	[string]$Cycles = '',
	# 화면 캡처에서 마우스 커서가 글자를 가리지 않도록 마우스 드라이버를 끈다
	[switch]$NoMouse,
	# 0이 아니면 실행 전에 빈 기본 메모리를 이 시드의 무작위 값으로 채운다 (실기처럼 쓰레기 값이 남은 상태)
	[int]$Fill = 0,
	# -Keys 다음에 창을 앞으로 가져와 SendKeys 형식으로 보낼 키 (예: '+ Rkqt'). AUTOTYPE 은 Shift 를
	# 누른 채 칠 수 없으므로 Shift+Space, 대문자 같은 조합은 이것으로 보낸다. 캡처할 때만 쓰인다
	[string]$Send = '',
	# 프로필의 DOSBox-X machine 대신 쓸 값 (PowerShell 변수는 대소문자를 가리지 않아 -Machine 이 아니다) (예: VESA 모드는 'svga_s3', Hercules 는 'hercules')
	[string]$MachineType = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dosbox = 'C:\DOSBox-X\dosbox-x.exe'
$outDir = Join-Path $PSScriptRoot 'out'
New-Item -ItemType Directory -Force $outDir | Out-Null

switch ($Profile) {
	'cga'  { $machine = 'cga';     $cputype = '8086'; $cpuCycles = 'fixed 300';  $memkb = 640;  $ems = 'false'; $xms = 'false'; $aspect = 'true'  }
	'lx'   { $machine = 'cga';     $cputype = '8086'; $cpuCycles = 'fixed 700';  $memkb = 640;  $ems = 'false'; $xms = 'false'; $aspect = 'false' }
	'vga'  { $machine = 'vgaonly'; $cputype = '286';  $cpuCycles = 'fixed 3000'; $memkb = 4096; $ems = 'true';  $xms = 'true';  $aspect = 'true'  }
	'fast' { $machine = 'vgaonly'; $cputype = 'auto'; $cpuCycles = 'max';        $memkb = 4096; $ems = 'true';  $xms = 'true';  $aspect = 'true'  }
}

# PowerShell names ignore case, so the profile value can't share the name of the -Cycles parameter
if ($Cycles -ne '') { $cpuCycles = $Cycles }
if ($MachineType -ne '') { $machine = $MachineType }
$mouse = if ($NoMouse) { 'false' } else { 'true' }

$netLines = ''
$ne2000 = 'false'
if ($Net) {
	$ne2000 = 'true'
	# DHCP 가 MTCP.CFG 를 덮어쓰므로 저장소의 net\MTCP.CFG 대신 out 폴더의 사본을 쓴다
	Copy-Item (Join-Path $root 'net\MTCP.CFG') (Join-Path $outDir 'MTCP.CFG') -Force
	$netLines = @"
SET MTCPCFG=C:\devtest\out\MTCP.CFG
net\NE2000 0x60 3 0x300
net\DHCP
"@
}

$dosExe = $Exe -replace '/', '\'
$dosPage = $Page -replace '/', '\'
# 캡처할 때는 MicroWeb이 끝나도 DOS 프롬프트에 남겨서 종료 메시지를 볼 수 있게 한다
$exitLine = if ($Screenshot -ne '') { 'rem' } else { 'exit' }
# SendKeys style names ({ESC}, {END}) become DOSBox-X AUTOTYPE key names
$keyNames = $Keys | ForEach-Object { $_.Trim('{', '}').ToLower() }
$typeLine = if ($Keys.Count -gt 0) { "AUTOTYPE -w $Wait -p 0.6 " + ($keyNames -join ' ') } else { 'rem' }
$fillLine = if ($Fill -ne 0) { "devtest\out\FILLMEM.EXE $Fill" } else { 'rem' }

$conf = @"
[sdl]
autolock=false
output=surface
priority=higher,higher
[dosbox]
machine=$machine
memsizekb=$memkb
captures=devtest\out
[render]
aspect=$aspect
[cpu]
cputype=$cputype
cycles=$cpuCycles
[dos]
ems=$ems
xms=$xms
int33=$mouse
[ne2000]
ne2000=$ne2000
nicbase=300
nicirq=3
backend=slirp
[autoexec]
mount C "$root"
c:
$netLines
$fillLine
$typeLine
$dosExe -video=$Video $Extra $dosPage
$exitLine
"@

$confPath = Join-Path $outDir "dosbox-$Profile.conf"
Set-Content -Path $confPath -Value $conf -Encoding ascii

$proc = Start-Process -FilePath $dosbox -ArgumentList @('-nopromptfolder', '-defaultdir', "`"$root`"", '-conf', "`"$confPath`"") -PassThru

if ($Screenshot -ne '') {
	Add-Type -AssemblyName System.Drawing
	Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class MwWin {
	[StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
	[DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
	[DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint flags);
	[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
	[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
	[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
	[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
	[DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
	[DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
	[StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
}
'@
	# Without this a scaled display reports a smaller window than PrintWindow draws and the picture is cut off
	[MwWin]::SetProcessDPIAware() | Out-Null
	# Keys are typed inside the emulator by AUTOTYPE, so nothing here needs the window in front
	$typing = if ($Keys.Count -gt 0) { [int]($Keys.Count * 0.6) + 1 + $KeyWait } else { 0 }
	Start-Sleep -Seconds ($Wait + $typing)
	$proc.Refresh()
	if ($proc.HasExited) { throw 'DOSBox-X closed before the screenshot' }
	$h = $proc.MainWindowHandle
	if ($Send -ne '') {
		# Shifted keys need real key events, so these go to the window in front one at a time
		Add-Type -AssemblyName System.Windows.Forms
		$previous = [MwWin]::GetForegroundWindow()
		[MwWin]::SetForegroundWindow($h) | Out-Null
		Start-Sleep -Milliseconds 500
		foreach ($token in [regex]::Matches($Send, '\{[^}]+\}|[+^%]?.')) {
			[System.Windows.Forms.SendKeys]::SendWait($token.Value)
			Start-Sleep -Milliseconds 300
		}
		# DOSBox-X can stop updating the screen once it loses focus, so let it catch up first
		Start-Sleep -Seconds 2
		[MwWin]::SetForegroundWindow($previous) | Out-Null
	}
	# PrintWindow draws the window itself, so other windows on top never end up in the picture
	$wr = New-Object MwWin+RECT
	[MwWin]::GetWindowRect($h, [ref]$wr) | Out-Null
	$cr = New-Object MwWin+RECT
	[MwWin]::GetClientRect($h, [ref]$cr) | Out-Null
	$pt = New-Object MwWin+POINT
	[MwWin]::ClientToScreen($h, [ref]$pt) | Out-Null
	$full = New-Object System.Drawing.Bitmap ($wr.R - $wr.L), ($wr.B - $wr.T)
	$g = [System.Drawing.Graphics]::FromImage($full)
	$hdc = $g.GetHdc()
	[MwWin]::PrintWindow($h, $hdc, 2) | Out-Null
	$g.ReleaseHdc($hdc)
	$g.Dispose()
	$area = New-Object System.Drawing.Rectangle ($pt.X - $wr.L), ($pt.Y - $wr.T), ($cr.R - $cr.L), ($cr.B - $cr.T)
	$bmp = $full.Clone($area, $full.PixelFormat)
	$full.Dispose()
	$shotPath = if ([System.IO.Path]::IsPathRooted($Screenshot)) { $Screenshot } else { Join-Path $outDir $Screenshot }
	$bmp.Save($shotPath, [System.Drawing.Imaging.ImageFormat]::Png)
	$bmp.Dispose()
	Stop-Process -Id $proc.Id -Force
	Write-Output "screenshot: $shotPath"
}
