"""Draws MicroWeb-style text lines with the real Latin fonts from the .DAT packs and a
choice of Hangul glyph sources, so that Hangul candidates can be compared without
running MicroWeb.

Bold, italic and underline follow the draw loops in src/Draw/Surf1bpp.cpp.
"""
import os
import struct

from PIL import Image

import fonts

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
PACKS = {'C': 'CGA.dat', 'E': 'EGA.dat', 'D': 'Default.dat', 'L': 'LowRes.dat'}


class LatinFont:
    def __init__(self, data, offset):
        self.glyphs = []
        for i in range(224):
            self.glyphs.append(struct.unpack('<BBBH', data[offset + i * 5: offset + i * 5 + 5]))
        self.height = data[offset + 224 * 5]
        self.data = data[offset + 224 * 5 + 1:]
        self.baseline = self.glyphs[ord('x') - 32][2] + 1

    def glyph(self, ch):
        c = ord(ch) if isinstance(ch, str) else ch
        if c < 32 or c > 255:
            c = ord('?')
        width, top, bottom, off = self.glyphs[c - 32]
        stride = (width + 7) // 8
        rows = {}
        for r in range(top, bottom + 1):
            v = int.from_bytes(self.data[off + (r - top) * stride: off + (r - top + 1) * stride], 'big')
            rows[r] = v >> (stride * 8 - width) if width else 0
        return width, rows


def latin_fonts(pack):
    data = open(os.path.join(ROOT, PACKS[pack]), 'rb').read()
    n = struct.unpack('<H', data[:2])[0]
    entries = {}
    for i in range(n):
        name = data[2 + i * 12: 10 + i * 12].split(b'\0')[0].decode('latin1')
        entries[name] = struct.unpack('<I', data[10 + i * 12: 14 + i * 12])[0]
    prop = [LatinFont(data, entries['FHELV%d' % (s + 1)]) for s in range(3)]
    mono = [LatinFont(data, entries['FCOUR%d' % (s + 1)]) for s in range(3)]
    return prop, mono


class JohabSource:
    def __init__(self, johab, ascent=14):
        self.johab = johab
        self.ascent = ascent

    def get(self, cp):
        if not 0xAC00 <= cp <= 0xD7A3:
            return None
        return fonts.Glyph(self.johab.width, self.johab.width, 0, self.ascent, self.johab.compose(cp))


class HangulFace:
    """Hangul glyphs placed against one Latin font, the same way tools/hangul/hgfont.py does."""

    def __init__(self, source, latin, sx=1, sy=1, bold_source=None):
        self.source = source
        self.bold_source = bold_source
        self.sx, self.sy = sx, sy
        sample = [source.get(0xAC00 + s) for s in range(0, 11172, 97)]
        sample = [g for g in sample if g]
        self.advance = max(g.advance for g in sample) * sx
        self.width = max(self.advance, max((g.xoff + g.width) * sx for g in sample))
        self.em_ascent = max(g.ascent for g in sample) * sy
        self.top = max(0, latin.baseline - self.em_ascent)
        box = max(len(g.rows) for g in sample) * sy
        self.cell = max(latin.height, self.top + box + 1)
        self.cache = {}

    def glyph(self, cp, bold=False):
        key = (cp, bold)
        if key in self.cache:
            return self.cache[key]
        src = self.bold_source if bold and self.bold_source else self.source
        g = src.get(cp)
        rows = {}
        if g:
            start = self.top + self.em_ascent - g.ascent * self.sy
            for r in range(len(g.rows) * self.sy):
                v = 0
                for x in range(self.width):
                    v = (v << 1) | g.pixel(x // self.sx, r // self.sy)
                rows[start + r] = v
        self.cache[key] = (self.width, rows)
        return self.cache[key]


def is_hangul(ch):
    o = ord(ch)
    return 0xAC00 <= o <= 0xD7A3 or 0x3131 <= o <= 0x3163


def draw_line(text, latin, face, bold=False, italic=False, underline=False, bold_mode='smear',
              italic_mode='micro', mono_latin=None, width=640):
    """Returns a 1-bit image of one line of text (1 = ink)."""
    font = mono_latin or latin
    height = max(font.height, face.cell if face else 0)
    img = Image.new('1', (width, height), 0)
    px = img.load()
    x = 0
    for ch in text:
        hangul = is_hangul(ch) and face is not None
        glyph_bold = bold
        if hangul:
            use_font_bold = bold and bold_mode == 'font' and face.bold_source is not None
            gw, rows = face.glyph(ord(ch), use_font_bold)
            advance = (max(face.advance, (mono_latin.glyph('M')[0] * 2)) if mono_latin else face.advance)
            if bold and (bold_mode == 'none' or use_font_bold):
                glyph_bold = False
            advance += 1 if bold else 0
        else:
            gw, rows = font.glyph(ch)
            if gw == 0:
                continue
            advance = gw + (1 if bold else 0)
        for r, v in rows.items():
            if glyph_bold:
                v = v << 1 | v  # smear one pixel to the right, as the draw loops do
                w = gw + 1
            else:
                v = v << 0
                w = gw
            shift = 0
            if italic:
                if italic_mode == 'micro':
                    shift = 1 if r < (height >> 1) else 0
                else:
                    # Proposed: three bands for a steeper slant
                    shift = 2 if r < height // 3 else 1 if r < (height * 2) // 3 else 0
            for i in range(w):
                if (v >> (w - 1 - i)) & 1:
                    xx = x + i + shift
                    if 0 <= xx < width and 0 <= r < height:
                        px[xx, r] = 1
        x += advance
    if underline:
        for i in range(min(x, width)):
            px[i, height - 1] = 1
    return img.crop((0, 0, max(1, min(width, x + 3)), height)), x


def to_display(img, mode, scale=2):
    """1-bit line image to a greyscale picture as it would appear on the given display."""
    ink, paper = (40, 46, 36), (190, 199, 172)
    if mode == 'vga':
        ink, paper = (0, 0, 0), (255, 255, 255)
    out = Image.new('RGB', img.size, paper)
    out.paste(Image.new('RGB', img.size, ink), mask=img.convert('L'))
    if mode == 'cga':
        # 640x200 on a 4:3 monitor: pixels are about 2.4 times taller than wide
        return out.resize((img.width * scale, int(round(img.height * scale * 2.4))), Image.NEAREST)
    return out.resize((img.width * scale, img.height * scale), Image.NEAREST)
