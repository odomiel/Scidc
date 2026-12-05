#!/bin/bash
# Eingabemethode: Tk legt fuer jedes Fenster einen eigenen Eingabekontext an.
# Mit ibus ueber XIM kostet jeder davon Rundreisen zum Server - unter Xwayland
# je 55-70 ms, beim Start zusammen gut 12 s, beim ersten Zeigen von Brett und
# Datenbank noch einmal Sekunden. Die in Xlib eingebaute Methode (@im=none)
# setzt Tot- und Compose-Tasten ebenso zusammen, nur ohne Server.
# SCIDC_XIM=1 behaelt die Eingabemethode der Sitzung (etwa fuer CJK-Eingabe).
# Den alten Wert gibt exec.tcl an Kindprozesse zurueck.
if [ -z "${SCIDC_XIM:-}" ]; then
    export SCIDC_XMODIFIERS="${XMODIFIERS:-}"
    export XMODIFIERS=@im=none
fi
SCIDB_SHAREDIR="$(dirname "$0")/AppDir/usr/share/scidc-beta" \
  "$(dirname "$0")/src/tkscidc-beta" \
  "$(dirname "$0")/tcl/scidc-beta" "$@"
