"""Builds the Hangul font specimen page.

Usage: python make_specimens.py OUTPUT.html
Needs HG_FONTDL pointing at the downloaded Baekmuk / DOS fonts (see README in this folder).
"""
import base64
import html
import io
import sys

import fonts
import render

OUT = sys.argv[1]

# ---------------------------------------------------------------- sources

_sources = {}


def source(name):
    if name not in _sources:
        if name == 'J16':
            jf, rate, _ = fonts.extract_johab(fonts.load('DOSS'), 16)
            assert rate == 1.0
            _sources['J16'] = render.JohabSource(jf)
            _sources['_johab'] = jf
        else:
            _sources[name] = fonts.load(name)
    return _sources[name]


BOLD = {'G11': 'G11B', 'BG10': 'BG10B', 'BG12': 'BG12B'}

NAMES = {
    'G7': '갈무리7 (8px)', 'G9': '갈무리9 (10px)', 'G11': '갈무리11 (12px)', 'G14': '갈무리14 (15px)',
    'N16': 'Neo둥근모 (16px)', 'BG10': '백묵 굴림 10px', 'BD10': '백묵 돋움 10px', 'BG12': '백묵 굴림 12px',
    'BD12': '백묵 돋움 12px', 'BB12': '백묵 바탕 12px', 'J16': '조합형 8×4×4 · 도스샘물 16px',
}

_faces = {}


def face(spec, latin):
    key = (spec, id(latin))
    if key not in _faces:
        name, sx, sy = spec, 1, 1
        if spec.endswith('x2'):
            name, sx, sy = spec[:-2], 2, 2
        elif spec.endswith('w2'):
            name, sx = spec[:-2], 2
        bold = source(BOLD[name]) if name in BOLD else None
        _faces[key] = render.HangulFace(source(name), latin, sx, sy, bold)
    return _faces[key]


def label(spec):
    if spec.endswith('x2'):
        return NAMES[spec[:-2]] + ' ×2 확대'
    if spec.endswith('w2'):
        return NAMES[spec[:-2]] + ' 가로 ×2'
    return NAMES[spec]


def png(img):
    buf = io.BytesIO()
    img.save(buf, 'PNG', optimize=True)
    return 'data:image/png;base64,' + base64.b64encode(buf.getvalue()).decode()


def line(text, pack, size, spec, display, bold=False, italic=False, underline=False, mono=False,
         bold_mode='smear', italic_mode='micro', width=640, scale=2):
    prop, monos = render.latin_fonts(pack) if pack not in _latin else _latin[pack]
    _latin[pack] = (prop, monos)
    latin = prop[size]
    f = face(spec, latin) if spec else None
    img, _ = render.draw_line(text, latin, f, bold, italic, underline, bold_mode, italic_mode,
                              monos[size] if mono else None, width)
    return render.to_display(img, display, scale)


_latin = {}

# ---------------------------------------------------------------- content

ELEMENTS = [
    # label, size, bold, italic, underline, mono, text
    ('&lt;h1&gt; · &lt;h2&gt;', '크게 + 굵게', 2, True, False, False, False, '오래된 PC로 다시 인터넷을'),
    ('&lt;h3&gt; · &lt;b&gt;', '중간 + 굵게', 1, True, False, False, False, '무엇이 달라졌나 · Bold'),
    ('본문', '중간', 1, False, False, False, False, '서울 = 1980년대 8088 PC와 HP 200LX로 웹 페이지를 보는 사람들이 늘고 있다.'),
    ('본문', '중간', 1, False, False, False, False, '640KB 메모리 안에서 글자가 또렷하게 보이도록 글꼴을 직접 고른다.'),
    ('&lt;i&gt;', '중간 + 기울임', 1, False, True, False, False, '"화면이 작아서 글자 크기가 가장 중요하다" Italic'),
    ('&lt;a&gt;', '중간 + 밑줄', 1, False, False, True, False, '사용 후기 보기 · link'),
    ('&lt;small&gt;', '작게', 0, False, False, False, False, '이 페이지는 MicroWeb 한글 표시 시험용 예시 문서입니다. small'),
    ('&lt;pre&gt;', '중간 고정폭', 1, False, False, False, True, '고정폭 | ABCD | 1234'),
]

D_CONFIGS = [
    ('D1', '지금 기본 (세트 A)', ['G11', 'G14', 'N16']),
    ('D2', '한 단계 작게', ['G9', 'G11', 'G14']),
    ('D3', '두 단계 작게', ['G7', 'G9', 'G11']),
    ('D4', '백묵 굴림', ['BG10', 'BG10', 'BG12']),
    ('D5', '백묵 돋움', ['BD10', 'BD10', 'BD12']),
    ('D6', '조합형 제목 + 갈무리 본문', ['G7', 'G9', 'J16']),
    ('D7', '조합형만 (16px 한 가지)', ['J16', 'J16', 'J16']),
    ('D8', '확대 제목 (세트 B)', ['G11', 'N16', 'G9x2']),
]

C_CONFIGS = [
    ('C1', '지금 기본 (세트 A)', ['G7', 'G9', 'G11']),
    ('C2', 'CRT 비율 맞춤 (세트 B)', ['G7w2', 'G9w2', 'G11w2']),
    ('C3', '작게', ['G7', 'G7', 'G9']),
    ('C4', '가로 2배 작게', ['G7w2', 'G7w2', 'G9w2']),
]

D_CANDIDATES = ['G7', 'G9', 'BG10', 'BD10', 'G11', 'BG12', 'BD12', 'BB12', 'G14', 'N16', 'J16', 'G9x2']
C_CANDIDATES = ['G7', 'G9', 'BG10', 'G11', 'G7w2', 'G9w2']
SIZE_NAMES = ['작게 (&lt;small&gt;)', '중간 (본문 · &lt;h3&gt;)', '크게 (&lt;h1&gt; · &lt;h2&gt;, 굵게)']
SIZE_TEXT = ['MicroWeb 한글 작은 글씨 small 0123', 'MicroWeb은 8088 PC용 DOS 웹 브라우저 English 123', '오래된 PC로 다시 인터넷을 Retro']

# ---------------------------------------------------------------- numbers


def stats(spec, latin):
    """Bytes per glyph and totals for one size, matching the HGF1 file layout."""
    if spec == 'J16':
        return None
    f = face(spec, latin)
    name = spec[:-2] if spec[-2:] in ('x2', 'w2') else spec
    src = source(name)
    sample = [src.get(0xAC00 + s) for s in range(0, 11172, 97)]
    sample = [g for g in sample if g]
    box = max(len(g.rows) for g in sample) * f.sy
    stride = (f.width + 7) // 8
    rec = 2 + stride * box
    slot = (rec + 1) & ~1
    covers_all = src.get(0xAC02) is not None  # 갂 is outside KS X 1001
    return {'rec': rec, 'ks': rec * 2401, 'cache128': slot * 128 + 128 * 9 + 128 * 2,
            'file': 32 + rec * 11223 * (2 if name in BOLD else 1), 'all': covers_all}


def kb(n):
    return '%.1f KB' % (n / 1024) if n < 10240 else '%d KB' % round(n / 1024)


# ---------------------------------------------------------------- page

parts = []
P = parts.append

P("""<title>MicroWeb 한글 글꼴 견본</title>
<meta name="claude:viewport-fit-sides" content="cover">
<style>
/* Layout: long reference sheet; each comparison is a label column beside pixel-exact screen strips */
:root {
  --bg: #eceee8; --panel: #f7f8f4; --ink: #1c211b; --muted: #5a6357; --line: #cdd3c6; --accent: #2b6a4d; --warn: #9a5b12;
  --body: "IBM Plex Sans KR", "Noto Sans KR", system-ui, sans-serif;
  --mono: "IBM Plex Mono", ui-monospace, Consolas, monospace;
}
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) { --bg: #151915; --panel: #1d221d; --ink: #e2e7de; --muted: #9aa496; --line: #333b32; --accent: #79c29d; --warn: #e0a85a; color-scheme: dark } }
:root[data-theme="dark"] { --bg: #151915; --panel: #1d221d; --ink: #e2e7de; --muted: #9aa496; --line: #333b32; --accent: #79c29d; --warn: #e0a85a; color-scheme: dark }
body { background: var(--bg); color: var(--ink); font-family: var(--body); line-height: 1.6; }
.wrap { max-width: 1480px; margin: 0 auto; padding-block: 28px 72px; padding-left: max(16px, env(safe-area-inset-left, 0px)); padding-right: max(16px, env(safe-area-inset-right, 0px)); display: grid; gap: 36px; }
h1 { font-size: 1.9rem; line-height: 1.25; margin: 0; text-wrap: balance; }
h2 { font-size: 1.35rem; margin: 0; text-wrap: balance; }
h3 { font-size: 1.05rem; margin: 0; }
p, li { max-width: 74ch; }
p { margin: 0; }
.lede, .note { color: var(--muted); }
.mono { font-family: var(--mono); font-size: 0.88em; }
section { display: grid; gap: 16px; }
.tabs { display: flex; flex-wrap: wrap; gap: 8px; }
.tabs button { font: inherit; border: 1px solid var(--line); background: var(--panel); color: var(--ink); padding: 7px 14px; border-radius: 6px; cursor: pointer; }
.tabs button[aria-selected="true"] { border-color: var(--accent); box-shadow: inset 0 -3px 0 var(--accent); }
.tabs button:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
.sheet { overflow-x: auto; background: var(--panel); border: 1px solid var(--line); border-radius: 8px; }
.grid { display: grid; grid-template-columns: minmax(150px, 220px) max-content; min-width: max-content; }
.grid > div { padding: 6px 12px; border-bottom: 1px solid var(--line); display: flex; align-items: center; }
.grid > .lab { flex-direction: column; align-items: flex-start; justify-content: center; font-size: 0.85rem; gap: 0; }
.grid > .lab b { font-weight: 600; }
.grid > .lab span { color: var(--muted); font-size: 0.78rem; }
.grid > .head { background: var(--bg); font-weight: 600; font-size: 0.9rem; position: sticky; left: 0; }
.grid img { display: block; image-rendering: pixelated; }
.cfg { display: grid; gap: 10px; }
.cfg header { display: flex; flex-wrap: wrap; gap: 6px 16px; align-items: baseline; }
.cfg header .note { font-size: 0.85rem; }
.pill { font-size: 0.75rem; border: 1px solid var(--line); border-radius: 999px; padding: 1px 8px; color: var(--muted); }
table { border-collapse: collapse; font-size: 0.88rem; font-variant-numeric: tabular-nums; min-width: 760px; width: 100%; }
th, td { text-align: left; padding: 7px 10px; border-bottom: 1px solid var(--line); vertical-align: top; }
th { color: var(--muted); font-weight: 600; background: var(--bg); }
td.num { text-align: right; white-space: nowrap; }
.warn { color: var(--warn); }
.zoom { display: flex; flex-wrap: wrap; gap: 18px; }
.zoom figure { margin: 0; display: grid; gap: 6px; }
.zoom figcaption { font-size: 0.82rem; color: var(--muted); }
.zoom img { image-rendering: pixelated; border: 1px solid var(--line); }
ul { margin: 0; padding-left: 1.2em; display: grid; gap: 4px; }
</style>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=IBM+Plex+Mono:wght@400&family=IBM+Plex+Sans+KR:wght@400;600;700&display=swap">
<div class="wrap">
<header style="display:grid;gap:10px">
  <h1>MicroWeb 한글 글꼴 견본</h1>
  <p class="lede">MicroWeb을 실행하지 않고 실제 영문 글꼴 파일(Default.dat, CGA.dat)과 한글 후보를 같은 규칙으로 그린 견본입니다. 굵게는 MicroWeb처럼 1픽셀 번짐, 기울임은 글자 위쪽 절반을 1픽셀 미는 방식입니다. 모든 그림은 화면 픽셀 1개를 2배로 키웠고, CGA 모니터 그림은 세로를 2.4배 더 늘려 4:3 CRT 비율로 보여 줍니다.</p>
  <ul class="note">
    <li>MicroWeb은 글꼴 크기가 세 가지뿐입니다. &lt;h1&gt;과 &lt;h2&gt;는 똑같이 "크게+굵게", &lt;h3&gt; 이하는 본문의 &lt;b&gt;와 똑같은 "중간+굵게"입니다.</li>
    <li>HP 200LX(Palmtop CGA, 모드 b)와 VGA는 같은 Default 영문 글꼴을 써서 한글 후보도 같습니다.</li>
  </ul>
</header>
""")

# Section 1: candidates per size
P('<section><h2>1. 크기별 후보와 영문 어울림</h2><p class="note">한 줄 안에서 영문과 한글의 높이와 굵기가 맞는지 봅니다. 백묵 글꼴은 KS X 1001 2,350자만 있어서 "갂, 똠" 같은 드문 음절은 표시되지 않습니다.</p>')
P('<div class="tabs" role="tablist">'
  '<button role="tab" id="t1-d" aria-selected="true" data-group="s1" data-show="s1-d">HP 200LX · VGA (Default 영문 13/16/20px)</button>'
  '<button role="tab" id="t1-c" aria-selected="false" data-group="s1" data-show="s1-c">CGA 모니터 (CGA 영문 6/8/10px)</button></div>')
for key, pack, cands, display in (('d', 'D', D_CANDIDATES, 'lcd'), ('c', 'C', C_CANDIDATES, 'cga')):
    P(f'<div id="s1-{key}" data-group="s1"{"" if key == "d" else " hidden"} style="display:grid;gap:18px">')
    for size in (1, 0, 2):
        P(f'<h3>{SIZE_NAMES[size]}</h3><div class="sheet"><div class="grid">')
        P(f'<div class="lab head"><b>영문만</b><span>비교 기준</span></div><div class="head"><img alt="" src="{png(line(SIZE_TEXT[size], pack, size, None, display, bold=size == 2))}"></div>')
        for spec in cands:
            P(f'<div class="lab"><b>{html.escape(label(spec))}</b></div><div><img alt="{html.escape(label(spec))}" src="{png(line(SIZE_TEXT[size], pack, size, spec, display, bold=size == 2))}"></div>')
        P('</div></div>')
    P('</div>')
P('</section>')

# Section 2: whole configurations
P('<section><h2>2. 구성별 전체 견본</h2><p class="note">작게·중간·크게 세 칸에 어떤 글꼴을 넣느냐가 "구성"입니다. 페이지의 모든 요소를 스크롤 없이 한 번에 보이도록 줄마다 따로 그렸습니다. 줄 높이는 실제 MicroWeb처럼 영문 글꼴과 한글 중 높은 쪽을 따릅니다.</p>')
P('<div class="tabs" role="tablist">'
  '<button role="tab" id="t2-d" aria-selected="true" data-group="s2" data-show="s2-d">HP 200LX · VGA</button>'
  '<button role="tab" id="t2-c" aria-selected="false" data-group="s2" data-show="s2-c">CGA 모니터</button></div>')
for key, pack, configs, display in (('d', 'D', D_CONFIGS, 'lcd'), ('c', 'C', C_CONFIGS, 'cga')):
    P(f'<div id="s2-{key}" data-group="s2"{"" if key == "d" else " hidden"} style="display:grid;gap:26px">')
    for cid, cname, specs in configs:
        fonts_desc = ' · '.join(label(s) for s in specs)
        P(f'<div class="cfg" id="{cid}"><header><h3>{cid} · {html.escape(cname)}</h3><span class="note">작게 / 중간 / 크게 = {html.escape(fonts_desc)}</span></header><div class="sheet"><div class="grid">')
        for tag, desc, size, b, i, u, m, text in ELEMENTS:
            img = line(text, pack, size, specs[size], display, bold=b, italic=i, underline=u, mono=m)
            P(f'<div class="lab"><b>{tag}</b><span>{desc}</span></div><div><img alt="{tag}" src="{png(img)}"></div>')
        P('</div></div></div>')
    P('</div>')
P('</section>')

# Section 3: bold and italic
P('<section><h2>3. 굵게와 기울임 확대</h2>')
P('<p class="note"><b>번짐(smear)</b>은 글자를 오른쪽으로 1픽셀 겹쳐 그리는 MicroWeb의 기존 방식이라 어떤 글꼴에도 쓸 수 있지만 획이 붙은 곳이 뭉개집니다. '
  '<b>굵은 글꼴(font)</b>은 디자이너가 따로 그린 굵은 글리프를 쓰는 방식이라 더 깨끗하지만, 굵은 체가 있는 글꼴(갈무리11, 백묵 굴림)에만 쓸 수 있고 파일이 두 배가 됩니다. '
  '기울임은 지금 방식(위쪽 절반 1픽셀)과, 세 구간으로 나눠 2픽셀까지 미는 제안 방식을 비교합니다.</p>')
P('<div class="zoom">')
latD = None
for spec, size in (('G9', 1), ('BG10', 1), ('G11', 1), ('BG12', 2), ('J16', 2)):
    for mode in ('smear', 'font'):
        if mode == 'font' and spec not in BOLD:
            continue
        img = line('굵은 글씨 Bold', 'D', size, spec, 'lcd', bold=True, bold_mode=mode, scale=4)
        cap = f'{label(spec)} · {"번짐" if mode == "smear" else "굵은 글꼴"}'
        P(f'<figure><img alt="{html.escape(cap)}" src="{png(img)}"><figcaption>{html.escape(cap)}</figcaption></figure>')
for spec in ('G9', 'G11'):
    for im in ('micro', 'steep'):
        img = line('기울인 글씨 Italic', 'D', 1, spec, 'lcd', italic=True, italic_mode=im, scale=4)
        cap = f'{label(spec)} · {"지금 기울임 (1px)" if im == "micro" else "제안 기울임 (2px, 3구간)"}'
        P(f'<figure><img alt="{html.escape(cap)}" src="{png(img)}"><figcaption>{html.escape(cap)}</figcaption></figure>')
P('</div></section>')

# Section 4: trade-offs
_latin.setdefault('D', render.latin_fonts('D'))
_latin.setdefault('C', render.latin_fonts('C'))
jf = _sources.get('_johab') or (source('J16') and _sources['_johab'])

P('<section><h2>4. 구성별 메모리와 속도</h2>')
P('<p class="note">완성형은 글자마다 미리 그린 그림을 읽습니다. 화면에 처음 나오는 글자만 디스크(또는 EMS/XMS)에서 읽고, 이후는 캐시에서 꺼냅니다. '
  '조합형은 자모 344개(11.5KB)만 메모리에 두고 글자를 그릴 때마다 세 조각을 겹쳐 만들어서 디스크를 전혀 읽지 않습니다. '
  '속도 칸의 시간은 장치 사양으로 어림한 값이고, 실기에서는 MicroWeb의 <span class="mono">k</span> 키로 실제 값을 볼 수 있습니다.</p>')
P('<div class="sheet"><table><thead><tr><th>구성</th><th>작게 / 중간 / 크게</th><th>글자당 크기</th><th>상주 메모리 (캐시 128자×3)</th><th>KS 2,350자를 전부 메모리에</th><th>디스크 파일</th><th>처음 그릴 때 (새 글자 150개)</th><th>메모</th></tr></thead><tbody>')


def config_row(cid, cname, specs, pack):
    prop = _latin[pack][0]
    recs, cache, ks, files, notes = [], 0, 0, 0, []
    johab = False
    seen = set()
    for size, spec in enumerate(specs):
        if spec == 'J16':
            johab = True
            recs.append('조합')
            continue
        s = stats(spec, prop[size])
        recs.append(f'{s["rec"]}B')
        cache += s['cache128']
        ks += s['ks']
        if spec not in seen:
            files += s['file']
            seen.add(spec)
        if not s['all']:
            notes.append('드문 음절 8,822자 없음')
    resident = cache + (11520 if johab else 0)
    if johab and all(s == 'J16' for s in specs):
        speed = '디스크 0회 · 글자마다 합성 약 0.5ms (8088), 화면 1,000자면 약 0.5초<br><span class="note">합성 결과도 캐시하면 새 글자만</span>'
        ksall = '불필요 (11.5KB로 11,172자)'
        files_s = '11.5KB'
    else:
        speed = '디스크 150회 · CF 약 0.2~0.5초, XT HDD 약 3~10초<br><span class="note">EMS/XMS 있으면 1초 미만</span>'
        ksall = kb(ks + (11520 if johab else 0))
        files_s = kb(files + (11520 if johab else 0))
        if johab:
            speed += '<br><span class="note">조합형 크기는 디스크 0회</span>'
    if johab:
        notes.append('조합형은 받침 있는 글자에서 자모 간격이 고르지 않음')
    note = ' · '.join(dict.fromkeys(notes)) or ''
    return (f'<tr><td><a href="#{cid}">{cid}</a> {html.escape(cname)}</td><td>{html.escape(" / ".join(label(s) for s in specs))}</td>'
            f'<td class="num">{" / ".join(recs)}</td><td class="num">{kb(resident)}</td><td class="num">{ksall}</td><td class="num">{files_s}</td>'
            f'<td>{speed}</td><td class="{"warn" if note else ""}">{html.escape(note)}</td></tr>')


for cid, cname, specs in D_CONFIGS:
    P(config_row(cid, cname, specs, 'D'))
for cid, cname, specs in C_CONFIGS:
    P(config_row(cid, cname, specs, 'C'))
P('</tbody></table></div>')
P('<ul class="note">'
  '<li>"상주 메모리"는 지금 구현의 기본값(크기마다 128자 캐시)입니다. 640K 200LX에서 이 정도는 페이지를 담을 메모리를 크게 줄이지 않습니다.</li>'
  '<li>"KS 2,350자를 전부 메모리에"는 디스크를 읽지 않게 하려고 전부 올렸을 때의 크기입니다. EMS/XMS가 있으면 지금도 자동으로 그쪽에 올립니다.</li>'
  '<li>처음 그릴 때 시간은 새 글자 150개, CF 읽기 1회 약 1~3ms, XT 하드디스크 읽기 1회 약 20~65ms로 어림했습니다. DOS 버퍼와 캐시 덕분에 같은 페이지를 다시 그리거나 스크롤할 때는 대부분 디스크를 읽지 않습니다.</li>'
  '<li>조합형은 지금 MicroWeb에 들어 있지 않습니다. 고르면 합성 코드(약 1~2KB)를 추가해야 하고, 16px 글꼴만 확보되어 있습니다.</li>'
  '</ul></section>')

P("""<section><h2>글꼴 출처</h2><ul class="note">
<li>갈무리 (이민서, SIL OFL 1.1), Neo둥근모 (정은빈, SIL OFL 1.1)</li>
<li>백묵 굴림·돋움·바탕 비트맵 (백묵 글꼴, Debian xfonts-baekmuk)</li>
<li>도스샘물 16px (이담허, MIT, leedheo/fonts) — 원래 8×4×4 벌식으로 조합된 글꼴이라 자모 344개를 역으로 뽑아 11,172자를 그대로 다시 합성했습니다(일치율 100%)</li>
</ul></section>
</div>
<script>
document.querySelectorAll('.tabs button').forEach(function (b) {
  b.addEventListener('click', function () {
    var group = b.dataset.group;
    document.querySelectorAll('.tabs button[data-group="' + group + '"]').forEach(function (o) { o.setAttribute('aria-selected', o === b ? 'true' : 'false'); });
    document.querySelectorAll('div[data-group="' + group + '"]').forEach(function (d) { d.hidden = d.id !== b.dataset.show; });
  });
});
</script>
""")

open(OUT, 'w', encoding='utf-8').write('\n'.join(parts))
import os
print(OUT, os.path.getsize(OUT) // 1024, 'KB')
