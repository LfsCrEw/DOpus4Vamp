# controlla-install.py - l'Installer dell'Amiga rifiuta simboli e stringhe oltre
# 512 caratteri ("Symbol or String too long"): qui ci si ferma a 450.
# Controlla anche parentesi e virgolette. Uso: python3 -I controlla-install.py <Install>
import sys
s = open(sys.argv[1], encoding='latin-1').read()
i, riga, livello, male, massimo = 0, 1, 0, 0, 0
while i < len(s):
    c = s[i]
    if c == '\n': riga += 1
    elif c == ';':
        while i < len(s) and s[i] != '\n': i += 1
        continue
    elif c == '(': livello += 1
    elif c == ')': livello -= 1
    elif c == '"':
        da, r0 = i, riga
        i += 1
        while i < len(s) and s[i] != '"':
            if s[i] == '\\': i += 1
            if i < len(s) and s[i] == '\n': riga += 1
            i += 1
        if i >= len(s): print('Install: virgolette aperte alla riga', r0); male = 1
        n = i - da - 1
        massimo = max(massimo, n)
        if n > 450: print('Install: testo di', n, 'caratteri alla riga', r0); male = 1
    i += 1
if livello: print('Install: parentesi non pari', livello); male = 1
if not male: print('Install ok, testo piu lungo:', massimo)
sys.exit(male)
