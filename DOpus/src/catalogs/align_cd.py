#!/usr/bin/env python3
"""align_cd.py - rigenera un .cd FlexCat con gli ID *veri* dell'enum.

    align_cd.py <sorgente.cd> <header con l'enum> <destinazione.cd>

Perche' serve: `GetCatalogStr(catalog, id, default)` cerca i messaggi per
*numero*, e il numero e' il valore dell'enum (STR_... in Program/dopusstrings.h,
Config/configstrings.h, ...). Il .cd originale contiene segnaposto
(STR_recremoved1..5, STR_removed_0..5) e l'enum li ha nello stesso ordine, ma
non e' detto che tutti i nomi siano in maiuscolo: la prima versione di questo
script filtrava `STR_[A-Z0-9_]+` e **saltava le voci minuscole**, sfasando tutti
gli ID successivi di 5 (Program) e 6 (Config). Sintomo: About/Version che
mostrano i testi di altri messaggi ("MEMORIA", "Controllo stampa").

Per non ripetere l'errore qui si legge l'enum **completo** (minuscole incluse,
eventuali `= numero` rispettati) e si scrivono gli ID in modo **esplicito**:
`NOME (id)`. FlexCat numera i messaggi come dicono le parentesi, non come viene.
"""
import re
import sys


def parse_cd(path):
    """nome -> testo inglese, dal .cd originale (i nomi restano l'ancora)."""
    texts, cur = {}, None
    with open(path, encoding='latin-1') as fh:
        for line in fh.read().split('\n'):
            m = re.match(r'^(STR_\w+)\s+\(', line)
            if m:
                cur = m.group(1)
                texts.setdefault(cur, '')
            elif cur and not line.startswith(';') and line.strip():
                texts[cur] += line
    return texts


def enum_ids(header):
    """[(nome, id)] nell'ordine dell'enum, valori espliciti compresi."""
    with open(header, encoding='latin-1') as fh:
        text = fh.read()
    body = text[text.index('enum') + 4:]
    body = body[:body.index('}')]
    out, nxt = [], 0
    for line in body.split('\n'):
        line = line.split('//')[0]
        m = re.match(r'\s*(STR_[A-Za-z0-9_]+)\s*(?:=\s*(\d+))?\s*,', line)
        if m:
            if m.group(2):
                nxt = int(m.group(2))
            out.append((m.group(1), nxt))
            nxt += 1
    return out


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    src_cd, header, dst_cd = sys.argv[1:4]
    texts = parse_cd(src_cd)
    entries = enum_ids(header)
    missing = [n for n, _ in entries if n not in texts]
    with open(dst_cd, 'w', encoding='latin-1') as out:
        out.write('; generato da align_cd.py - ID espliciti = valori dell\'enum\n')
        for name, ident in entries:
            # sintassi FlexCat: NOME (id/minlen/maxlen); vuoti = nessun vincolo
            out.write('%s (%d//)\n%s\n' % (name, ident, texts.get(name, name)))
    print('%s: %d voci, %d nomi assenti dal .cd originale' % (dst_cd, len(entries), len(missing)))
    if missing:
        print('   assenti:', ', '.join(missing[:8]), '...' if len(missing) > 8 else '')


if __name__ == '__main__':
    main()
