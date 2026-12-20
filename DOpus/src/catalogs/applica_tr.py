#!/usr/bin/env python3
# PORT (26/11/26): applica le traduzioni di vamp_tr/ (formato ID<TAB>testo).
#  <lingua>.txt          -> <lingua>/DOpus4_Vamp.ct (nuovo, intero)
#  <lingua>_<Modulo>.txt -> sostituisce i blocchi di quegli ID in <lingua>/<Modulo>.ct
#                           (testo "-" = toglie il blocco: resta l'inglese)
# Gli originali vanno una volta sola in vamp_tr/orig/: si riparte sempre da quelli.
import os, re, shutil, glob
D = os.path.dirname(os.path.abspath(__file__))
TR = os.path.join(D, "vamp_tr")
LINGUA = {"deutsch": "deutsch", "francais": "fran\xe7ais"}

def leggi_tr(p):
    r = []
    for l in open(p, encoding="utf-8"):
        l = l.rstrip("\n")
        if "\t" in l:
            k, v = l.split("\t", 1); r.append((k, v))
    return r

def ids_cd(cd):
    return {m.group(1) for m in re.finditer(r"^(\w+)\s*\(", open(cd, encoding="latin-1").read(), re.M)}

for p in sorted(glob.glob(os.path.join(TR, "*.txt"))):
    nome = os.path.basename(p)[:-4]
    lang, _, mod = nome.partition("_")
    voci = leggi_tr(p)
    if not mod:
        out = os.path.join(D, lang, "DOpus4_Vamp.ct")
        with open(out, "w", encoding="latin-1") as f:
            f.write("## version $VER: dopus4_vamp.catalog 1.1 (26.11.2026)\n")
            f.write("## language %s\n## codeset 0\n;\n" % LINGUA[lang])
            for k, v in voci:
                f.write("%s\n%s\n;\n" % (k, v))
        print(out, len(voci), "voci")
        continue
    # file .ct esistente (nome con maiuscole qualsiasi)
    ct = [c for c in os.listdir(os.path.join(D, lang)) if c.lower() == ("dopus4_%s.ct" % mod.lower() if mod != "DOpus4" else "dopus4.ct")][0]
    ctp = os.path.join(D, lang, ct)
    os.makedirs(os.path.join(TR, "orig", lang), exist_ok=True)
    orig = os.path.join(TR, "orig", lang, ct)
    if not os.path.exists(orig): shutil.copy2(ctp, orig)
    cdn = "DOpus4.cd" if mod == "DOpus4" else "DOpus4_%s.cd" % mod
    ids = ids_cd(os.path.join(D, cdn))
    togli = {k for k, v in voci}
    righe = open(orig, encoding="latin-1").read().split("\n")
    out, salta = [], False
    for l in righe:
        if l.strip() in ids: salta = l.strip() in togli
        if not salta: out.append(l)
    while out and out[-1] == "": out.pop()
    out.append(";")
    n = 0
    for k, v in voci:
        if v != "-": out += [k, v, ";"]; n += 1
    open(ctp, "w", encoding="latin-1").write("\n".join(out) + "\n")
    print(ctp, "tolte", len(togli), "messe", n)
