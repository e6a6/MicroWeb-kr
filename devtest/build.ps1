# OpenWatcom 1.9 (C:\WATCOM) 로 DOS 빌드
param([switch]$Clean)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dosDir = Join-Path $root 'project\DOS'

$env:WATCOM = 'C:\WATCOM'
$env:INCLUDE = 'C:\WATCOM\h'
$env:EDPATH = 'C:\WATCOM\eddat'
$env:LIBDOS = 'C:\WATCOM\lib286\dos;C:\WATCOM\lib286'
# 빌드 중 생성되는 ptach.exe 를 찾을 수 있도록 project\DOS 를 PATH 앞에 둔다
$env:PATH = "$dosDir;C:\WATCOM\binnt;C:\WATCOM\binw;$env:PATH"

Push-Location $dosDir
try {
	if ($Clean) { Remove-Item -Force -ErrorAction SilentlyContinue *.obj, MicroWeb.exe, map.map }
	& wmake.exe -h
	if ($LASTEXITCODE -ne 0) { throw "wmake failed ($LASTEXITCODE)" }
	Get-Item MicroWeb.exe | Select-Object Name, Length
}
finally { Pop-Location }
