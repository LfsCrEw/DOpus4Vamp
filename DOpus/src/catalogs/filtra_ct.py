#!/usr/bin/env python3
"""filtra_ct.py - PORT ADDITION (13/11/26)

  filtra_ct.py <riferimento.cd> <traduzione.ct> <uscita.ct>

Copia un .ct tenendo SOLO le traduzioni che hanno esattamente gli stessi
segnaposto printf (%s, %ld, %7ld, ...: stesso tipo, stesso ordine) del testo
inglese nel .cd di riferimento. Le altre si tolgono e il programma usa
l'inglese per quella frase.

Perche': le traduzioni della 4.17 (dopus4-os3) sono scritte per il SUO codice;
in alcune frasi la 4.17 passa i numeri come stringhe (%7s) dove il nostro
codice passa un numero (%7ld). Usarle cosi' com'e' farebbe leggere un numero
come puntatore: crash. Vale anche per qualsiasi .ct futuro.

Formato: riga ID, poi il testo su una o piu' righe (le righe che finiscono con
'\\' continuano), poi eventuale riga di commento ';'. Le righe '##' in testa
(versione, lingua, codeset) si conservano.
"""
import re
import sys

FMT = re.compile(r'%(?:%|[-+ #0-9.]*(l?)([sdxXuc]))')


def firma(testo):
    """sequenza dei segnaposto: ('s',) ('ld',)...; '%%' ignorato"""
    out = []
    for m in FMT.finditer(testo):
        if m.group(0) == '%%':
            continue
        t = m.group(2)
        out.append('s' if t == 's' else ('c' if t == 'c' else 'n'))
    return tuple(out)


def leggi(path, is_cd):
    righe = open(path, encoding='latin-1').read().split('\n')
    voci, ordine, testa = {}, [], []
    i = 0
    while i < len(righe):
        r = righe[i]
        if r.startswith('##'):
            testa.append(r); i += 1; continue
        if not r.strip() or r.startswith(';'):
            i += 1; continue
        m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*)\s*(\(.*\))?\s*$', r)
        if m and (is_cd or True):
            ident = m.group(1)
            i += 1
            parti = []
            while i < len(righe):
                t = righe[i]
                parti.append(t)
                i += 1
                if not t.endswith('\\'):
                    break
            testo = ''.join(p[:-1] if p.endswith('\\') else p for p in parti)
            if ident not in voci:
                voci[ident] = (testo, parti)
                ordine.append(ident)
            continue
        i += 1
    return voci, ordine, testa


def main():
    rif, _o, _t = leggi(sys.argv[1], True)
    ct, ordine, testa = leggi(sys.argv[2], False)
    out = list(testa)
    tenute = scartate = 0
    for ident in ordine:
        testo, parti = ct[ident]
        if ident in rif and firma(rif[ident][0]) != firma(testo):
            scartate += 1
            continue
        out.append(ident)
        out.extend(parti)
        tenute += 1
    open(sys.argv[3], 'w', encoding='latin-1').write('\n'.join(out) + '\n')
    print('%s: tenute %d, scartate %d (segnaposto diversi)' % (sys.argv[2], tenute, scartate))


if __name__ == '__main__':
    main()
