# 실기에 복사할 배포 폴더(dist\MICROWEB)를 만든다
#
#   .\devtest\mkdist.ps1
#   .\devtest\mkdist.ps1 -Out C:\TEMP\MICROWEB -Zip C:\TEMP\microweb.zip     배포용 ZIP 도 만든다 (절대 경로)
#
# MICROWEB.EXE 는 압축하지 않는다. 화면 모드별 그리기 코드가 Watcom 오버레이로 실행 파일 뒤에
# 붙어 있는데, LZEXE 는 이 부분을 살리지 못해 압축본은 어느 모드에서도 실행되지 않는다
#
# 한글 글꼴 파일(HAN*.FNT)은 저장소 루트에 있어야 한다: python tools\hangul\hgfont.py --defaults

param(
	[string]$Out = '',
	[string]$Zip = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if ($Out -eq '') { $Out = Join-Path $root 'dist\MICROWEB' }

if (Test-Path $Out) { Remove-Item -Recurse -Force $Out }
New-Item -ItemType Directory -Force $Out | Out-Null

Copy-Item (Join-Path $root 'project\DOS\MicroWeb.exe') (Join-Path $Out 'MICROWEB.EXE')
foreach ($dat in 'CGA', 'EGA', 'Default', 'LowRes') {
	Copy-Item (Join-Path $root "$dat.dat") (Join-Path $Out ($dat.ToUpper() + '.DAT'))
}
# Start page opened when MicroWeb runs without a URL, meant to be edited by the user
Copy-Item (Join-Path $root 'examples\HOME.HTM') (Join-Path $Out 'HOME.HTM')

# The sample portal, linked from the start page, shows Hangul without a network
Copy-Item -Recurse (Join-Path $root 'examples\portal') (Join-Path $Out 'PORTAL')

$fonts = @(Get-ChildItem $root -Filter 'HAN*.FNT')
if ($fonts.Count -eq 0) { throw 'no HAN*.FNT files: run python tools\hangul\hgfont.py --defaults' }
$fonts | Copy-Item -Destination $Out

# Galmuri is under the SIL Open Font License, which must travel with the font files
Copy-Item (Join-Path $root 'tools\hangul\fonts\Galmuri-LICENSE.txt') (Join-Path $Out 'GALMURI.TXT')

# MicroWeb and mTCP are under the GNU General Public License
Copy-Item (Join-Path $root 'COPYING.md') (Join-Path $Out 'COPYING.TXT')

$readme = @'
MicroWeb Hangul support
=======================

*** HP 200LX: the only fonts needed are HAN1.FNT, HAN2.FNT and HAN3.FNT ***
Keep them with MICROWEB.EXE and DEFAULT.DAT. HANCGA*.FNT, HANLOW*.FNT and the
other .DAT files can be deleted.

Hangul glyphs are read from these files next to MICROWEB.EXE:

  HAN1.FNT  HAN2.FNT  HAN3.FNT        small, medium and large text: HP 200LX,
                                      VGA, EGA 640x350, Hercules, VESA
  HANCGA1-3.FNT                       used first in CGA 640x200, EGA 640x200,
                                      PC1512 and composite modes
  HANLOW1-3.FNT                       used first in 320x200 modes and HP 95LX

A missing size is drawn with the nearest size that is present, and the status
bar says so once a page with Hangul has loaded. Replace a file to change the
font; tools\hangul\hgfont.py in the source converts a BDF font.

Options (anywhere on the command line):
  -italic=N        italic lean for all text: 0 none, 1 one pixel, 2 two pixels
                   (default 2)
  -hgbold=none     draw Hangul without bold (default smears like Latin text)
  -hgcache=N       glyphs kept in memory per size: 16-1024, default 128;
                   100 take about 11K, lowered when memory is short
  -hgpre=N         load the N most common syllables at start-up (0-281)
  -hgstore=MODE    auto, file, xms or ems: where KS X 1001 glyphs are kept
  -nohangul        do not load Hangul fonts

Start page: HOME.HTM next to MICROWEB.EXE (or in the current directory)
opens when no URL is given; edit it freely. -nohome starts with an empty page.
F1 shows all keys and options, F10 opens the menu bar.

Keys: k shows the Hangul fonts in use, cache hits/misses per size, memory
      used and total time spent loading glyphs
      m shows the general memory report

Program: GNU General Public License (see COPYING.TXT), source code at
         https://github.com/e6a6/MicroWeb-kr
Fonts: Galmuri by Lee Minseo, SIL Open Font License 1.1 (see GALMURI.TXT).
'@
Set-Content -Path (Join-Path $Out 'HANGUL.TXT') -Value ($readme -replace "`r?`n", "`r`n") -Encoding ascii -NoNewline

$size = (Get-ChildItem -Recurse $Out | Measure-Object -Property Length -Sum).Sum
"{0}  ({1:N0} KB)" -f $Out, ($size / 1KB)

if ($Zip -ne '') {
	if (Test-Path $Zip) { Remove-Item -Force $Zip }
	# Not Compress-Archive: it writes paths with backslashes, which other unzip programs take for file names
	Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
	$parent = (Split-Path -Parent (Resolve-Path $Out).Path).TrimEnd('\') + '\'
	$archive = [IO.Compression.ZipFile]::Open($Zip, 'Create')
	foreach ($file in Get-ChildItem -Recurse -File $Out) {
		$entry = $file.FullName.Substring($parent.Length).Replace('\', '/')
		[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $entry)
	}
	$archive.Dispose()
	"{0}  ({1:N0} KB)" -f $Zip, ((Get-Item $Zip).Length / 1KB)
}
