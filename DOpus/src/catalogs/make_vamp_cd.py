#!/usr/bin/env python3
"""make_vamp_cd.py - PORT ADDITION (11/11/26)

Dalla tabella unica port/vamp_strings.def  VS(ID, "inglese", "italiano")
genera:
  <out>/DOpus4_Vamp.cd            descrittore (inglese, ID espliciti)
  <out>/italiano/DOpus4_Vamp.ct   traduzione italiana

Il numero di ogni voce e' la sua POSIZIONE nella tabella, come l'enum che
port/vloc.h costruisce dallo stesso file: non possono disallinearsi.

    make_vamp_cd.py <vamp_strings.def> <cartella di uscita>
"""
import os
import re
import sys

RX = re.compile(r'^VS\((\w+),\s*"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"\)\s*$')


def leggi(path):
    voci = []
    with open(path, encoding='latin-1') as fh:
        for riga in fh:
            m = RX.match(riga.strip())
            if m:
                voci.append((m.group(1), m.group(2), m.group(3)))
    return voci


def testo_cd(c):
    """da stringa C a riga .cd: le sequenze \\" diventano ", \\n resta \\n"""
    return c.replace('\\"', '"').replace('\\\\', '\\')


def main():
    src, out = sys.argv[1], sys.argv[2]
    voci = leggi(src)
    os.makedirs(os.path.join(out, 'italiano'), exist_ok=True)

    with open(os.path.join(out, 'DOpus4_Vamp.cd'), 'w', encoding='latin-1') as cd:
        cd.write('; DOpus4_Vamp.cd - testi dei moduli nuovi (Vampire Center, AgenteIA, WAV)\n')
        cd.write('; GENERATO da catalogs/make_vamp_cd.py: modificare port/vamp_strings.def\n;\n')
        for n, (ident, en, _it) in enumerate(voci):
            cd.write('%s (%d//)\n%s\n;\n' % (ident, n, testo_cd(en)))

    with open(os.path.join(out, 'italiano', 'DOpus4_Vamp.ct'), 'w', encoding='latin-1') as ct:
        ct.write('## version $VER: dopus4_vamp.catalog 1.1 (25.11.2026)\n')
        ct.write('## language italiano\n## codeset 0\n;\n')
        for ident, en, it in voci:
            ct.write('%s\n%s\n;%s\n;\n' % (ident, testo_cd(it), testo_cd(en)))

    print('%s: %d voci' % (src, len(voci)))


if __name__ == '__main__':
    main()
