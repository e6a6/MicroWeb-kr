# MicroWeb 한글 지원

8088 / 640K / CGA 최소 사양을 유지하면서 한글을 표시하기 위한 도구와 파일 형식을 설명합니다.

## 구조

- **내부 문자 표현**: 파서는 지금처럼 페이지를 한 번만 디코딩해서 내부 코드로 저장합니다. 한글은 다른 문자가 쓰지 않는 리드 바이트로 표시합니다([src/Font.h](../../src/Font.h)).
  - `0x80`–`0x94` + 1바이트: KS X 1001 완성형 2,350자와 호환 자모 51자. 코드 값이 곧 글꼴 파일의 글리프 번호입니다.
  - `0x96` + 2바이트: 그 밖의 현대 한글 음절 8,822자.
  - 트레일 바이트는 모두 `0x80` 이상이라 공백, `<`, `&`, NUL을 찾는 기존 코드에 영향이 없습니다.
- **입력 문자셋**: UTF-8, EUC-KR, CP949(확장 영역 포함). `&#xAC00;` 같은 숫자 엔티티도 처리합니다. 한자는 `?`, 자주 쓰는 기호는 ASCII로 대체합니다.
- **출력 인코딩**: 링크의 한글은 경로를 UTF-8, 쿼리를 페이지 문자셋으로 퍼센트 인코딩합니다. 폼 값은 페이지 문자셋을 씁니다.
- **글꼴**: 완성형 글리프를 필요할 때 읽어 크기마다 작은 캐시(기본 128자)에 둡니다. EMS나 XMS가 있으면 KS 2,350자와 자모를 시작할 때 그쪽에 올려 둡니다. 한글 폭은 고정이라 줄바꿈 계산에는 글리프가 필요 없고, 화면에 그릴 때만 읽습니다.
- **그리기**: 모든 서피스의 `DrawString`은 `Font::FetchGlyph`로 글리프를 얻습니다. 영문은 기존과 같은 표 조회이고, 한글 리드 바이트일 때만 [src/Hangul.cpp](../../src/Hangul.cpp)로 갑니다.

## 한글 입력(IME)

- 두벌식 조합은 [src/HanIME.cpp](../../src/HanIME.cpp)가 맡고, 결과를 `Hangul::EncodeUnicode`로 내부 코드로 바꿔 입력 필드 버퍼에 넣습니다.
- 입력 필드의 커서 이동, Backspace/Delete, 마우스 위치 계산은 `Hangul::CharLength` / `PreviousCharPosition`으로 문자 단위로 동작합니다.
- 조합 중인 자모 단독 글자(ㄱ, ㅏ 등)도 내부 코드와 글꼴에 들어 있습니다.
- 전송 시 인코딩은 `Hangul::PercentEncode`가 처리합니다.

## 글꼴 파일

MicroWeb은 실행 파일 옆의 파일을 크기별로 찾습니다.

| 파일 | 쓰이는 곳 | 기본 글꼴 |
|---|---|---|
| `HAN1.FNT` `HAN2.FNT` `HAN3.FNT` | 작게(`<small>`) / 중간(본문, `<h3>`) / 크게(`<h1>`, `<h2>`) | 갈무리9 / 갈무리11 / 갈무리14 |
| `HANCGA1-3.FNT` | CGA 640×200, EGA 640×200, PC1512, 컴포지트에서 먼저 찾음 | 갈무리7 / 갈무리9 / 갈무리11 |
| `HANLOW1-3.FNT` | 320×200 모드, HP 95LX에서 먼저 찾음 | 갈무리7 / 갈무리9 / 갈무리11 |

- 파일에는 글리프와 기준선 위치만 들어 있습니다. 시작할 때 그 모드의 영문 글꼴 기준선에 맞춰 배치하고, 필요하면 줄 높이를 늘리며, `<pre>`에서는 영문 두 칸 폭을 씁니다.
- 어떤 크기의 파일이 없으면 가까운 크기(작은 쪽 먼저)로 그리고, 한글이 있는 페이지를 다 읽은 뒤 상태줄에 한 번 알립니다. 하나도 없으면 한글은 `?`로 나옵니다.
- 굵게는 영문처럼 1픽셀 번짐으로 그립니다(`-hgbold=none`으로 한글만 끌 수 있음). 기울임은 `-italic=0|1|2`로 모든 글자에 적용됩니다(기본 2).

```bash
python tools/hangul/hgtables.py                          # src/HangTab.inc (KS 표, 기호 표, 빈도 목록)
python tools/hangul/hgfont.py --defaults                 # 위 표의 파일 9개를 저장소 루트에 생성
python tools/hangul/hgfont.py my.bdf HAN2.FNT            # 다른 BDF 글꼴로 한 크기 교체
python tools/hangul/hgfont.py pixel.ttf HAN3.FNT --size 16   # 픽셀 TTF는 크기를 지정
```

파일 형식은 `hgfont.py` 맨 위 주석에 있습니다.

## 원본 글꼴

| 파일 | 글꼴 | 라이선스 |
|---|---|---|
| `fonts/Galmuri*.bdf` | 갈무리 v2.40.4, 이민서 | SIL OFL 1.1 |
| `fonts/neodgm.ttf` | Neo둥근모 v1.601, 정은빈 | SIL OFL 1.1 (견본 비교용, 기본 배포에는 쓰지 않음) |

배포할 때는 `GALMURI.TXT`(OFL 전문)를 함께 넣습니다(`devtest/mkdist.ps1`이 처리합니다).

## 시험 환경

- 빌드: `sh devtest/build.sh` (OpenWatcom 1.9가 `C:\WATCOM`에 있어야 합니다. Makefile이 헤더 의존성을 추적하지 않아서 기본이 전체 재빌드입니다)
- 실행: `.\devtest\run.ps1 -Profile lx -Video b -Page devtest\pages\SAMPLE.HTM` (프로필: `cga`, `lx`, `vga`, `fast`)
- 배포 폴더: `.\devtest\mkdist.ps1` → `dist\MICROWEB`

## 글꼴 견본 (MicroWeb 없이 비교)

`tools/hangul/specimen/`은 실제 영문 글꼴(.DAT)과 한글 후보를 MicroWeb과 같은 굵게·기울임·밑줄 규칙으로 그려 HTML 견본을 만듭니다. 백묵·도스 글꼴은 저장소에 넣지 않았으니 받은 폴더를 `HG_FONTDL`로 알려 줍니다(`baekmuk/*.bdf`, `dos/DOSSaemmul-16.bdf`).

```bash
HG_FONTDL=/path/to/fontdl python tools/hangul/specimen/make_specimens.py specimen.html
```

`fonts.extract_johab`은 8×4×4 벌식으로 조합된 완성형 글꼴에서 자모 344개를 역으로 뽑아냅니다. 도스샘물은 11,172자 전부가 그대로 재합성됩니다.
