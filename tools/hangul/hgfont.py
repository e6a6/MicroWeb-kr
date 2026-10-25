#!/usr/bin/env python3
#
# Converts a bitmap font to a MicroWeb Hangul glyph file (HAN1.FNT etc.)
#
#   python tools/hangul/hgfont.py SOURCE OUTPUT.FNT [--size N]
#   python tools/hangul/hgfont.py --defaults [OUTDIR]
#
# SOURCE is a BDF file, or a TTF file of a pixel font rendered at --size pixels.
# --defaults builds the files shipped with MicroWeb into OUTDIR (default: the repository root):
#   HAN1-3.FNT     Galmuri9 / Galmuri11 / Galmuri14   most video modes
#   HANCGA1-3.FNT  Galmuri7 / Galmuri9 / Galmuri11    CGA 640x200, EGA 640x200, PC1512 (used first if present)
#   HANLOW1-3.FNT  Galmuri7 / Galmuri9 / Galmuri11    320x200 modes, HP 95LX (used first if present)
#
# The file holds only the glyphs and where the baseline is; MicroWeb lines the glyphs up
# with whichever Latin font they are drawn next to when it starts.
#
# File layout (little endian):
#   0  char[4]  "HGF2"
#   4  uint8    width        pixels per stored row, including the gap to the next glyph
#   5  uint8    stride       bytes per row
#   6  uint8    boxHeight    rows stored per glyph
#   7  uint8    boxAscent    rows from the top of the box to the baseline
#   8  uint8    advance      horizontal advance in pixels
#   9  uint8    reserved
#   10 uint16   numGlyphs
#   12 uint16   recordSize   2 + stride * boxHeight
#   14 char[18] source name
#   32 records  [top][bottom][rows...]  top/bottom: first and last inked row within the box
#
# Glyph order: 2350 KS X 1001 syllables, 51 compatibility jamo (U+3131..U+3163),
# then the remaining 8822 syllables in Unicode order.

import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FONTDIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fonts')

NUM_KS = 2350
NUM_JAMO = 51
NUM_GLYPHS = 11172 + NUM_JAMO

DEFAULTS = {
    'HAN1.FNT': 'Galmuri9.bdf', 'HAN2.FNT': 'Galmuri11.bdf', 'HAN3.FNT': 'Galmuri14.bdf',
    'HANCGA1.FNT': 'Galmuri7.bdf', 'HANCGA2.FNT': 'Galmuri9.bdf', 'HANCGA3.FNT': 'Galmuri11.bdf',
    'HANLOW1.FNT': 'Galmuri7.bdf', 'HANLOW2.FNT': 'Galmuri9.bdf', 'HANLOW3.FNT': 'Galmuri11.bdf',
}


def glyph_order():
    ks = []
    for i in range(NUM_KS):
        ks.append(ord(bytes([0xB0 + i // 94, 0xA1 + i % 94]).decode('euc-kr')))
    ksset = set(ks)
    order = list(ks)
    order += [0x3131 + j for j in range(NUM_JAMO)]
    order += [0xAC00 + u for u in range(11172) if 0xAC00 + u not in ksset]
    assert len(order) == NUM_GLYPHS
    return order


class Glyph:
    # rows: list of ints, bit (width-1-x) set for pixel x; ascent: rows above baseline of the first row
    def __init__(self, advance, width, xoff, ascent, rows):
        self.advance = advance
        self.width = width
        self.xoff = xoff
        self.ascent = ascent
        self.rows = rows

    def pixel(self, x, row):
        x -= self.xoff
        if x < 0 or x >= self.width or row < 0 or row >= len(self.rows):
            return 0
        return (self.rows[row] >> (self.width - 1 - x)) & 1


class BDFSource:
    def __init__(self, path):
        self.glyphs = {}
        with open(path, encoding='utf-8', errors='replace') as f:
            lines = f.read().split('\n')
        i = 0
        while i < len(lines):
            line = lines[i]
            if line.startswith('STARTCHAR'):
                enc = dw = None
                bbx = None
                rows = []
                i += 1
                while not lines[i].startswith('ENDCHAR'):
                    parts = lines[i].split()
                    if parts[0] == 'ENCODING':
                        enc = int(parts[1])
                    elif parts[0] == 'DWIDTH':
                        dw = int(parts[1])
                    elif parts[0] == 'BBX':
                        bbx = [int(v) for v in parts[1:5]]
                    elif parts[0] == 'BITMAP':
                        i += 1
                        while not lines[i].startswith('ENDCHAR'):
                            rows.append(lines[i].strip())
                            i += 1
                        break
                    i += 1
                if enc is not None and bbx is not None:
                    w, h, xo, yo = bbx
                    bits = []
                    nbits = len(rows[0]) * 4 if rows else 0
                    for r in rows:
                        v = int(r, 16) if r else 0
                        bits.append(v >> (nbits - w) if nbits >= w else v)
                    self.glyphs[enc] = Glyph(dw, w, xo, h + yo, bits)
            i += 1

    def get(self, cp):
        return self.glyphs.get(cp)


class TTFSource:
    def __init__(self, path, size):
        from PIL import Image, ImageDraw, ImageFont
        self.Image, self.ImageDraw = Image, ImageDraw
        self.font = ImageFont.truetype(path, size)
        self.size = size

    def get(self, cp):
        ch = chr(cp)
        x0, y0, x1, y1 = self.font.getbbox(ch, anchor='ls')
        if x1 <= x0 or y1 <= y0:
            return None
        img = self.Image.new('1', (x1 - x0, y1 - y0), 0)
        draw = self.ImageDraw.Draw(img)
        draw.fontmode = '1'
        draw.text((-x0, -y0), ch, font=self.font, fill=1, anchor='ls')
        w, h = img.size
        px = img.load()
        rows = []
        for y in range(h):
            v = 0
            for x in range(w):
                v = (v << 1) | (1 if px[x, y] else 0)
            rows.append(v)
        return Glyph(int(round(self.font.getlength(ch))), w, x0, -y0, rows)


def load_source(path, size=None):
    if path.lower().endswith('.ttf'):
        if not size:
            raise SystemExit('--size is needed for a TTF source')
        return TTFSource(path, size)
    return BDFSource(path)


def build_file(src, path, order, name):
    glyphs = [src.get(cp) for cp in order]
    present = [g for g in glyphs if g is not None]
    hangul = [g for g in glyphs[:NUM_KS] if g is not None]
    if not hangul:
        raise SystemExit('%s: no Hangul syllables in the source' % name)

    advance = max(g.advance for g in hangul)
    width = max(advance, max(g.xoff + g.width for g in present))
    ascent = max(g.ascent for g in present)
    descent = max(len(g.rows) - g.ascent for g in present)
    box = ascent + descent
    stride = (width + 7) // 8
    record = 2 + stride * box
    assert width <= 255 and box <= 255

    def encode(g):
        rows = [0] * box
        if g is None:
            # Missing glyph: a hollow box
            for r in range(1, box - 1):
                rows[r] = (1 << (width - 2)) | 2 if width > 3 else 0
            if width > 3:
                rows[1] = rows[box - 2] = ((1 << (width - 2)) - 1) & ~1
        else:
            start = ascent - g.ascent
            for r in range(len(g.rows)):
                v = 0
                for x in range(width):
                    v = (v << 1) | g.pixel(x, r)
                rows[start + r] = v
        inked = [r for r in range(box) if rows[r]] or [0]
        out = bytearray([inked[0], inked[-1]])
        for v in rows:
            out += (v << (stride * 8 - width)).to_bytes(stride, 'big')
        return bytes(out)

    header = bytearray(b'HGF2')
    header += bytes([width, stride, box, ascent, advance, 0])
    header += struct.pack('<HH', NUM_GLYPHS, record)
    header += name.encode('ascii', 'replace')[:18].ljust(18, b'\0')
    assert len(header) == 32

    with open(path, 'wb') as f:
        f.write(header)
        for g in glyphs:
            f.write(encode(g))

    missing = sum(1 for g in glyphs if g is None)
    return '%-12s %-16s advance %2d  box %2dx%2d  baseline %2d  %2d bytes/glyph%s' % (
        os.path.basename(path), name, advance, width, box, ascent, record,
        '  missing %d' % missing if missing else '')


def main():
    args = sys.argv[1:]
    order = glyph_order()

    if args and args[0] == '--defaults':
        outdir = args[1] if len(args) > 1 else ROOT
        sources = {}
        for out, fontfile in DEFAULTS.items():
            if fontfile not in sources:
                sources[fontfile] = load_source(os.path.join(FONTDIR, fontfile))
            print(build_file(sources[fontfile], os.path.join(outdir, out), order, os.path.splitext(fontfile)[0]))
        return

    size = None
    if '--size' in args:
        i = args.index('--size')
        size = int(args[i + 1])
        del args[i:i + 2]
    if len(args) != 2:
        print(__doc__ or open(__file__, encoding='utf-8').read().split('import os')[0])
        raise SystemExit(1)
    src = load_source(args[0], size)
    print(build_file(src, args[1], order, os.path.splitext(os.path.basename(args[0]))[0]))


if __name__ == '__main__':
    main()
