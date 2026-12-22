# 실기에 복사할 배포 폴더(dist\MICROWEB)를 만든다
#
#   .\devtest\mkdist.ps1
#
# MICROWEB.EXE 는 압축하지 않는다. 화면 모드별 그리기 코드가 Watcom 오버레이로 실행 파일 뒤에
# 붙어 있는데, LZEXE 는 이 부분을 살리지 못해 압축본은 어느 모드에서도 실행되지 않는다
#
# 한글 글꼴 파일(HAN*.FNT)은 저장소 루트에 있어야 한다: python tools\hangul\hgfont.py --defaults

param(
	[string]$Out = ''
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
Copy-Item (Join-Path $root 'HOME.HTM') (Join-Path $Out 'HOME.HTM')

$fonts = @(Get-ChildItem $root -Filter 'HAN*.FNT')
if ($fonts.Count -eq 0) { throw 'no HAN*.FNT files: run python tools\hangul\hgfont.py --defaults' }
$fonts | Copy-Item -Destination $Out

# Galmuri is under the SIL Open Font License, which must travel with the font files
Copy-Item (Join-Path $root 'tools\hangul\fonts\Galmuri-LICENSE.txt') (Join-Path $Out 'GALMURI.TXT')

$readme = @'
MicroWeb Hangul support
=======================

Hangul glyphs are read from these files next to MICROWEB.EXE:

  HAN1.FNT  HAN2.FNT  HAN3.FNT        small, medium and large text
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

Fonts: Galmuri by Lee Minseo, SIL Open Font License 1.1 (see GALMURI.TXT).
'@
Set-Content -Path (Join-Path $Out 'HANGUL.TXT') -Value ($readme -replace "`r?`n", "`r`n") -Encoding ascii -NoNewline

$size = (Get-ChildItem -Recurse $Out | Measure-Object -Property Length -Sum).Sum
"{0}  ({1:N0} KB)" -f $Out, ($size / 1KB)
