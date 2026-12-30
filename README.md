<p align="center">
  <img src="https://raw.githubusercontent.com/odomiel/Scidc/master/icons/Scidb-Logo-cropped-104x104.png" alt="Scidc logo" width="96">
</p>

# Scidc

**Chess database application for Linux** — a fork of Scidb r1531.

[![Release](https://img.shields.io/github/v/release/odomiel/Scidc?include_prereleases)](https://github.com/odomiel/Scidc/releases)
[![License](https://img.shields.io/badge/license-GPL--2.0-blue)](COPYING)
[![Platform](https://img.shields.io/badge/platform-Linux%20x86__64-lightgrey)](#installation)
[![Tcl/Tk](https://img.shields.io/badge/Tcl%2FTk-9.0-8A2BE2)](#building-from-source)

Scidc reads and writes several chess database formats and ships with built-in
chess engine support for game analysis. Engines are not bundled; they can be
fetched from their original projects from within the application.

Deutsche Fassung: [LIESMICH.md](LIESMICH.md)

## Contents

- [Features](#features)
- [Supported formats](#supported-formats)
- [Installation](#installation)
- [Building from source](#building-from-source)
- [Maintainer scripts](#maintainer-scripts)
- [License](#license)
- [Acknowledgements](#acknowledgements)

## Features

- Multiple database formats with read/write support
- Chess Query Language (CQL) for powerful game searches
- Game tree with statistics per move
- Engine analysis (UCI and WinBoard protocol)
- PGN import/export, ECO classification
- Help system in English and German

## Supported formats

| Format | Description | Access |
|--------|-------------|--------|
| SI5 / SI4 / SI3 | Scid formats | read/write |
| SCI / SCV | Scidb formats | read/write |
| PGN | Portable Game Notation | import/export |

## Installation

Scidc is distributed as an AppImage — no installation required.

1. Download the latest `Scidc-*-x86_64.AppImage` from the
   [releases page](https://github.com/odomiel/Scidc/releases).
2. Make it executable and run it:

   ```bash
   chmod +x Scidc-*-x86_64.AppImage
   ./Scidc-*-x86_64.AppImage
   ```

Requirements: Linux (x86_64). The AppImage bundles all dependencies.

User data is stored in `~/.scidc-beta/`.

## Building from source

Requirements: gcc/g++, make, X11 development headers. Tcl/Tk 9.0 (including its
private headers) is built locally by `build-tcltk.sh`; expat and zlib are built
from the copies in `src/util/` and linked statically.

```bash
bash build-tcltk.sh     # builds Tcl/Tk 9 into deps/tcltk (once)
./configure
make -j8                 # builds the program and the tcl/scidc-beta bundle
./run-scidb.sh          # start from the build tree
bash build-appimage.sh   # build the AppImage into dist/
python3 -m unittest discover -s tests -t .   # run the test suite
```

See [INSTALL](INSTALL) for detailed build instructions.

## Maintainer scripts

| Script | Purpose |
|--------|---------|
| `bump-version.sh` | raise the build counter in all version files and rebuild |
| `build-appimage.sh` | build the AppImage |
| `release.sh` | publish a built AppImage as a release: tag, upload, and verify by downloading the asset back and running it |

## License

Scidc is licensed under the [GNU General Public License, version 2](COPYING).
Scidc is a fork of Scidb (r1531), copyright (C) 2008-2011 Gregor Cramer.

## Acknowledgements

Most changes in this fork were developed with the assistance of
Claude (Anthropic AI) and Mistral (Mistral AI).
