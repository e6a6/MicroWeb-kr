#!/bin/sh
# OpenWatcom 1.9 (C:\WATCOM) 로 DOS 빌드. Git Bash 에서 실행: sh devtest/build.sh [quick]
# 기능을 빼려면 FEATURES 로 넘긴다 (src/Features.h): FEATURES="-dMW_FEATURE_MENU=0" sh devtest/build.sh
# Makefile 은 헤더 의존성을 추적하지 않으므로 기본은 전체 재빌드다. quick 은 바뀐 .cpp 만 다시 컴파일한다
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DOSDIR="$ROOT/project/DOS"

export WATCOM='C:\WATCOM'
export INCLUDE='C:\WATCOM\h'
export EDPATH='C:\WATCOM\eddat'
export LIBDOS='C:\WATCOM\lib286\dos;C:\WATCOM\lib286'
# 빌드 중 생성되는 ptach.exe 를 찾을 수 있도록 project/DOS 를 PATH 앞에 둔다
export PATH="$DOSDIR:/c/WATCOM/binnt:/c/WATCOM/binw:$PATH"

cd "$DOSDIR" || exit 1
if [ "$1" != "quick" ]; then
	rm -f *.obj MicroWeb.exe map.map
fi

# 컴파일러의 줄 수 보고는 빼고 경고/오류와 결과만 보여준다
wmake -h ${FEATURES:+"FEATURES=$FEATURES"} 2>&1 | grep -v "lines, included\|^wpp \|^wasm \|^\s*$"
status=${PIPESTATUS:-0}
ls -la MicroWeb.exe
