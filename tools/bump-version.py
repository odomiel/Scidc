#!/usr/bin/env python3
"""Erhoeht die Version an ihren drei Stellen (seit 26.12.19-b13).

    python3 tools/bump-version.py             # JJ.MM.TT bN -> naechster Stand
    python3 tools/bump-version.py --dry-run   # nur anzeigen

Neuer Tag: das Datum wird auf heute gesetzt und der Zaehler beginnt bei b1.
Selber Tag: bN -> bN+1. Geaendert werden nur Makefile.version,
src/tcl/tcl_misc.cpp und tcl/exec.tcl; das Bundle tcl/scidc-beta erzeugt
make, ein Tag wird NICHT gesetzt (anders als bump-version.sh).

Aufgerufen auch ueber "make -C src bump-version". Die Regel dort war bis
26.12.19-b13 kaputt: sie las die Version mit einem Muster, das am \\" in
Makefile.version scheiterte, wollte in sed rechnen, und ihre @echo-Zeilen
standen als Shell-Befehle in einer Fortsetzungszeile.
"""

import datetime
import os
import re
import sys

WURZEL = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# Datei, Muster mit Gruppen (Datum, Zaehler), Schreibweise
STELLEN = [
    ("Makefile.version",     rb'SCIDB_VERSION=\\"(\d\d\.\d\d\.\d\d)-b(\d+)-Beta\\"', "{d}-b{n}-Beta"),
    ("src/tcl/tcl_misc.cpp", rb'# define SCIDB_VERSION\t"(\d\d\.\d\d\.\d\d) b(\d+) Beta"', "{d} b{n} Beta"),
    ("tcl/exec.tcl",         rb'set version "(\d\d\.\d\d\.\d\d) b(\d+) Beta"', "{d} b{n} Beta"),
]


def lesen():
    gefunden = []
    for datei, muster, _ in STELLEN:
        with open(os.path.join(WURZEL, datei), "rb") as f:
            treffer = re.findall(muster, f.read())
        if len(treffer) != 1:
            sys.exit("FEHLER: %s: Version %d-mal gefunden, erwartet einmal" % (datei, len(treffer)))
        gefunden.append((treffer[0][0].decode(), int(treffer[0][1])))
    if len(set(gefunden)) != 1:
        sys.exit("FEHLER: Versionen laufen auseinander: %s" % gefunden)
    return gefunden[0]


def naechste(datum, zaehler, heute):
    return (heute, zaehler + 1) if datum == heute else (heute, 1)


def main():
    probe = "--dry-run" in sys.argv[1:]
    datum, zaehler = lesen()
    heute = datetime.date.today().strftime("%y.%m.%d")
    neu_datum, neu_zaehler = naechste(datum, zaehler, heute)
    alt = "%s b%d" % (datum, zaehler)
    neu = "%s b%d" % (neu_datum, neu_zaehler)

    if probe:
        print("%s -> %s (nichts geschrieben)" % (alt, neu))
        return

    for datei, muster, form in STELLEN:
        pfad = os.path.join(WURZEL, datei)
        with open(pfad, "rb") as f:
            inhalt = f.read()
        m = re.search(muster, inhalt)
        ersatz = m.group(0)
        ersatz = ersatz.replace(form.format(d=datum, n=zaehler).encode(),
                                form.format(d=neu_datum, n=neu_zaehler).encode(), 1)
        assert ersatz != m.group(0), datei
        with open(pfad, "wb") as f:
            f.write(inhalt[:m.start()] + ersatz + inhalt[m.end():])

    print("%s -> %s" % (alt, neu))
    print("Danach: make, CHANGELOG-Eintrag, commit (das Bundle erzeugt make).")


if __name__ == "__main__":
    main()
