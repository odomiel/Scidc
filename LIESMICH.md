<p align="center">
  <img src="https://raw.githubusercontent.com/odomiel/Scidc/master/icons/Scidb-Logo-cropped-104x104.png" alt="Scidc-Logo" width="96">
</p>

# Scidc

**Schachdatenbank-Anwendung für Linux** — ein Fork von Scidb r1531.

[![Release](https://img.shields.io/github/v/release/odomiel/Scidc?include_prereleases)](https://github.com/odomiel/Scidc/releases)
[![Lizenz](https://img.shields.io/badge/license-GPL--2.0-blue)](COPYING)
[![Plattform](https://img.shields.io/badge/platform-Linux%20x86__64-lightgrey)](#installation)
[![Tcl/Tk](https://img.shields.io/badge/Tcl%2FTk-9.0-8A2BE2)](#aus-dem-quellcode-bauen)

Scidc liest und schreibt mehrere Schachdatenbank-Formate und bringt eine
Anbindung für Schach-Engines zur Partienanalyse mit. Engines sind nicht im
Paket enthalten; sie lassen sich aus der Anwendung heraus von den
Originalprojekten beziehen.

English version: [README.md](README.md)

## Inhalt

- [Funktionen](#funktionen)
- [Unterstützte Formate](#unterstützte-formate)
- [Installation](#installation)
- [Aus dem Quellcode bauen](#aus-dem-quellcode-bauen)
- [Skripte für Betreuer](#skripte-für-betreuer)
- [Lizenz](#lizenz)
- [Danksagung](#danksagung)

## Funktionen

- Mehrere Datenbankformate mit Lese-/Schreibzugriff
- Chess Query Language (CQL) für mächtige Partiensuchen
- Zugbaum mit Statistik pro Zug
- Engine-Analyse (UCI- und WinBoard-Protokoll)
- PGN-Import/Export, ECO-Klassifikation
- Hilfesystem auf Deutsch und Englisch

## Unterstützte Formate

| Format | Beschreibung | Zugriff |
|--------|--------------|---------|
| SI5 / SI4 / SI3 | Scid-Formate | lesen/schreiben |
| SCI / SCV | Scidb-Formate | lesen/schreiben |
| PGN | Portable Game Notation | Import/Export |

## Installation

Scidc wird als AppImage ausgeliefert — es ist keine Installation nötig.

1. Das neueste `Scidc-*-x86_64.AppImage` von der
   [Release-Seite](https://github.com/odomiel/Scidc/releases) herunterladen.
2. Ausführbar machen und starten:

   ```bash
   chmod +x Scidc-*-x86_64.AppImage
   ./Scidc-*-x86_64.AppImage
   ```

Voraussetzungen: Linux (x86_64). Das AppImage enthält alle Abhängigkeiten.

Benutzerdaten werden in `~/.scidc-beta/` gespeichert.

## Aus dem Quellcode bauen

Voraussetzungen: gcc/g++, make, X11-Entwicklungsheader. Tcl/Tk 9.0
(einschließlich der privaten Header) wird lokal von `build-tcltk.sh` gebaut;
expat und zlib werden aus den Kopien in `src/util/` gebaut und statisch gebunden.

```bash
bash build-tcltk.sh     # baut Tcl/Tk 9 nach deps/tcltk (einmalig)
./configure
make -j8                # baut das Programm und das Bundle tcl/scidc-beta
./run-scidb.sh          # startet aus dem Build-Baum
bash build-appimage.sh   # baut das AppImage nach dist/
python3 -m unittest discover -s tests -t .   # führt die Testsuite aus
```

Die ausführliche Bauanleitung steht in [INSTALL](INSTALL).

## Skripte für Betreuer

| Skript | Zweck |
|--------|-------|
| `bump-version.sh` | erhöht den Build-Zähler in allen Versionsdateien und baut neu |
| `build-appimage.sh` | baut das AppImage |
| `release.sh` | veröffentlicht ein gebautes AppImage als Release: Tag setzen, hochladen und gegenprüfen |

## Lizenz

Scidc steht unter der [GNU General Public License, Version 2](COPYING).
Scidc ist ein Fork von Scidb (r1531), Copyright (C) 2008-2011 Gregor Cramer.

## Danksagung

Der Großteil der Änderungen in diesem Fork wurde mit Unterstützung
von Claude (Anthropic KI) und Mistral (Mistral AI) entwickelt.
