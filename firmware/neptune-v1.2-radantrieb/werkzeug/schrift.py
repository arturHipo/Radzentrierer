#!/usr/bin/env python3
"""Erzeugt src/schrift.h (geglättete Bitmap-Schriften) aus DejaVu Sans. Braucht Pillow."""
import sys
from PIL import Image, ImageDraw, ImageFont
P = '/usr/share/fonts/truetype/dejavu/'
TEXT = ''.join(chr(c) for c in range(32, 127)) + 'ÄÖÜäöüß±'
SORTEN = [('KLEIN', 'DejaVuSans.ttf', 18, TEXT), ('MITTEL', 'DejaVuSans-Bold.ttf', 24, TEXT),
          ('GROSS', 'DejaVuSans-Bold.ttf', 56, '0123456789,-+ ')]
out = ['// Erzeugt von werkzeug/schrift.py aus DejaVu Sans, nicht von Hand ändern', '#pragma once', '#include <stdint.h>',
       'struct Zeichen { uint16_t code; uint8_t breite; uint32_t ab; };',
       'struct Schrift { uint8_t hoehe; uint16_t anzahl; const Zeichen *zeichen; const uint8_t *punkte; };']
for name, datei, groesse, satz in SORTEN:
    f = ImageFont.truetype(P + datei, groesse)
    auf, ab = f.getmetrics()
    if name == 'GROSS': ab = 8
    h = auf + ab
    punkte, tab = [], []
    for c in sorted(satz):
        w = round(f.getlength('0' if name == 'GROSS' and c in '+- ' else c))
        im = Image.new('L', (w, h), 0)
        ImageDraw.Draw(im).text(((w - f.getlength(c)) / 2 if name == 'GROSS' else 0, 0), c, 255, font=f)
        px = [v >> 4 for v in im.tobytes()]
        tab.append((ord(c), w, len(punkte)))
        px += [0] * (len(px) % 2)
        punkte += [px[i] << 4 | px[i + 1] for i in range(0, len(px), 2)]
    out.append(f'static const uint8_t P_{name}[] = {{')
    out += [','.join(map(str, punkte[i:i + 40])) + ',' for i in range(0, len(punkte), 40)]
    out.append('};')
    out.append(f'static const Zeichen Z_{name}[] = {{' + ','.join('{%d,%d,%d}' % t for t in tab) + '};')
    out.append(f'static const Schrift {name} = {{{h}, {len(tab)}, Z_{name}, P_{name}}};')
open(sys.argv[1], 'w').write('\n'.join(out) + '\n')
