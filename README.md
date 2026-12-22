# MicroWeb-kr
MicroWeb-kr is a fork of [MicroWeb](https://github.com/jhhoward/MicroWeb) by James Howard, a web browser for DOS that runs as a 16-bit real mode application and is designed to run on minimal hardware. This fork adds Korean (Hangul) display and input and keeps the original minimum requirements.

It is tested on a real HP 200LX, on an HP 200LX emulator (a modified MAME running a ROM dumped directly from a real unit), and in DOSBox-X, which is used for the other video modes.

[한국어 안내](#한국어-안내)

## What this fork adds
* Korean pages in UTF-8, EUC-KR and CP949, covering all 11,172 modern Hangul syllables
* Korean input (2-beolsik) in the address bar and form fields
* Replaceable bitmap Hangul fonts in three sizes, with separate sets for CGA and low resolution modes
* Menu bar, built in help page, start page and adjustable text size
* Italic lean setting, and options can be placed before or after the URL
* Fixes for uninitialised values that could freeze real hardware at start-up, and for the last word of a paragraph going missing

## Screenshots
Taken in the 640x200 Palmtop CGA mode (`-video=b`) on the HP 200LX emulator described above.

The sample Korean portal in [examples/portal](examples/portal), in the style of the late 1990s:

![Korean portal page with a logo, a navigation bar and a banner](screenshots/portal.png)

![Portal categories with icons in a table](screenshots/categories.png)

Typing Hangul in a search box, with the input state at the bottom right:

![Hangul being composed in a form field](screenshots/input.png)

The menu bar (F10):

![View menu opened over the page](screenshots/menu.png)

A long Korean article with links and italic text:

![Korean article](screenshots/article.png)

## Minimum requirements
To run you will need:
* Intel 8088 or compatible CPU
* CGA, EGA, VGA or Hercules compatible graphics card
* A network interface (it is possible to use your machine's serial port with the EtherSLIP driver)
* A mouse is desirable but not 100% required
* 640K RAM is desirable but can run with less
* Extra memory via XMS or EMS can be used if available and is recommended for loading heavier web pages and images

## Limitations
* HTTP only (See HTTPS limitations below)
* Only GIF images are rendered, although PNG and JPEG dimensions are loaded for layout purposes
* No CSS or Javascript
* Large or complex pages may be truncated if there is not enough RAM available
* Mouse cursor is currently not visible in Hercules mode
* Hanja (Chinese characters) are shown as `?`
* Korean pages that do not declare their character set are not detected automatically

## Keyboard shortcuts
| Key				           | Shortcut                                                                    |
|-------------------|-----------------------------------------------------------------------------|
| Escape / Alt+X    | Exit (press again or Y to confirm; Escape closes the help page)             |
| F1                | Show help (keys and command line options), press again to go back           |
| F10 / Alt+F,G,V,H | Open the menu bar (File, Go, View, Help), also by clicking the title bar or the menu button |
| F2                | Invert screen colours in monochrome modes (useful for old LCD displays)     |
| F3                | Toggle title bar / status bar visibility                                    |
| F5                | Reload page                                                                 |
| F6 / Ctrl+L       | Focus address bar                                                           |
| F7 / F8 or - / +  | Smaller / larger page text                                                  |
| Shift+Space / right Alt | Switch between Hangul and English input                               |
| Tab / Shift+Tab   | Cycle through selectable page elements                                      |
| Enter             | Follow link / press button                                                  |
| Cursor up/down    | Scroll page                                                                 |
| Page up/down      | Scroll page in large increments                                             |
| Home              | Jump to start of page                                                       |
| End               | Jump to end of page                                                         |
| m / k             | Show memory use / Hangul font and cache information                         |

## Supported video modes
MicroWeb supports a wide range of different video modes. You will be asked on startup to select a mode and one will be suggested based on your detected hardware.
* 640x200 monochrome (CGA)				
* 640x200 inverse monochrome (Palmtop CGA)
* 320x200 4 colours (CGA)
* 320x200 16 colours (Composite CGA)
* 640x200 16 colours (EGA)		
* 640x350 monochrome (EGA)				
* 640x350 16 colours (EGA)				
* 640x480 monochrome (VGA)				
* 640x480 16 colours (VGA)				
* 320x200 256 colours (VGA)				
* 720x348 monochrome (Hercules)		
* 640x400 monochrome (Olivetti M24)
* 640x400 monochrome (Toshiba T3100)
* 240x128 monochrome (HP 95LX)
* 640x200 16 colours (Amstrad PC1512)

## Command line options
You can use a URL as an argument to load a specific page on startup. This can also be a path to a local html file. 

| Option    | Effect
|-----------|-------
| -nohome   | Start with an empty page instead of HOME.HTM
| -invert   | Start monochrome modes with inverted screen colours (useful for some LCD monitors)
| -noems    | Disable EMS memory usage
| -noxms    | Disable XMS memory usage
| -noimages | Disables image decoders - useful for very low memory setups
| -useswap  | Experimental disk swapping mode to increase available memory
| -video=#  | Skip the video mode selection menu and choose a mode ahead of time, e.g. -video=a
| -italic=N | Italic lean for all text: 0 none, 1 one pixel, 2 two pixels (default)
| -nohangul | Do not load Hangul fonts, saves memory
| -hgbold=none | Draw Hangul without bold
| -hgcache=N | Hangul glyphs kept in memory for each size: 16-1024, default 128. Every 100 take about 11 KB, and the number is lowered when memory is short
| -hgpre=N  | Load the N most common syllables at start-up (0-281)
| -hgstore=# | Where Hangul glyphs are kept: auto, file, xms or ems
 
Without a URL, MicroWeb opens HOME.HTM from the current directory or the directory of MICROWEB.EXE. Edit it to make your own start page.

For example `MICROWEB -noems http://68k.news` will load the 68k.news website on startup but disable the EMS routines

## HTTPS limitations
TLS encryption is currently not supported which means that only HTTP servers can be accessed directly. There are some options for HTTPS sites:
* Use a proxy server such as [retro-proxy](https://github.com/DrKylstein/retro-proxy) which converts HTTPS to HTTP. You can configure a proxy server by setting the HTTP_PROXY environment variable before running MicroWeb. e.g. `SET HTTP_PROXY=192.168.0.50:8000`
* Use the [FrogFind!](http://www.frogfind.com) web service to view a stripped down version of a site. If MicroWeb is redirected to an HTTPS site then it will generate a FrogFind link for your convenience.

## Getting started
Download the ZIP file from the [releases page](https://github.com/e6a6/MicroWeb-kr/releases), unpack it and copy the `MICROWEB` directory to your DOS machine. Then run `MICROWEB` in that directory. On an HP 200LX, `MICROWEB -video=b` skips the video mode menu.

**HP 200LX: the only Hangul fonts you need are `HAN1.FNT`, `HAN2.FNT` and `HAN3.FNT`.** Together with `MICROWEB.EXE` and `DEFAULT.DAT` that is everything the program needs. You can delete `HANCGA*.FNT`, `HANLOW*.FNT` and the other `.DAT` files, which saves about 1.2 MB of the 2.4 MB.

| Video mode | Hangul fonts | Data file |
|---|---|---|
| **HP 200LX (Palmtop CGA)**, VGA 640x480, 640x400, VESA | `HAN1.FNT` to `HAN3.FNT` | `DEFAULT.DAT` |
| EGA 640x350, Hercules | `HAN1.FNT` to `HAN3.FNT` | `EGA.DAT` |
| CGA 640x200, EGA 640x200, PC1512, composite CGA | `HANCGA1.FNT` to `HANCGA3.FNT` | `CGA.DAT` |
| 320x200 (CGA 4 colours, VGA 256 colours), HP 95LX | `HANLOW1.FNT` to `HANLOW3.FNT` | `LOWRES.DAT` |

`HOME.HTM` is the start page and the `PORTAL` directory is a sample site; both are optional.

The FreeDOS boot disk images on the [original releases page](https://github.com/jhhoward/MicroWeb/releases) do not include the Korean support.

## Network setup
MicroWeb uses Michael Brutman's [mTCP networking library](http://www.brutmanlabs.org/mTCP/) for the network stack. You will need a DOS packet driver relevant to your network interface. You can read more about configuring DOS networking [here](http://brutmanlabs.org/Dos_Networking/dos_networking.html)

## Build instructions
To build you will need the [OpenWatcom 1.9 C++ compiler](https://sourceforge.net/projects/openwatcom/files/open-watcom-1.9/). 
Use OpenWatcom's wmake to build the makefile in the project/DOS folder. Currently only builds in a Windows environment.

The Hangul fonts are generated with Python 3 from the BDF files in `tools/hangul/fonts`. Run this in the root of the repository:

```
python tools/hangul/hgfont.py --defaults
```

`devtest/mkdist.ps1` then collects everything needed to run into `dist/MICROWEB`. See [tools/hangul/README.md](tools/hangul/README.md) (in Korean) for how the Hangul support works and how to use another font.

## Credits
* MicroWeb by [James Howard](https://github.com/jhhoward), GNU General Public License
* [mTCP](http://www.brutmanlabs.org/mTCP/) by Michael Brutman
* [Galmuri](https://github.com/quiple/galmuri) fonts by Lee Minseo, [SIL Open Font License 1.1](tools/hangul/fonts/Galmuri-LICENSE.txt)

---

## 한국어 안내
MicroWeb-kr은 DOS용 웹 브라우저 [MicroWeb](https://github.com/jhhoward/MicroWeb)에 한글 표시와 입력을 더한 버전입니다. 최소 사양은 원본과 같은 8088, CGA입니다(메모리는 640K 권장).

시험에는 다음 세 가지 환경을 이용했습니다.
* **HP 200LX 실기**
* **HP 200LX 에뮬레이터**: 실기에서 직접 덤프한 ROM으로 구동되는 수정된 MAME
* **DOSBox-X**: VGA, 일반 CGA 등 다른 화면 모드 확인용

실행 화면은 위의 [Screenshots](#screenshots)에서 볼 수 있습니다. 모두 위의 HP 200LX 에뮬레이터에서 Palmtop CGA 모드(`-video=b`)로 촬영했습니다.

### 추가된 기능
* **한글 표시**: UTF-8, EUC-KR, CP949 페이지를 읽고 현대 한글 11,172자를 모두 표시합니다.
* **한글 입력**: 주소창과 폼 입력란에서 두벌식으로 입력합니다. **Shift+Space** 또는 **오른쪽 Alt**로 한/영을 바꾸고, 현재 상태는 화면 오른쪽 아래에 나옵니다.
* **편의 기능**: F10 메뉴바, F1 도움말, 시작 페이지(`HOME.HTM`), F7/F8 글자 크기 조절
* **안정성**: 초기화되지 않은 값 때문에 실제 기기에서 시작할 때 멈추던 문제 등을 고쳤습니다.

### 실행
[Releases](https://github.com/e6a6/MicroWeb-kr/releases)에서 ZIP 파일을 받아 풀고, `MICROWEB` 폴더를 DOS 기기에 복사한 뒤 그 폴더 안에서 `MICROWEB`을 실행합니다. HP 200LX에서는 다음과 같이 실행하면 화면 모드 선택을 건너뜁니다.

```
MICROWEB -video=b
```

### 필요한 파일
> **HP 200LX에서 필요한 한글 글꼴은 `HAN1.FNT`, `HAN2.FNT`, `HAN3.FNT`뿐입니다.**
> 여기에 `MICROWEB.EXE`와 `DEFAULT.DAT`만 있으면 실행됩니다. `HANCGA*.FNT`, `HANLOW*.FNT`와 나머지 `.DAT` 파일은 지워도 되며, 전체 2.4MB 중 약 1.2MB가 줄어듭니다.

글꼴은 화면 모드에 따라 한 묶음만 쓰입니다. 쓰는 모드의 파일만 남기면 됩니다.

| 화면 모드 | 한글 글꼴 | 데이터 파일 |
|---|---|---|
| **HP 200LX(Palmtop CGA)**, VGA 640x480, 640x400, VESA | `HAN1.FNT`~`HAN3.FNT` | `DEFAULT.DAT` |
| EGA 640x350, Hercules | `HAN1.FNT`~`HAN3.FNT` | `EGA.DAT` |
| 일반 CGA 640x200, EGA 640x200, PC1512, 컴포지트 CGA | `HANCGA1.FNT`~`HANCGA3.FNT` | `CGA.DAT` |
| 320x200(CGA 4색, VGA 256색), HP 95LX | `HANLOW1.FNT`~`HANLOW3.FNT` | `LOWRES.DAT` |

200LX도 CGA이지만 `HANCGA`를 쓰지 않습니다. `HANCGA`는 640x200 화면이 세로로 늘어나 보이는 일반 CGA 모니터에 맞춘 작은 글꼴입니다. 200LX 액정은 픽셀이 거의 정사각형이라 VGA와 같은 `HAN1`~`HAN3`이 맞습니다.

`HOME.HTM`(시작 페이지)과 `PORTAL` 폴더(예제 사이트)는 없어도 됩니다.

### 한글 관련 옵션
| 옵션 | 설명 |
|---|---|
| `-nohangul` | 한글 글꼴을 읽지 않아 메모리를 아낍니다 |
| `-italic=N` | 모든 글자의 기울임 정도: 0 없음, 1, 2(기본) |
| `-hgbold=none` | 한글은 굵게 그리지 않습니다 |
| `-hgcache=N` | 크기마다 메모리에 둘 한글 글자 수: 16-1024, 기본 128. 100개마다 약 11KB를 쓰고, 메모리가 모자라면 자동으로 줄입니다 |
| `-hgpre=N` | 자주 쓰는 글자 N개를 시작할 때 미리 읽습니다(0-281) |
| `-hgstore=#` | 한글 글꼴을 둘 곳: auto, file, xms, ems |

### 글꼴 바꾸기
`HAN1.FNT`, `HAN2.FNT`, `HAN3.FNT`가 각각 작은, 중간, 큰 글자입니다. `HANCGA1`~`3`과 `HANLOW1`~`3`도 순서가 같고, 이 파일이 없으면 `HAN1`~`HAN3`을 대신 씁니다. 화면 모드마다 쓰는 파일은 [필요한 파일](#필요한-파일)에 있습니다. BDF 글꼴을 변환해 바꿀 수 있으며, 방법은 [tools/hangul/README.md](tools/hangul/README.md)에 있습니다.

### 알려진 제한
* 한자는 `?`로 표시됩니다.
* 문자셋을 밝히지 않은 EUC-KR 페이지는 자동으로 알아보지 못합니다.
* HTTPS 사이트에는 직접 접속할 수 없습니다. 위의 [HTTPS limitations](#https-limitations)를 참고하세요.
