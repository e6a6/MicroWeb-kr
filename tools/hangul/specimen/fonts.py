"""Glyph sources used by the specimen renderer.

Every source returns Glyph objects (see tools/hangul/hgfont.py) keyed by Unicode codepoint.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
from hgfont import BDFSource, Glyph, TTFSource  # noqa: E402

FONTDIR = os.path.join(os.path.dirname(HERE), 'fonts')


class KSBDFSource(BDFSource):
    """BDF encoded as KS C 5601 (GL code points, e.g. 0x3021 for 가), as in the Baekmuk X11 fonts."""

    def __init__(self, path):
        super().__init__(path)
        remapped = {}
        for enc, g in self.glyphs.items():
            if enc < 0x2121:
                remapped[enc] = g
                continue
            try:
                ch = bytes([(enc >> 8) | 0x80, (enc & 0xff) | 0x80]).decode('euc-kr')
            except UnicodeDecodeError:
                continue
            remapped[ord(ch)] = g
        self.glyphs = remapped


class JohabFont:
    """An 8x4x4 bul johab font: 8 initial, 4 medial and 4 final variants of every jamo.

    Syllables are drawn by OR-ing one variant of each jamo, which is how DOS Hangul
    systems drew all 11,172 syllables from about 11K of glyph data.
    """
    # Medial vowel groups used to pick variants
    RIGHT = {0, 1, 2, 3, 4, 5, 6, 7, 20}        # vowels with a vertical stroke: ㅏㅐㅑㅒㅓㅔㅕㅖㅣ
    BOTTOM_FLAT = {8, 12, 18}                    # ㅗㅛㅡ
    BOTTOM_LONG = {13, 17}                       # ㅜㅠ
    MIXED_FLAT = {9, 10, 11, 19}                 # ㅘㅙㅚㅢ
    MIXED_LONG = {14, 15, 16}                    # ㅝㅞㅟ

    def __init__(self, width, height):
        self.width = width
        self.height = height
        # variant tables: [variant][jamo] -> list of row ints (or None)
        self.cho = [[None] * 19 for _ in range(8)]
        self.jung = [[None] * 21 for _ in range(4)]
        self.jong = [[None] * 28 for _ in range(4)]

    @classmethod
    def variants(cls, cho, jung, jong):
        if jung in cls.RIGHT:
            group = 0
        elif jung in cls.BOTTOM_FLAT:
            group = 1
        elif jung in cls.BOTTOM_LONG:
            group = 2
        elif jung in cls.MIXED_FLAT:
            group = 3
        else:
            group = 4
        if jong == 0:
            cho_bul = group
        else:
            cho_bul = 5 if group == 0 else 6 if group in (1, 2) else 7
        jung_bul = (0 if cho in (0, 15) else 1) + (2 if jong else 0)
        if jung in (0, 2, 9):
            jong_bul = 0
        elif jung in (4, 6, 11, 14, 16, 19, 20):
            jong_bul = 1
        elif jung in (1, 3, 5, 7, 10, 15):
            jong_bul = 2
        else:
            jong_bul = 3
        return cho_bul, jung_bul, jong_bul

    def compose(self, codepoint):
        s = codepoint - 0xAC00
        cho, jung, jong = s // 588, (s % 588) // 28, s % 28
        cb, jb, tb = self.variants(cho, jung, jong)
        rows = [0] * self.height
        for part in (self.cho[cb][cho], self.jung[jb][jung], self.jong[tb][jong] if jong else None):
            if part:
                rows = [a | b for a, b in zip(rows, part)]
        return rows

    def glyph_count(self):
        return sum(1 for table in (self.cho, self.jung, self.jong) for v in table for g in v if g is not None)

    def data_size(self):
        stride = (self.width + 7) // 8
        # Classic layout stores every slot, including unused fillers: (8x20 + 4x22 + 4x28) glyphs
        return (8 * 20 + 4 * 22 + 4 * 28) * stride * self.height


def extract_johab(source, size):
    """Recovers the jamo variants of a font that was itself drawn by 8x4x4 composition.

    Each variant is the set of pixels shared by every syllable that uses it, minus the pixels
    that belong to the other jamo it is always drawn with. Returns the font and the share of
    syllables that recompose exactly.
    """
    font = JohabFont(size, size)

    def bitmap(cp):
        g = source.get(cp)
        if g is None:
            return None
        rows = []
        top = size - 2 - g.ascent  # baseline two rows above the bottom, like the DOS fonts
        for y in range(size):
            v = 0
            for x in range(size):
                v = (v << 1) | g.pixel(x, y - top)
            rows.append(v)
        return rows

    syllables = {}
    for s in range(11172):
        rows = bitmap(0xAC00 + s)
        if rows is not None:
            syllables[s] = rows

    def common(keyfunc):
        acc = {}
        for s, rows in syllables.items():
            cho, jung, jong = s // 588, (s % 588) // 28, s % 28
            key = keyfunc(cho, jung, jong)
            if key is None:
                continue
            if key in acc:
                acc[key] = [a & b for a, b in zip(acc[key], rows)]
            else:
                acc[key] = list(rows)
        return acc

    v = JohabFont.variants
    jung_common = common(lambda c, j, t: (v(c, j, t)[1], j))
    jong_common = common(lambda c, j, t: (v(c, j, t)[2], t) if t else None)
    cho_common = common(lambda c, j, t: (v(c, j, t)[0], c))

    for (b, j), rows in jung_common.items():
        font.jung[b][j] = rows
    for (b, t), rows in jong_common.items():
        font.jong[b][t] = rows
    # Initials: remove pixels that every medial/final drawn with this variant also covers
    for (b, c), rows in cho_common.items():
        others = None
        for s, srows in syllables.items():
            cho, jung, jong = s // 588, (s % 588) // 28, s % 28
            cb, jb, tb = v(cho, jung, jong)
            if cho != c or cb != b:
                continue
            o = font.jung[jb][jung]
            if jong:
                o = [x | y for x, y in zip(o, font.jong[tb][jong])]
            others = o if others is None else [x & y for x, y in zip(others, o)]
        font.cho[b][c] = [x & ~y for x, y in zip(rows, others)] if others else rows

    exact = sum(1 for s, rows in syllables.items() if font.compose(0xAC00 + s) == rows)
    return font, exact / max(1, len(syllables)), syllables


def load(name):
    """Named glyph sources for the specimens."""
    dl = os.environ.get('HG_FONTDL', '')
    table = {
        'G7': lambda: BDFSource(os.path.join(FONTDIR, 'Galmuri7.bdf')),
        'G9': lambda: BDFSource(os.path.join(FONTDIR, 'Galmuri9.bdf')),
        'G11': lambda: BDFSource(os.path.join(FONTDIR, 'Galmuri11.bdf')),
        'G11B': lambda: BDFSource(os.path.join(FONTDIR, 'Galmuri11-Bold.bdf')),
        'G11C': lambda: BDFSource(os.path.join(FONTDIR, 'Galmuri11-Condensed.bdf')),
        'G14': lambda: BDFSource(os.path.join(FONTDIR, 'Galmuri14.bdf')),
        'N16': lambda: TTFSource(os.path.join(FONTDIR, 'neodgm.ttf'), 16),
        'BG10': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'gulim10.bdf')),
        'BG10B': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'gulim10b.bdf')),
        'BG12': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'gulim12.bdf')),
        'BG12B': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'gulim12b.bdf')),
        'BD10': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'dotum10.bdf')),
        'BD12': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'dotum12.bdf')),
        'BB12': lambda: KSBDFSource(os.path.join(dl, 'baekmuk', 'batang12.bdf')),
        'DOSG': lambda: BDFSource(os.path.join(dl, 'dos', 'DOSGothic-16.bdf')),
        'DOSM': lambda: BDFSource(os.path.join(dl, 'dos', 'DOSMyungjo-16.bdf')),
        'DOSS': lambda: BDFSource(os.path.join(dl, 'dos', 'DOSSaemmul-16.bdf')),
    }
    return table[name]()
