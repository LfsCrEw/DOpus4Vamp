#!/usr/bin/env python3
"""mkicon.py - PORT ADDITION (11/11/26)

Crea un'icona Workbench (.info) partendo da un'icona esistente: tiene
l'immagine, cambia tipo, programma predefinito, tooltype e stack.

  mkicon.py <modello.info> <uscita.info> --type tool|project|drawer
            [--tool "Installer"] [--tt "APPNAME=..."]... [--stack 16000]
            [--glow immagine.png]

--glow (13/11/26): sostituisce la parte a colori con una GlowIcon (FORM ICON:
FACE + due IMAG, normale e selezionata un po' piu' chiara) costruita da un
PNG a palette fino a 256 colori. L'immagine classica a piani resta quella del
modello (si vede solo su sistemi senza icone a colori, prima di OS 3.5).

Formato: struct DiskObject (78 byte) + DrawerData (se c'e') + immagini +
stringhe (DefaultTool, ToolTypes, ToolWindow) + DrawerData2 + coda (FORM
ICON delle icone a colori, conservata cosi' com'e').
"""
import argparse
import struct


def byterun1(data):
    """ByteRun1 (PackBits): con profondita' 8 e' il RLE delle GlowIcons"""
    out = bytearray(); i = 0; n = len(data)
    while i < n:
        j = i
        while j + 1 < n and data[j + 1] == data[i] and j - i < 127: j += 1
        if j > i:                                  # ripetizione di j-i+1 byte
            out += bytes([(257 - (j - i + 1)) & 0xff, data[i]]); i = j + 1
            continue
        j = i
        while j < n and j - i < 128 and not (j + 1 < n and data[j] == data[j + 1]): j += 1
        if j == i: j = i + 1
        out += bytes([j - i - 1]) + data[i:j]; i = j
    return bytes(out)


def chunk(cid, body):
    c = cid + struct.pack('>I', len(body)) + body
    return c + (b'\0' if len(body) & 1 else b'')


def glowicon(png):
    from PIL import Image
    im = Image.open(png)
    if im.mode != 'P':
        im = im.convert('RGB').quantize(256)
    w, h = im.size
    assert 1 <= w <= 256 and 1 <= h <= 256, 'GlowIcon: massimo 256x256'
    pal = im.getpalette()[:768]
    ncol = max(im.getdata()) + 1
    pal = bytes(pal[:ncol * 3])
    data = bytes(im.getdata())
    face = struct.pack('>BBBBH', w - 1, h - 1, 0, 0x11, ncol * 3 - 1)

    def imag(palette):
        rle = byterun1(data)
        # TransparentColor, NumColors-1, Flags(bit1 = ha palette), ImageFormat
        # (1 = RLE), PaletteFormat (0 = non compressa), Depth, byte immagine-1,
        # byte palette-1
        hdr = struct.pack('>BBBBBBHH', 0, ncol - 1, 2, 1, 0, 8, len(rle) - 1, len(palette) - 1)
        return chunk(b'IMAG', hdr + rle + palette)

    chiara = bytes(min(255, c + (255 - c) // 4) for c in pal)   # selezionata: +25% verso il bianco
    corpo = b'ICON' + chunk(b'FACE', face) + imag(pal) + imag(chiara)
    return b'FORM' + struct.pack('>I', len(corpo)) + corpo

WB = {'disk': 1, 'drawer': 2, 'tool': 3, 'project': 4, 'garbage': 5}


def leggi_img(d, p):
    w, h, depth = struct.unpack('>HHH', d[p + 4:p + 10])
    n = ((w + 15) // 16) * 2 * h * depth
    return d[p:p + 20 + n], p + 20 + n


def leggi_str(d, p):
    n = struct.unpack('>I', d[p:p + 4])[0]
    return d[p + 4:p + 4 + n], p + 4 + n


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('src'); ap.add_argument('dst')
    ap.add_argument('--type', default='project')
    ap.add_argument('--tool', default=None)
    ap.add_argument('--tt', action='append', default=[])
    ap.add_argument('--stack', type=int, default=None)
    ap.add_argument('--glow', default=None)
    a = ap.parse_args()

    d = open(a.src, 'rb').read()
    assert d[:2] == b'\xe3\x10', 'non e\' un\'icona'
    hdr = bytearray(d[:78])
    gadrender, selrender = struct.unpack('>II', hdr[22:30])
    userdata = struct.unpack('>I', hdr[44:48])[0]
    dtype = hdr[48]
    deftool, tooltypes, _cx, _cy, drawerdata, toolwin, stack = struct.unpack('>IIiiIII', hdr[50:78])

    p = 78
    dd = b''
    if drawerdata:
        dd, p = d[p:p + 56], p + 56
    img1 = img2 = b''
    if gadrender: img1, p = leggi_img(d, p)
    if selrender: img2, p = leggi_img(d, p)
    if deftool: _, p = leggi_str(d, p)
    if tooltypes:
        cnt = struct.unpack('>I', d[p:p + 4])[0] // 4 - 1
        p += 4
        for _ in range(cnt): _, p = leggi_str(d, p)
    if toolwin: _, p = leggi_str(d, p)
    dd2 = b''
    if drawerdata and userdata & 0xff >= 1:
        dd2, p = d[p:p + 6], p + 6
    coda = d[p:]

    nuovo = WB[a.type]
    hdr[48] = nuovo
    tool = a.tool.encode('latin-1') + b'\0' if a.tool else b''
    tts = [t.encode('latin-1') + b'\0' for t in a.tt]
    # le icone di progetto/strumento non hanno DrawerData
    if nuovo in (3, 4):
        dd = dd2 = b''
        struct.pack_into('>I', hdr, 66, 0)
    struct.pack_into('>I', hdr, 50, 1 if tool else 0)
    struct.pack_into('>I', hdr, 54, 1 if tts else 0)
    struct.pack_into('>ii', hdr, 58, -2147483648, -2147483648)   # NO_ICON_POSITION
    struct.pack_into('>I', hdr, 70, 0)                            # niente ToolWindow
    if a.stack: struct.pack_into('>I', hdr, 74, a.stack)

    out = bytes(hdr) + dd + img1 + img2
    if tool: out += struct.pack('>I', len(tool)) + tool
    if tts:
        out += struct.pack('>I', (len(tts) + 1) * 4)
        for t in tts: out += struct.pack('>I', len(t)) + t
    if a.glow: coda = glowicon(a.glow)      # parte a colori nuova
    out += dd2 + coda
    open(a.dst, 'wb').write(out)


if __name__ == '__main__':
    main()
