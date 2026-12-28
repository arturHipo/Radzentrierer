#!/usr/bin/env python3
"""Führt elegoo.bin auf einem nachgebildeten Board aus: STM32F103 (Unicorn), Display, Touch, Motoren.
Aufruf: python3 test/emulator.py elegoo.bin [Ordner für Bilder]   (pip install unicorn pillow)"""
import struct, sys, pathlib
from array import array
from unicorn import *
from unicorn.arm_const import *
from PIL import Image
MUSTER = bytes.fromhex('A3BDAD0D4111BB8DDC802DD0D2C49B1E26EBE3334A15E40AB3B13C93BBAFF73E')
RCC, SCHRITTE_JE_TAKT = 0x40021000, 4500  # etwa 100 us bei 72 MHz
GPIO = {0x40010800 + 0x400 * i: 'ABCDE'[i] for i in range(5)}

class Board:
    def __init__(s, datei, kennung=0x9488, flash=None):
        d = bytearray(open(datei, 'rb').read())
        for i in range(320, min(31040, len(d))): d[i] ^= MUSTER[i & 31]  # wie der Bootloader
        s.uc = uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        uc.mem_map(0x08000000, 0x80000); uc.mem_write(0x08000000, b'\xff' * 0x80000)
        uc.mem_write(0x08007000, bytes(d))
        if flash: uc.mem_write(0x0807F800, flash)
        uc.mem_map(0x20000000, 0x10000)
        s.reg = {}
        uc.mmio_map(0x40000000, 0x30000, s.lies, 0, s.schreib, 0)
        uc.mmio_map(0xA0000000, 0x1000, s.lies, 0xA0000000, s.schreib, 0xA0000000)
        uc.mmio_map(0xE000E000, 0x1000, s.lies, 0xE000E000, s.schreib, 0xE000E000)
        uc.mmio_map(0x60010000, 0x20000, s.lcd_lies, 0, s.lcd_schreib, 0)
        s.out = {p: 0 for p in 'ABCDE'}
        s.taster = lambda pos: (1, 1)  # Endschalter rechts, links: 1 = Ruhe
        s.pos = [0, 0]; s.rad = 0; s.letzter = [0, 0]; s.kuerzester = 10**9; s.takt = 0
        s.bild = array('H', [0x1234]) * (480 * 320); s.kennung = kennung
        s.cmd = 0; s.par = []; s.madctl = None; s.log = []; s.win = [0, 0, 479, 319]; s.cx = s.cy = 0; s.nr = 0
        s.druck = None; s.bits = 0; s.wort = 0; s.miso = 0; s.heizung = False
        sp, pc = struct.unpack('<II', uc.mem_read(0x08007000, 8))
        s.vekt = struct.unpack('<48I', uc.mem_read(0x08007000, 192))
        uc.reg_write(UC_ARM_REG_SP, sp); s.pc = pc
    def lies(s, uc, off, size, basis):
        a = off + (basis or 0x40000000)
        v = s.reg.get(a, 0)
        if a == RCC: v |= (v & 1) << 1 | (v & 1 << 16) << 1 | (v & 1 << 24) << 1
        elif a == RCC + 4: v = v & ~0xC | (v & 3) << 2
        elif a == 0x40010C08: v = s.miso << 14
        elif a == 0x40010808: q = s.taster(s.pos[0]); v = q[0] << 15 | q[1] << 12
        elif a == 0x4002200C: v = 0
        return v
    def schreib(s, uc, off, size, v, basis):
        a = off + (basis or 0x40000000)
        s.reg[a] = v
        g = GPIO.get(a & ~0x3FF)
        if g and a & 0x3FF == 0x10: s.bsrr(g, v)
        elif a == 0x40022010 and v & 0x40: s.uc.mem_write(0x0807F800, b'\xff' * 2048)
    def bsrr(s, g, v):
        alt = s.out[g]; neu = alt & ~(v >> 16) | v & 0xFFFF; s.out[g] = neu; hoch = neu & ~alt; ab = alt & ~neu
        if g == 'E' and hoch & 8 and not neu & 16: s.schritt(0, 1 if neu & 4 else -1)
        if g == 'B' and hoch & 32 and not neu & 256: s.schritt(1, -1 if neu & 16 else 1)
        if g == 'E' and hoch & 1 and not neu & 2: s.rad += 1 if s.out['B'] & 512 else -1
        if s.out['C'] & 8 or s.out['A'] & 1: s.heizung = True
        if g == 'A' and ab & 128: s.bits = 0; s.wort = 0
        if g == 'B' and not s.out['A'] & 128:
            if hoch & 1 << 13:
                if s.bits or neu >> 15 & 1:
                    s.bits += 1
                    if s.bits <= 8: s.wort = s.wort << 1 | neu >> 15 & 1
            elif ab & 1 << 13 and s.bits >= 8:
                w = 0
                if s.druck: w = {0x90: s.druck[0], 0xD0: s.druck[1], 0xB0: 900}.get(s.wort, 0)
                k = s.bits - 9
                s.miso = w >> (11 - k) & 1 if 0 <= k < 12 else 0
                if s.bits == 24: s.bits = 0; s.wort = 0; s.miso = 0
    def schritt(s, n, d):
        s.pos[n] += d
        if s.letzter[n]: s.kuerzester = min(s.kuerzester, s.takt - s.letzter[n])
        s.letzter[n] = s.takt
    def lcd_lies(s, uc, off, size, _):
        s.nr += 1
        return {3: s.kennung >> 8, 4: s.kennung & 255}.get(s.nr, 0) if s.cmd == 0xD3 else 0
    def lcd_schreib(s, uc, off, size, v, _):
        if off == 0xFFFE:
            s.cmd = v; s.par = []; s.nr = 0
            if v == 0x2C: s.cx, s.cy = s.win[0], s.win[1]
            return
        if s.cmd == 0x2C:
            s.bild[s.cy * 480 + s.cx] = v
            s.cx += 1
            if s.cx > s.win[2]: s.cx = s.win[0]; s.cy = s.cy + 1 if s.cy < s.win[3] else s.win[1]
            return
        s.par.append(v)
        if s.cmd == 0x36: s.madctl = v
        if s.cmd in (0x2A, 0x2B) and len(s.par) == 4:
            i = s.cmd - 0x2A; s.win[i] = s.par[0] << 8 | s.par[1]; s.win[i + 2] = s.par[2] << 8 | s.par[3]
            assert s.win[i] <= s.win[i + 2] <= (479, 319)[i], s.win
    def irq(s, nr):
        c = s.uc.context_save()
        s.uc.reg_write(UC_ARM_REG_XPSR, 0x01000000)
        s.uc.reg_write(UC_ARM_REG_LR, 0x08000101)
        s.uc.emu_start(s.vekt[nr], 0x08000100, count=20000)
        assert s.uc.reg_read(UC_ARM_REG_PC) & ~1 == 0x08000100, 'Interrupt %d haengt' % nr
        s.uc.context_restore(c)
    def lauf(s, ms):
        for _ in range(int(ms * 10)):
            s.uc.emu_start(s.pc | 1, 0xFFFFFFFE, count=SCHRITTE_JE_TAKT)
            s.takt += 1
            n = 0
            while s.uc.reg_read(UC_ARM_REG_PRIMASK) & 1:
                s.uc.emu_start(s.uc.reg_read(UC_ARM_REG_PC) | 1, 0xFFFFFFFE, count=20); n += 1
                if n > 2000 : break
            else:
                if s.reg.get(0x40000000, 0) & 1: s.irq(44)
                if s.takt % 10 == 0 and s.reg.get(0xE000E010, 0) & 1: s.irq(15)
            s.pc = s.uc.reg_read(UC_ARM_REG_PC)
    def roh(s, x, y): return (int(3700 - y * 10.2 + x * 0.05), int(300 + x * 7.1))
    def tipp(s, x, y, ms=70, nach=250):
        s.druck = s.roh(x, y); s.lauf(ms); s.druck = None; s.lauf(nach)
    def speichere(s, name):
        im = Image.frombytes('RGB', (480, 320), b''.join(bytes(((p >> 11) * 255 // 31, (p >> 5 & 63) * 255 // 63, (p & 31) * 255 // 31)) for p in s.bild))
        im.save(name)

def kalibriere(b):
    for x, y in ((40, 40), (440, 160), (240, 280), (120, 200)): b.tipp(x, y, 400, 250)

def teil1(datei, ziel):  # ohne Endschalter, alles von Hand
    b = Board(datei); b.lauf(1100); b.speichere(ziel / '0_touch.png'); assert b.madctl == 0xA8
    kalibriere(b); b.speichere(ziel / '1_taster.png'); b.tipp(150, 280); b.speichere(ziel / '1_null_seite.png')
    b.tipp(60, 260); print('Zu, 0,1 mm:', b.pos); assert b.pos == [-8, 0]
    b.tipp(60, 260, 1500, 300); print('Zu gehalten:', b.pos); assert b.pos[0] < -50
    b.tipp(360, 260, 70, 2700); p0 = b.pos[0]; b.speichere(ziel / '2_null_hoehe.png')
    b.tipp(60, 260); b.tipp(360, 260); h0 = b.pos[1]; print('Hoehe 1 mm ab:', h0); assert h0 == -400
    b.speichere(ziel / '3_messen.png'); n0 = p0 - 2160; print('Null bei', n0)
    b.tipp(220, 180); b.tipp(60, 260, 1200, 700); s = b.pos[0]; b.tipp(130, 180); b.tipp(290, 260); b.tipp(60, 260); b.tipp(60, 260); b.tipp(60, 260)
    print('Marke bei', s, 'danach', b.pos[0]); b.speichere(ziel / '4_marke.png'); assert b.pos[0] == s - 24
    b.tipp(400, 260, 70, 250); b.speichere(ziel / '5_faehrt.png'); b.tipp(240, 100); halt = b.pos[0]; b.lauf(400)
    assert b.pos[0] == halt and halt < p0; print('Angehalten bei', halt, 'von', p0)
    b.tipp(400, 260, 70, 2500); assert b.pos[0] == p0; b.tipp(400, 260, 70, 2500); assert b.pos[0] == s + 80, (b.pos, s)
    b.tipp(350, 70); b.tipp(220, 180); b.tipp(170, 260, 1500, 500); assert b.pos[1] > h0 + 800; print('Hoehe:', b.pos[1] - h0)
    b.speichere(ziel / '6_hoehe.png'); b.tipp(430, 180); b.speichere(ziel / '7_menue.png')
    b.tipp(100, 140, 70, 500); f = bytes(b.uc.mem_read(0x0807F800, 64)); b.tipp(60, 260); q = b.pos[0]
    print('Heizausgaenge je an:', b.heizung, ' kuerzester Schrittabstand:', b.kuerzester * 100, 'us'); assert not b.heizung
    c = Board(datei, 0x9486, f); c.lauf(1100); assert c.madctl == 0xE8; c.speichere(ziel / '8_neustart.png')
    c.tipp(150, 280); c.tipp(60, 260); print('Nach Neustart, Motor umgekehrt:', c.pos); assert c.pos[0] == 8

def teil2(datei, ziel):  # Endschalter, nachgebildete Felge mit Schlag
    d = Board(datei); d.lauf(1100); kalibriere(d); finger = [0, 0]; rad = [None]
    def schalter(p):
        arm = p / 80 + 6.13  # Stellung beim Einschalten, der Firmware unbekannt
        if rad[0] is None: hr, hl = -2 * arm, -2 * arm - 1
        else: hr, hl = rad[0] + 11 - arm, 11 - rad[0] - arm
        return int(not (finger[0] or hr > .2)), int(not (finger[1] or hl > .3))
    d.taster = schalter
    finger[0] = 1; d.lauf(300); d.speichere(ziel / '9_finger.png'); finger[0] = 0; d.lauf(200); finger[1] = 1; d.lauf(200); finger[1] = 0; d.lauf(400)
    d.speichere(ziel / '10_nullen.png'); d.tipp(50, 190); assert d.pos[0] == -80, d.pos
    d.tipp(230, 230, 70, 6000); arm = d.pos[0] / 80 + 6.13; print('Automatisch genullt, Bolzen offen: %.2f mm' % arm); assert 25.5 < arm < 27.05
    d.tipp(360, 260); d.tipp(320, 180); d.speichere(ziel / '11_wahl.png'); d.tipp(180, 140)  # 8 Punkte
    werte = [.10, .35, .42, .20, -.05, -.31, -.38, -.12]
    for i, w in enumerate(werte):
        rad[0] = w
        if i == 4: d.speichere(ziel / '12_reihe.png')
        d.tipp(60, 260, 70, 300)
        if i == 0: d.speichere(ziel / '13_faehrt.png')
        d.lauf(6500 if i == 0 else 1900)
        ist = d.pos[0] / 80 + 6.13; assert abs(ist - (11 + abs(w) - .25 + 2)) < .15, (i, ist)
    d.speichere(ziel / '14_ergebnis.png'); d.tipp(240, 270)
    for w in werte: rad[0] = -w; d.tipp(60, 260, 70, 2300)
    d.speichere(ziel / '15_gewendet.png'); f = struct.unpack('<hh', d.uc.mem_read(0x0807F800 + 32, 4)); print('Gespeicherter Versatz:', f); assert f[1] == 1 and abs(f[0] - 50) < 15
    rad[0] = None; d.tipp(400, 270, 70, 4000); d.speichere(ziel / '16_messen.png'); assert abs(d.pos[0] / 80 + 6.13 - arm) < .02
    assert not d.heizung and d.rad == 0; print('Alles bestanden')

def teil3(datei, ziel):  # Radantrieb: einlernen und selbsttätig rundum messen
    import math
    d = Board(datei); d.lauf(1100); kalibriere(d); finger = [0, 0]; rad = [False]
    def schalter(p):
        arm = p / 80 + 6.13
        if not rad[0]: hr, hl = -2 * arm, -2 * arm - 1
        else: w = .3 * math.sin(d.rad / 51520 * 2 * math.pi); hr, hl = w + 11 - arm, 11 - w - arm
        return int(not (finger[0] or hr > .2)), int(not (finger[1] or hl > .3))
    d.taster = schalter
    for n in (0, 1): finger[n] = 1; d.lauf(200); finger[n] = 0; d.lauf(300)
    d.tipp(230, 230, 70, 6000); d.tipp(360, 260); rad[0] = True
    d.tipp(320, 180); d.speichere(ziel / '17_wahl.png'); d.tipp(60, 140); d.speichere(ziel / '18_reihe.png')  # 5 Punkte
    d.tipp(180, 260, 70, 300); d.speichere(ziel / '19_lernen.png'); d.tipp(180, 230, 70, 300); d.speichere(ziel / '20_dreht.png')
    while d.rad < 51520 - 200: d.lauf(50)
    d.tipp(180, 230, 70, 2000); d.speichere(ziel / '21_fein.png'); g = d.rad; d.tipp(180, 230, 70, 600); print('Marke bei', g, 'dann', d.rad); assert d.rad == g + 50
    d.tipp(300, 230, 70, 600); f = struct.unpack('<i', d.uc.mem_read(0x0807F800 + 36, 4))[0]; print('Umfang gespeichert:', f); assert f == d.rad and abs(f - 51520) < 400
    a = d.rad; t = d.takt; d.tipp(180, 260, 70, 700); d.speichere(ziel / '22_auto.png')
    while d.rad < a + f - 1 and d.takt < t + 600000: d.lauf(100)
    d.lauf(800); print('Umdrehung mit 5 Punkten: %.0f s' % ((d.takt - t) / 10000)); assert d.rad == a + f
    d.speichere(ziel / '23_ergebnis.png'); assert d.out['E'] & 2, 'Motor noch bestromt'; assert not d.heizung; print('Alles bestanden')

if __name__ == '__main__':
    datei = sys.argv[1]; ziel = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else '.'); ziel.mkdir(exist_ok=True)
    teil = sys.argv[3] if len(sys.argv) > 3 else '123'
    if '1' in teil: teil1(datei, ziel)
    if '2' in teil: teil2(datei, ziel)
    if '3' in teil: teil3(datei, ziel)
