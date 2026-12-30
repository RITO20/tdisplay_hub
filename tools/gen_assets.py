#!/usr/bin/env python3
"""Makes src/assets.cpp and src/assets.h: fonts, icons, demo thumbnails.
Needs Pillow, rsvg-convert and the Noto fonts. Run: python3 tools/gen_assets.py"""
import io, os, subprocess
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src')
FD = '/usr/share/fonts/noto/'
ASCII = ''.join(map(chr, range(32, 127)))
DIGITS = '0123456789:%-.hms '
FONTS = [  # name, file, px, characters
    ('mono74', 'NotoSansMono-Bold', 74, '0123456789:- '), ('mono66', 'NotoSansMono-Bold', 66, '0123456789:- '),
    ('mono64', 'NotoSansMono-Bold', 64, DIGITS), ('mono38', 'NotoSansMono-Bold', 38, DIGITS),
    ('mono32', 'NotoSansMono-Bold', 32, DIGITS), ('mono30', 'NotoSansMono-Bold', 30, DIGITS),
    ('mono19', 'NotoSansMono-Bold', 19, ASCII), ('mono17', 'NotoSansMono-Bold', 17, ASCII),
    ('mono16', 'NotoSansMono-Bold', 16, ASCII), ('mono13', 'NotoSansMono-Bold', 13, ASCII),
    ('mono11', 'NotoSansMono-Bold', 11, ASCII),
    ('bold24', 'NotoSans-Bold', 24, ASCII), ('bold20', 'NotoSans-Bold', 20, ASCII),
    ('bold18', 'NotoSans-Bold', 18, ASCII), ('bold16', 'NotoSans-Bold', 16, ASCII),
    ('bold15', 'NotoSans-Bold', 15, ASCII), ('bold14', 'NotoSans-Bold', 14, ASCII),
    ('bold13', 'NotoSans-Bold', 13, ASCII), ('bold11', 'NotoSans-Bold', 11, ASCII),
    ('bold10', 'NotoSans-Bold', 10, ASCII),
    ('med14', 'NotoSans-Medium', 14, ASCII), ('med13', 'NotoSans-Medium', 13, ASCII),
    ('med12', 'NotoSans-Medium', 12, ASCII), ('med11', 'NotoSans-Medium', 11, ASCII),
]
def stroke(d, extra=' stroke-linecap="square"', w=3):
    return f'<path d="{d}" fill="none" stroke="#fff" stroke-width="{w}"{extra}/>'
CUBE = stroke('M12 2 L21 7 V17 L12 22 L3 17 V7 Z M3 7 L12 12 L21 7 M12 12 V22', '', 1.5)
ICONS = [  # name, w, h, viewBox, svg
    ('home', 20, 20, '0 0 24 24', stroke('M3 12 L12 4 L21 12 M6 10 V20 H18 V10', '')),
    ('pause', 16, 16, '0 0 24 24', stroke('M8 5 V19 M16 5 V19')),
    ('play', 16, 16, '0 0 24 24', stroke('M8 5 L18 12 L8 19 Z')),
    ('stop', 16, 16, '0 0 24 24', stroke('M6 6 L18 18 M18 6 L6 18')),
    ('ok', 16, 16, '0 0 24 24', stroke('M5 13 L10 18 L19 7')),
    ('back', 16, 16, '0 0 24 24', stroke('M15 5 L8 12 L15 19')),
    ('next', 16, 16, '0 0 24 24', stroke('M9 5 L16 12 L9 19')),
    ('again', 16, 16, '0 0 24 24', stroke('M19 12 A7 7 0 1 1 16.5 6.6 M17 2 V7 H12')),
    ('files', 16, 16, '0 0 24 24', stroke('M4 6 H20 M4 12 H20 M4 18 H20')),
    ('warn', 72, 66, '0 0 72 66', stroke('M36 6 L68 62 L4 62 Z', ' stroke-linejoin="round"', 6)
     + '<path d="M33 25h6v19h-6zM33 49h6v6h-6z" fill="#fff"/>'),
    ('cube20', 20, 20, '0 0 24 24', CUBE), ('cube32', 32, 32, '0 0 24 24', CUBE),
    ('cube48', 48, 48, '0 0 24 24', CUBE),
]
def poly(pts, c): return f'<polygon points="{pts}" fill="{c}"/>'
CLIP = (poly('52,86 14,67 52,48 90,67', '#2b2b2b') + poly('22,60 52,75 52,82 22,67', '#c96a00')
        + poly('82,60 52,75 52,82 82,67', '#8f4b00') + poly('52,45 22,60 52,75 82,60', '#ff9a1f')
        + poly('34,28 52,37 52,66 34,57', '#c96a00') + poly('70,28 52,37 52,66 70,57', '#8f4b00')
        + poly('52,19 34,28 52,37 70,28', '#ffb14d') + '<ellipse cx="52" cy="28" rx="9" ry="4.5" fill="#3a1f00"/>')
def box(h, w):
    t, l, r = 56 - h, 40 - w, 40 + w
    return (poly(f'40,{t-w/2} {r},{t} 40,{t+w/2} {l},{t}', '#ff9a1f')
            + poly(f'{l},{t} 40,{t+w/2} 40,{56+w/2} {l},56', '#c96a00')
            + poly(f'{r},{t} 40,{t+w/2} 40,{56+w/2} {r},56', '#8f4b00'))
B = '0 0 80 80'
THUMBS = [('clip', '0 0 104 104', CLIP, (114, 72)), ('clip', B, box(10, 28), (40,)),
          ('duct', B, box(34, 18), (114, 72, 40)), ('knob', B, box(22, 22), (114, 72, 40)),
          ('spool', B, box(16, 26), (114, 72, 40))]

def svg(w, h, vb, body, bg=None):
    rect = f'<rect x="-999" y="-999" width="9999" height="9999" fill="{bg}"/>' if bg else ''
    src = f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="{vb}">{rect}{body}</svg>'
    return Image.open(io.BytesIO(subprocess.run(['rsvg-convert'], input=src.encode(), capture_output=True, check=True).stdout)).convert('RGBA')

def pack(img):  # 8 bit gray -> 4 bit, two pixels per byte
    v = [(p * 15 + 127) // 255 for p in img.tobytes()] + [0]
    return bytes(v[i] << 4 | v[i + 1] for i in range(0, len(v) - 1, 2))

def arr(data, f='{}'): 
    return '\n'.join('  ' + ','.join(f.format(x) for x in data[i:i + 24]) + ',' for i in range(0, len(data), 24))

cpp = ['// Made by tools/gen_assets.py. Do not edit.', '#include "assets.h"']
hdr = ['// Made by tools/gen_assets.py. Do not edit.', '#pragma once', '#include "canvas.h"']
total = 0
for name, file, px, chars in FONTS:
    font = ImageFont.truetype(FD + file + '.ttf', px)
    ref = ImageFont.truetype(FD + file + '.ttf', 1000)
    bits, glyphs = b'', []
    for ch in ASCII:
        if ch not in chars: glyphs.append('{0,0,0,0,0,0}'); continue
        x0, y0, x1, y1 = font.getbbox(ch, anchor='ls')
        w, h = x1 - x0, y1 - y0
        img = Image.new('L', (max(w, 1), max(h, 1)))
        ImageDraw.Draw(img).text((-x0, -y0), ch, 255, font, anchor='ls')
        if ch == ' ': w = h = 0
        glyphs.append('{%d,%d,%d,%d,%d,%d}' % (len(bits), w, h, x0, y0, round(ref.getlength(ch) * px * 64 / 1000)))
        if w: bits += pack(img)
    total += len(bits) + 95 * 12
    cpp += [f'static const uint8_t {name}_b[] = {{', arr(bits), '};', f'static const Glyph {name}_g[] = {{', '  ' + ','.join(glyphs), '};',
            f'const Font {name} = {{{px}, {name}_b, {name}_g}};']
    hdr.append(f'extern const Font {name};')
for name, w, h, vb, body in ICONS:
    cpp += [f'static const uint8_t ic_{name}_b[] = {{', arr(pack(svg(w, h, vb, body).getchannel('A'))), '};',
            f'const Icon ic_{name} = {{{w}, {h}, ic_{name}_b}};']
    hdr.append(f'extern const Icon ic_{name};')
for name, vb, body, sizes in THUMBS:
    for n in sizes:
        raw = svg(n, n, vb, body, '#101010').convert('RGB').tobytes()
        px = [(raw[i] >> 3) << 11 | (raw[i + 1] >> 2) << 5 | raw[i + 2] >> 3 for i in range(0, len(raw), 3)]
        total += len(px) * 2
        cpp += [f'const uint16_t th_{name}{n}[] = {{', arr(px), '};']
        hdr.append(f'extern const uint16_t th_{name}{n}[];')
open(os.path.join(ROOT, 'assets.cpp'), 'w').write('\n'.join(cpp) + '\n')
open(os.path.join(ROOT, 'assets.h'), 'w').write('\n'.join(hdr) + '\n')
print(f'{total / 1024:.0f} KB of flash')
