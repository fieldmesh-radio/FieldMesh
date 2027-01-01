#!/usr/bin/env python3
"""FieldMesh UI data generator.

Writes the bitmap fonts and icons of the FieldMesh UI as C headers:
  src/helpers/ui/fieldmesh/FmFontData.h
  src/helpers/ui/fieldmesh/FmIconData.h

The clickable prototype uses the same parsing code, so prototype and firmware draw identical pixels.

Bit format (everywhere in the FieldMesh UI): rows from top to bottom, ceil(w/8) bytes per row,
MSB = left pixel. This is the format of Adafruit GFX drawBitmap() and of all display drivers in use
since upstream commit d47c0cfc (2025-05-27). Do NOT mirror bytes for any driver.

Sources (not part of the repo, pass the path of a u8g2 checkout):
  u8g2/tools/font/bdf/helv*.bdf          Adobe Helvetica bitmap fonts (X11, Adobe/DEC notice required)
  u8g2/tools/font/bdf/open_iconic_*.bdf  Open Iconic (MIT / OFL)
Generated from u8g2 commit 8d8be1800732fecaa37c0dd02774396ae18c4ec8.

Usage:
  git clone --depth 1 https://github.com/olikraus/u8g2.git /tmp/u8g2
  python3 tools/fm-ui/gen_fm_ui.py /tmp/u8g2
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.normpath(os.path.join(HERE, '../../src/helpers/ui/fieldmesh'))

# Latin-1 text range of every font: printable ASCII and 160..255 (umlauts, ß, °, ...)
LATIN1 = list(range(32, 127)) + list(range(160, 256))
DIGITS_ETC = [ord(c) for c in ' 0123456789+-.,:/%?!ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz']

# name in C, BDF file, character set. The 24 px font is only used for numbers and short words
# ("SOS", "Sure?", "App"), so it keeps ASCII only (saves ~10 KB on the M1).
FONTS = [
    ('fmHelvR08', 'helvR08', LATIN1),
    ('fmHelvB08', 'helvB08', LATIN1),
    ('fmHelvR10', 'helvR10', LATIN1),
    ('fmHelvB10', 'helvB10', LATIN1),
    ('fmHelvR12', 'helvR12', LATIN1),
    ('fmHelvB12', 'helvB12', LATIN1),
    ('fmHelvB14', 'helvB14', LATIN1),
    ('fmHelvB24', 'helvB24', DIGITS_ETC),
    ('fmTomThumb', 'tom-thumb', LATIN1),   # 3x5 key labels on the OLED hint chips (MIT, Robey Pointer)
]

# Open Iconic names (8 px from open_iconic_all_1x, 16 px from open_iconic_all_2x)
ICONS = ['home', 'envelope-closed', 'people', 'signal', 'target', 'magnifying-glass', 'star', 'rss', 'chat',
         'trash', 'wifi', 'bluetooth', 'volume-off', 'bolt', 'check', 'x', 'chevron-left', 'chevron-right',
         'caret-left', 'caret-right', 'comment-square', 'power-standby']

# Hand-drawn solid icons (Open Iconic's versions of these are thin outlines).
ART16 = {
    'fm-marker': """
................
.....#####......
...#########....
..###########...
..####...####...
.####.....####..
.####.....####..
.####.....####..
..####...####...
..###########...
...#########....
....#######.....
.....#####......
......###.......
.......#........
................""",
    'fm-wifi': """
................
................
....#######.....
..###########...
.###.......###..
###.........###.
##...#####...##.
...#########....
..###.....###...
..##.......##...
......###.......
.....#####......
.....#####......
......###.......
................
................""",
    'fm-power': """
................
......###.......
......###.......
..##..###..##...
.###..###..###..
###...###...###.
##....###....##.
##....###....##.
##...........##.
##...........##.
###.........###.
.###.......###..
..###########...
....#######.....
................
................""",
    'fm-cog': """
................
......####......
......####......
..##.######.##..
..############..
...##########...
.#####....#####.
.####......####.
.####......####.
.#####....#####.
...##########...
..############..
..##.######.##..
......####......
......####......
................""",
    # Test pattern only: deliberately asymmetric (points right, notch at the top left), 2 bytes per row.
    # A mirrored or byte-swapped output is obvious at a glance.
    'fm-test-arrow': """
##..............
###.......#.....
.##.......##....
..........###...
###############.
################
###############.
..........###...
..........##....
..........#.....
................
#...............
##..............
###.............
####............
#####...........""",
}
ART8 = {
    'fm-marker': """
..###...
.#####..
###.###.
###.###.
.#####..
..###...
...#....
........""",
    'fm-cog': """
...##...
.######.
.##..##.
###..###
###..###
.##..##.
.######.
...##...""",
}


def parse_bdf(path, codes=None):
    glyphs, props = {}, {}
    name = enc = bbx = dw = None
    rows = None
    for line in open(path, encoding='latin-1'):
        line = line.rstrip('\n')
        if rows is not None:
            if line == 'ENDCHAR':
                if enc is not None and (codes is None or enc in codes) and bbx:
                    w, h, xo, yo = bbx
                    nb = (w + 7) // 8
                    data = []
                    for r in rows:
                        v = int(r, 16) if r else 0
                        # BDF rows are left aligned in whole bytes already
                        data += list(v.to_bytes(max(nb, (len(r) + 1) // 2), 'big'))[:nb]
                    glyphs[enc] = {'adv': dw, 'w': w, 'h': h, 'xo': xo, 'yo': yo, 'bits': data, 'name': name}
                rows = None
                enc = None
            else:
                rows.append(line.strip())
            continue
        if line.startswith('STARTCHAR'):
            name = line[10:].strip()
        elif line.startswith('ENCODING'):
            enc = int(line.split()[1])
        elif line.startswith('DWIDTH'):
            dw = int(line.split()[1])
        elif line.startswith('BBX'):
            bbx = list(map(int, line.split()[1:5]))
        elif line == 'BITMAP':
            rows = []
        elif line.startswith('FONT_ASCENT'):
            props['ascent'] = int(line.split()[1])
        elif line.startswith('FONT_DESCENT'):
            props['descent'] = int(line.split()[1])
    return glyphs, props


def art_bits(a):
    rows = a.strip('\n').split('\n')
    w = len(rows[0])
    nb = (w + 7) // 8
    out = []
    for r in rows:
        assert len(r) == w, 'ragged art row'
        v = 0
        for c, ch in enumerate(r):
            if ch == '#':
                v |= 1 << (nb * 8 - 1 - c)
        out += list(v.to_bytes(nb, 'big'))
    return w, len(rows), out


def c_bytes(data, indent='  '):
    lines = []
    for i in range(0, len(data), 16):
        lines.append(indent + ','.join('0x%02X' % b for b in data[i:i + 16]) + ',')
    return '\n'.join(lines)


def gen_fonts(bdf_dir):
    out = ['// Generated by tools/fm-ui/gen_fm_ui.py - do not edit.',
           '// Adobe Helvetica bitmap fonts (X11 distribution via u8g2):',
           '//   Copyright 1984-1989, 1994 Adobe Systems Incorporated.',
           '//   Copyright 1988, 1994 Digital Equipment Corporation.',
           '//   Permission to use, copy, modify, distribute and sell this software and its documentation for',
           '//   any purpose and without fee is hereby granted, provided that the above copyright notices appear',
           '//   in all copies and that both those copyright notices and this permission notice appear in',
           '//   supporting documentation (see THIRD_PARTY_NOTICES.md).',
           '// Tom Thumb: Copyright 1999 Brian J. Swetland, 2015 Robey Pointer, MIT license.',
           '#pragma once', '', '#include "FmFont.h"', '']
    total = 0
    for cname, src, codes in FONTS:
        g, p = parse_bdf(os.path.join(bdf_dir, src + '.bdf'), set(codes))
        # line box from the full Latin-1 set, so a subset font (helvB24) keeps the same metrics
        gfull, _ = parse_bdf(os.path.join(bdf_dir, src + '.bdf'), set(range(32, 256)))
        real_asc = max(gl['h'] + gl['yo'] for gl in gfull.values())
        ascent = min(p.get('ascent', real_asc), real_asc)
        descent = p.get('descent', 0)
        bits, table, index = [], [], [0xFF] * 224
        for code in sorted(g):
            gl = g[code]
            index[code - 32] = len(table)
            table.append((len(bits), gl['w'], gl['h'], gl['xo'], gl['yo'], gl['adv']))
            bits += gl['bits']
        assert len(table) < 255 and len(bits) < 65536
        fallback = index[ord('?') - 32]
        out.append('// %s: %d glyphs, %d bitmap bytes' % (src, len(table), len(bits)))
        out.append('static const uint8_t %sBits[] = {\n%s\n};' % (cname, c_bytes(bits)))
        out.append('static const FmGlyph %sGlyphs[] = {' % cname)
        for t in table:
            out.append('  {%d,%d,%d,%d,%d,%d},' % t)
        out.append('};')
        out.append('static const uint8_t %sIndex[224] = {\n%s\n};' % (cname, c_bytes(index)))
        out.append('static const FmFont %s = { %sBits, %sGlyphs, %sIndex, %d, %d, %d };' %
                   (cname, cname, cname, cname, ascent, descent, fallback))
        out.append('')
        total += len(bits) + 7 * len(table) + 224
    open(os.path.join(OUT_DIR, 'FmFontData.h'), 'w').write('\n'.join(out))
    return total


def gen_icons(bdf_dir):
    out = ['// Generated by tools/fm-ui/gen_fm_ui.py - do not edit.',
           '// Open Iconic (https://github.com/iconic/open-iconic) via u8g2, MIT / SIL OFL 1.1;',
           '// fm-* icons drawn for FieldMesh. Rows top to bottom, ceil(w/8) bytes per row, MSB = left pixel.',
           '#pragma once', '', '#include "FmFont.h"', '']
    total = 0

    def emit(cname, w, h, data, comment):
        nonlocal total
        out.append('// %s' % comment)
        out.append('static const uint8_t %s_bits[] = {\n%s\n};' % (cname, c_bytes(data)))
        out.append('static const FmIcon %s = { %d, %d, %s_bits };' % (cname, w, h, cname))
        total += len(data) + 4

    for size, f in ((8, 'open_iconic_all_1x'), (16, 'open_iconic_all_2x')):
        g, _ = parse_bdf(os.path.join(bdf_dir, f + '.bdf'))
        by_name = {}
        for gl in g.values():
            n = re.sub(r'.*/png/|(-[0-9]x)?\.png$', '', gl['name'])
            by_name[n] = gl
        for n in ICONS:
            gl = by_name[n]
            emit('fmIcon%d_%s' % (size, n.replace('-', '_')), gl['w'], gl['h'], gl['bits'], '%s %d px' % (n, size))
    for n, a in ART16.items():
        w, h, data = art_bits(a)
        emit('fmIcon16_%s' % n.replace('-', '_'), w, h, data, '%s 16 px (FieldMesh)\n' % n +
             '\n'.join('//   ' + r for r in a.strip('\n').split('\n')))
    for n, a in ART8.items():
        w, h, data = art_bits(a)
        emit('fmIcon8_%s' % n.replace('-', '_'), w, h, data, '%s 8 px (FieldMesh)' % n)
    open(os.path.join(OUT_DIR, 'FmIconData.h'), 'w').write('\n'.join(out) + '\n')
    return total


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    bdf = os.path.join(sys.argv[1], 'tools/font/bdf')
    os.makedirs(OUT_DIR, exist_ok=True)
    f = gen_fonts(bdf)
    i = gen_icons(bdf)
    print('fonts %d bytes, icons %d bytes -> %s' % (f, i, OUT_DIR))
