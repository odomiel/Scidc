# ======================================================================
# Lage 3 -- das laufende Programm.
#
# Lage 1 prueft Text, Lage 2 die DB-Schicht ohne Oberflaeche. Hier wird
# das Programm wirklich gestartet und von aussen befragt: ueber Tk
# "send" an die Anwendungskennung Scidc. Nur so laesst sich pruefen, was
# erst zur Laufzeit entsteht -- dass C++, Tcl und Bundle dieselbe
# Version melden, dass Tcl 9 beide Sprachdateien annimmt, dass die
# dokumentierten Widgetpfade stimmen und die Spalten ziehbar sind.
#
# Drei Vorsichtsmassnahmen:
#
#   * **Fremde Instanz wird nie angefasst.** Die Kennung Scidc ist pro
#     X-Anzeige eindeutig. Antwortet schon jemand, wird uebersprungen --
#     ein Test darf das laufende Programm des Benutzers nicht abschiessen
#     und auch nicht aus Versehen dessen Bestaende befragen.
#   * **Eigenes HOME.** start.tcl leitet das Benutzerverzeichnis aus
#     [file tildeexpand ~] ab, folgt also $HOME. Ein Verzeichnis im
#     Scratchpad genuegt, ohne eine Zeile Programmcode zu aendern.
#   * **Kein Erststart.** Bei fehlendem config/options.dat setzt
#     start.tcl setup=1, und Startup2 oeffnet Sprachwahl und
#     Engine-Download -- zwei Dialoge, die den Lauf anhalten wuerden.
#     Das Verzeichnisgerippe wird darum vorher angelegt.
#
# Uebersprungen wird ohne DISPLAY, ohne gebautes Binary/Bundle, ohne
# deps/tcltk und bei fremder Instanz. Die Reihe bleibt damit in einem
# frischen Klon lauffaehig.
# ======================================================================

import base64
import os
import re
import select
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import unittest

from . import pfad, python_kodierung, sprachen, sprachzeilen
from .test_version import version_aus_makefile, vergleichbar


WARTEZEIT = 90          # Sekunden bis die Kennung da sein muss
ANTWORTZEIT = 30        # Sekunden je Frage

UNTERVERZEICHNISSE = (
    "log", "photos", "backup", "layout", "config", "themes",
    os.path.join("engines", "bin"),
) + tuple(
    os.path.join("textures", a, b)
    for a in ("tile", "lite", "dark")
    for b in ("marble", "wood", "misc")
)

# Der Treiber haelt die Verbindung offen und schickt jede Frage weiter.
# base64 in beiden Richtungen, damit Zeilenumbrueche und Umlaute im
# Skript wie in der Antwort unversehrt bleiben.
TREIBER = r"""
package require Tk
wm withdraw .
fconfigure stdin -buffering line -translation lf
fconfigure stdout -buffering line -translation lf

while {[gets stdin line] >= 0} {
	if {$line eq "@@QUIT"} break
	set script [encoding convertfrom utf-8 [binary decode base64 $line]]
	if {[catch {send Scidc $script} antwort]} {
		puts "ERR [binary encode base64 [encoding convertto utf-8 $antwort]]"
	} else {
		puts "OK [binary encode base64 [encoding convertto utf-8 $antwort]]"
	}
}
exit
"""


XMODIFIERS_PROBE = "@im=probe"


class Instanz:
    """Gestartetes Programm samt Treiber fuer "send"."""

    def __init__(self):
        self.heim = tempfile.mkdtemp(prefix="scidc-lage3-")
        self.programm = None
        self.treiber = None
        self.treiberdatei = None
        self.protokoll = os.path.join(self.heim, "lauf.log")
        self.startausgabe = None
        self.endwert = None
        self.endausgabe = ""

    # --- Aufbau ----------------------------------------------------

    def gerippe(self):
        """Legt ~/.scidc-beta an, damit start.tcl setup=0 sieht."""
        wurzel = os.path.join(self.heim, ".scidc-beta")

        for teil in UNTERVERZEICHNISSE:
            os.makedirs(os.path.join(wurzel, teil), exist_ok=True)

        open(os.path.join(wurzel, "config", "options.dat"), "w").close()

    def starten(self):
        self.gerippe()

        umgebung = dict(os.environ)
        umgebung["HOME"] = self.heim
        umgebung["SCIDB_SHAREDIR"] = pfad("AppDir", "usr", "share", "scidc-beta")
        # Wie AppRun und run-scidb.sh: ohne Eingabemethode der Sitzung
        # (mit ibus dauerte der Start hier sonst gut 12 s laenger). Der
        # Probewert muss in der Instanz wieder ankommen, siehe
        # test_eingabemethode_geht_an_kindprozesse_zurueck.
        umgebung["SCIDC_XMODIFIERS"] = XMODIFIERS_PROBE
        umgebung["XMODIFIERS"] = "@im=none"

        with open(self.protokoll, "wb") as log:
            self.programm = subprocess.Popen(
                [pfad("src", "tkscidc-beta"), pfad("tcl", "scidc-beta")],
                cwd=pfad(), env=umgebung,
                stdin=subprocess.DEVNULL, stdout=log, stderr=log,
                start_new_session=True)

        # Der Treiber MUSS als Datei laufen. Ein wish ohne Skriptargument
        # liest stdin interaktiv; dann mischen sich Eingabeaufforderung und
        # Ergebniszeilen, und das Lesen haengt - daran hing der erste Anlauf.
        self.treiberdatei = os.path.join(self.heim, "treiber.tcl")

        with open(self.treiberdatei, "w", encoding="utf-8") as f:
            f.write(TREIBER)

        self.treiber = subprocess.Popen(
            [pfad("deps", "tcltk", "bin", "wish9.0"), self.treiberdatei],
            cwd=pfad(),
            env=dict(os.environ, LD_LIBRARY_PATH=pfad("deps", "tcltk", "lib")),
            stdin=subprocess.PIPE, stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL)

        self.warten()
        self.startausgabe = self.ausgabe()

    def warten(self):
        """Wartet auf die Kennung -- nicht blind schlafen."""
        ende = time.time() + WARTEZEIT

        while time.time() < ende:
            if self.programm.poll() is not None:
                raise AssertionError(
                    "Programm beendet sich beim Start:\n" + self.ausgabe())

            gut, antwort = self.roh("set ::scidc::version")

            # Erst nach Startup2 ist der Start fertig: es waehlt noch den
            # Anfangsreiter und wuerde einen frueh geoeffneten Reiter
            # wieder verdecken (gemessen 26.12.06-b8).
            if gut and self.roh(STARTUP_FERTIG) == (True, "1"):
                self.roh("update")
                return antwort

            time.sleep(0.5)

        raise AssertionError("Kennung Scidc antwortet nicht:\n" + self.ausgabe())

    # --- Abbau -----------------------------------------------------

    def beenden(self):
        if self.treiber is not None:
            try:
                self.roh("after 50 exit")           # freundlich
                self.treiber.stdin.write(b"@@QUIT\n")
                self.treiber.stdin.flush()
                self.treiber.wait(timeout=10)
            except Exception:
                self.treiber.kill()

            # Ohne das meldet Python beim Abbau ResourceWarning fuer die
            # beiden Rohre des Treibers.
            for rohr in (self.treiber.stdin, self.treiber.stdout):
                if rohr is not None:
                    try:
                        rohr.close()
                    except Exception:
                        pass

        if self.programm is not None and self.programm.poll() is None:
            try:
                self.programm.wait(timeout=10)
            except subprocess.TimeoutExpired:
                os.killpg(os.getpgid(self.programm.pid), signal.SIGKILL)

        # Rueckgabewert und Protokoll festhalten, bevor das Heim geht:
        # tearDownModule prueft, ob das Programm sauber endet.
        if self.programm is not None:
            self.endwert = self.programm.poll()
            self.endausgabe = self.ausgabe()

        shutil.rmtree(self.heim, ignore_errors=True)

    # --- Fragen ----------------------------------------------------

    def roh(self, skript):
        """(gelungen, Antwort) -- ohne Ausnahme bei einem Tcl-Fehler."""
        zeile = base64.b64encode(skript.encode("utf-8")) + b"\n"
        self.treiber.stdin.write(zeile)
        self.treiber.stdin.flush()

        # Zeitgrenze statt endlosem Blockieren: ein haengender Treiber
        # soll den Lauf nicht anhalten, sondern den Fall roetten.
        bereit, _, _ = select.select([self.treiber.stdout], [], [], ANTWORTZEIT)

        if not bereit:
            raise AssertionError(
                f"keine Antwort binnen {ANTWORTZEIT}s auf:\n{skript}")

        antwort = self.treiber.stdout.readline().decode("utf-8").strip()

        if not antwort:
            raise AssertionError("Treiber antwortet nicht mehr")

        marke, _, rest = antwort.partition(" ")
        text = base64.b64decode(rest).decode("utf-8") if rest else ""
        return marke == "OK", text

    def frage(self, skript):
        gut, text = self.roh(skript)

        if not gut:
            raise AssertionError(f"{skript}\n -> {text}")

        return text

    def ausgabe(self):
        try:
            with open(self.protokoll, "rb") as f:
                return f.read().decode("utf-8", "replace")
        except OSError:
            return "(kein Protokoll)"

    def startprotokoll(self):
        """Das Protokoll, wie es **nach dem Hochfahren** aussah.

        Spaetere Faelle schreiben selbst hinein -- der
        Datenbankbetrieb etwa provoziert absichtlich Fehler. Der
        Startlauf ist aber nur das, was bis zur ersten Antwort
        aufgelaufen ist, und genau darauf prueft
        test_startlauf_ohne_ausnahme.
        """
        if self.startausgabe is None:
            self.startausgabe = self.ausgabe()

        return self.startausgabe


STARTUP_FERTIG = """expr {[info exists ::application::Vars(ready)] && $::application::Vars(ready)
    && ![string match *Startup2* [lmap a [after info] {after info $a}]]}"""

INSTANZ = None
GRUND = None


def setUpModule():
    global INSTANZ, GRUND

    if not os.environ.get("DISPLAY"):
        GRUND = "keine X-Anzeige (DISPLAY leer)"
        return

    for teil in (("src", "tkscidc-beta"), ("tcl", "scidc-beta"),
                 ("deps", "tcltk", "bin", "wish9.0"),
                 ("AppDir", "usr", "share", "scidc-beta")):
        if not os.path.exists(pfad(*teil)):
            GRUND = f"{os.path.join(*teil)} fehlt (nicht gebaut)"
            return

    # Fremde Instanz? Dann Finger weg.
    fremd = subprocess.run(
        [pfad("deps", "tcltk", "bin", "wish9.0")],
        input=b"package require Tk\nwm withdraw .\nputs [winfo interps]\nexit\n",
        cwd=pfad(),
        env=dict(os.environ, LD_LIBRARY_PATH=pfad("deps", "tcltk", "lib")),
        stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=60)

    if b"Scidc" in fremd.stdout:
        GRUND = "eine Instanz laeuft schon (wird nicht angefasst)"
        return

    INSTANZ = Instanz()

    try:
        INSTANZ.starten()
    except Exception as fehler:
        INSTANZ.beenden()
        INSTANZ = None
        raise AssertionError(f"Start fuer Lage 3 misslungen: {fehler}")


def tearDownModule():
    global INSTANZ

    if INSTANZ is not None:
        instanz, INSTANZ = INSTANZ, None
        instanz.beenden()

        # Seit 26.12.12-b7. Bis b6 endete jedes exit mit SIGABRT (-6):
        # Destroy-Handler des TWM fragten beim Abbau tk::exists und
        # tk::isAlreadyDead, beide gingen ueber tk::mainWindow(), und das
        # warf, weil das Hauptfenster in Tcl_Exit schon weg war. Die
        # Ausnahme lief durch Tk_HandleEvent -- terminate. Geprueft wird
        # hier, nach allen Faellen, also mit allem, was sie geoeffnet haben.
        # Nur der Rueckgabewert: einige Faelle provozieren absichtlich
        # Ausnahmen, deren Diagnose im Protokoll steht.
        if instanz.endwert != 0:
            raise AssertionError(
                "Programm endet nicht sauber (Rueckgabewert %r):\n%s"
                % (instanz.endwert, instanz.endausgabe[-3000:]))


class TestLaufend(unittest.TestCase):

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

    def test_version_stimmt_zur_laufzeit(self):
        # Lage 1 vergleicht die drei Dateien. Erst hier zeigt sich, ob
        # C++ und das gebaute Bundle wirklich dasselbe melden -- genau
        # dieser Konflikt bricht sonst den Start ab.
        self.assertEqual(vergleichbar(INSTANZ.frage("set ::scidc::version")),
                         vergleichbar(version_aus_makefile()))

    def test_lauf_ist_vom_benutzer_getrennt(self):
        benutzer = INSTANZ.frage("set ::scidc::dir::user")

        self.assertTrue(benutzer.startswith(INSTANZ.heim),
                        f"{benutzer} liegt nicht unter {INSTANZ.heim}")
        self.assertEqual(INSTANZ.frage("set ::scidc::dir::setup"), "0",
                         "Erststart erkannt -- die Dialoge haetten den Lauf angehalten")

    def test_eingabemethode_geht_an_kindprozesse_zurueck(self):
        # Tk hat beim Start schon @im=none geoeffnet; exec.tcl setzt den
        # Wert der Sitzung zurueck, damit Browser und Engines ihn erben.
        self.assertEqual(INSTANZ.frage("set ::env(XMODIFIERS)"), XMODIFIERS_PROBE)
        self.assertEqual(INSTANZ.frage("info exists ::env(SCIDC_XMODIFIERS)"), "0")

    def test_startlauf_ohne_ausnahme(self):
        text = INSTANZ.startprotokoll()

        for marke in ("(what)", "(func)", "assertion failed",
                      "precondition violation", "TWM load failed"):
            self.assertNotIn(marke, text, f"{marke} im Startprotokoll:\n{text[-2000:]}")

    def test_alle_sprachen_werden_angenommen(self):
        # Passen Datei und Deklaration in localization.tcl nicht
        # zusammen, bricht Tcl 9 die komplette Uebersetzung ab. Das zeigt
        # sich nur hier.
        tabelle = sprachen()
        self.assertEqual(len(tabelle), 2)

        try:
            for name, kuerzel, _, datei in tabelle:
                gut, text = INSTANZ.roh(f"::mc::setLang {kuerzel}")
                self.assertTrue(gut, f"{name} ({datei}): {text}")
                self.assertEqual(INSTANZ.frage("set ::mc::langID"), kuerzel, name)
        finally:
            INSTANZ.frage("::mc::setLang en")

    def test_entfernte_sprache_faellt_still_auf_englisch(self):
        """Espanol, Italiano, Magyar, Svenska gibt es seit 26.12.05-b9
        nicht mehr. Steht eine davon noch in options.dat, soll der Start
        bei Englisch landen -- ohne den Aufruf nach Freiwilligen, den
        selectLang fuer unbekannte Sprachen per "after idle" einplant.

        ::dialog::info wird dafuer kurz durch eine Aufzeichnung ersetzt:
        ein echter Dialog ist modal und haelt die Instanz an. Gegenprobe
        mit einer erfundenen Sprache: dort muss der Aufruf weiter kommen,
        sonst belegte der erste Teil nichts.
        """
        INSTANZ.frage("rename ::dialog::info ::dialog::__info_probe; "
                      "set ::__probeInfo 0; "
                      "proc ::dialog::info {args} { incr ::__probeInfo }")
        try:
            INSTANZ.frage("::mc::selectLang Espa\u00f1ol; update idletasks")
            self.assertEqual(INSTANZ.frage("set ::mc::langID"), "en")
            self.assertEqual(INSTANZ.frage("set ::__probeInfo"), "0",
                             "fuer eine entfernte Sprache kam der Freiwilligen-Aufruf")

            INSTANZ.frage("::mc::selectLang Klingonisch; update idletasks")
            self.assertEqual(INSTANZ.frage("set ::mc::langID"), "en")
            self.assertEqual(INSTANZ.frage("set ::__probeInfo"), "1",
                             "Gegenprobe: fuer eine unbekannte Sprache kam kein Aufruf")
        finally:
            INSTANZ.frage("rename ::dialog::info {}; "
                          "rename ::dialog::__info_probe ::dialog::info; "
                          "unset -nocomplain ::__probeInfo")
            INSTANZ.frage("::mc::setLang en")

    def test_eco_und_nag_texte_mit_umlauten(self):
        """lang/eco und lang/nag sind seit 26.12.20-b11 UTF-8 und werden
        unabhaengig von der Kodierung der Sprachdatei so gelesen. Dazu
        wandelte browser.tcl die Eroeffnungszeile ein zweites Mal mit
        `encoding convertfrom iso8859-1`: fuer Latin-1 wirkungslos, fuer
        jedes Zeichen darueber unter Tcl 9 ein Fehler. Dasselbe tat
        translateEco selbst (Encode) -- fuer echte Namen der ECO-Tabelle mit
        c-Akut oder Halbgeviertstrich, in jeder Sprache."""
        try:
            for sprache, name, erwartet in (
                    ("en", "Gligori\u0107-Taimanov System", "Gligori\u0107-Taimanov System"),
                    ("en", "Romanishin\u2013Psakhis Variation", "Romanishin\u2013Psakhis Variation"),
                    ("de", "Gligori\u0107-Taimanov System", "Gligori\u0107-Taimanov System"),
                    ("de", "Romanishin\u2013Psakhis Variation", "Romanishin\u2013Psakhis Variante")):
                INSTANZ.frage("::mc::setLang %s" % sprache)
                with self.subTest(sprache=sprache, name=name):
                    self.assertEqual(INSTANZ.roh("::mc::translateEco {%s}" % name), (True, erwartet))
            INSTANZ.frage("::mc::setLang de")
            self.assertEqual(INSTANZ.frage("::mc::translateEco {King's Gambit}"),
                             "K\u00f6nigsgambit")
            self.assertIn("\u00fcberw\u00e4ltigenden",
                          INSTANZ.frage("set ::annotation::mc::Nag(20)"))
            # Eroeffnungsname mit Halbgeviertstrich (jenseits von Latin-1)
            # (echte Zeichen: in geschweiften Klammern ersetzt Tcl kein \u)
            name = "K\u00f6nig \u2013 Gambit"
            gut, text = INSTANZ.roh("lindex [::browser::makeOpeningLines "
                                    "{0 {} C30 {{%s} {%s}}}] 0" % (name, name))
            self.assertTrue(gut, text)
            self.assertIn("\u2013", text)
        finally:
            INSTANZ.frage("::mc::setLang en")

    def test_text_korrekturen_aus_revised_text(self):
        """Seit 26.12.20-b22: fuenf Korrekturen aus dem Original des Text-Forks
        (tcltk/tk, Zweig revised_text), nach dessen Upstream-Tests. Gegenprobe
        am alten Stand: "get -displaychars" und das Umschalten von -elide
        bringen die Instanz zum Absturz, "+ 1 displaylines" liefert 1002.0
        statt 952.0. Nicht nachstellbar ist der Lesefehler in ResizeLengths
        (liest Stapelspeicher hinter dem Puffer, faellt ohne Instrumentierung
        nicht auf) und TkTextUpdateLineMetrics; der Fall mit Tags und -undo 1
        steht trotzdem hier, er ist der fuer Scidc erreichbare."""
        T = ".__probeX.t"
        try:
            # revised_text 3558b31ca, Test textIndex-19.15
            INSTANZ.frage("toplevel .__probeX; pack [text .__probeX.t]; "
                          "for {set n 1} {$n <= 1000} {incr n} { .__probeX.t insert end \"Line $n\n\" }; "
                          ".__probeX.t tag configure Elided -elide 1; "
                          ".__probeX.t tag add Elided 6.0 951.0; update idletasks; .__probeX.t sync")
            self.assertEqual(INSTANZ.frage(
                f"list [{T} index {{951.0 + 1 displaylines}}] [{T} index {{951.0 + 7 displaylines}}]"),
                "952.0 958.0")
            # revised_text cfc0c9461, Test textIndex-19.16
            INSTANZ.frage(f"{T} delete 1.0 end; "
                          f"for {{set n 1}} {{$n <= 10}} {{incr n}} {{ {T} insert end \"Line $n\n\" }}; "
                          f"{T} tag remove Elided 1.0 end; {T} tag add Elided 6.0 9.0; "
                          f"update idletasks; {T} sync")
            gut, text = INSTANZ.roh(f"string length [{T} get -displaychars {{6.6 linestart - 1i}} 6.6]")
            self.assertTrue(gut, text)
            self.assertEqual(text, "1")
            # revised_text d94abc767, Test btree-14r.3
            gut, text = INSTANZ.roh(
                f"{T} delete 1.0 end; {T} insert end text_ellipse tag_ellipse; "
                f"{T} insert end text_hidden tag_hidden; "
                f"{T} tag configure tag_hidden -elide 1; {T} tag configure tag_ellipse -elide 1; "
                f"{T} tag configure tag_hidden -elide 0; {T} get 1.0 end-1c")
            self.assertTrue(gut, text)
            self.assertEqual(text, "text_ellipsetext_hidden")
            # revised_text ecb9bad04, Test text-39r.15 (Tags mit -undo 1)
            gut, text = INSTANZ.roh(
                f"destroy {T}; pack [text {T} -undo 1]; update idletasks; "
                f"{T} insert end {{'Line1'}}; {T} tag add operator 1.0 1.1; "
                f"{T} tag add operator 1.3 1.4; {T} tag add operator 1.6 1.7; "
                f"{T} tag remove operator 1.0 1.4; {T} tag ranges operator")
            self.assertTrue(gut, text)
            self.assertEqual(text, "1.6 1.7")
        finally:
            INSTANZ.frage("destroy .__probeX")

    def test_text_undo_einfuegung_davor(self):
        """Seit 26.12.21-b1: revised_text 6fdbb1b0e [cef1ef9d52]. Eine Einfuegung
        wurde im Undo-Stapel mit der vorigen zusammengelegt, wenn sie dort endete,
        wo jene begann - obwohl sie jene verschoben hatte. "edit undo" entfernte
        dann falsche Bereiche oder brach mit einer Zusicherung ab (Gegenprobe: die
        Instanz stirbt). Auch mit den Voreinstellungen (-autoseparators 1), wie im
        Kommentareditor. Dazu der Schutz in "edit info -undocommands" nach
        "tag delete" (8a0ed796e, vorher Speicherzugriffsfehler)."""
        T = ".__probeU.t"
        try:
            # Test text-27.48, mit -autoseparators 0
            gut, text = INSTANZ.roh(
                f"toplevel .__probeU; text {T} -undo 1 -autoseparators 0; "
                f"{T} insert end ab; {T} insert 1.1 \"x\nz\"; {T} insert 2.0 w; "
                f"{T} insert 1.0 \"\n\"; {T} edit undo; set r [list [{T} get 1.0 end-1c]]; "
                f"{T} edit redo; lappend r [string map [list \\n |] [{T} get 1.0 end-1c]]")
            self.assertTrue(gut, text)
            self.assertEqual(text, "{} |ax|wzb")
            # Test text-27.49, mit Voreinstellungen
            gut, text = INSTANZ.roh(
                f"destroy {T}; text {T} -undo 1; {T} insert end abc; "
                f"{T} insert 1.1 \"\nz\"; {T} insert 2.0 w; {T} insert 1.0 \"\n\"; "
                f"{T} edit undo; {T} get 1.0 end-1c")
            self.assertTrue(gut, text)
            self.assertEqual(text, "")
            # Test text-27.50, mit Tags
            gut, text = INSTANZ.roh(
                f"destroy {T}; text {T} -undo 1 -autoseparators 0; "
                f"{T} insert end lhld B; {T} insert 1.1 \"uu\na\" C; {T} insert 2.0 uodd; "
                f"{T} insert 1.0 \"\n\" B; {T} edit undo; {T} get 1.0 end-1c")
            self.assertTrue(gut, text)
            self.assertEqual(text, "")
            # edit info -undocommands nach tag delete
            gut, text = INSTANZ.roh(
                f"destroy {T}; text {T} -undo 1; {T} insert end abcdef; {T} edit reset; "
                f"{T} tag add T1 1.0 1.2; {T} tag delete T1; "
                f"llength [{T} edit info -undocommands]")
            self.assertTrue(gut, text)
        finally:
            INSTANZ.frage("destroy .__probeU")

    def test_text_undo_replace_trennstrich(self):
        """Seit 26.12.22-b1: Abstuerze im Text-Fork, gefunden mit Zufallsfolgen
        und mit den Upstream-Tests der Nebenzweig-Korrekturen (Faelle 6 bis 9)
        aus insert/delete/replace/tag/mark/undo (je Fall die kuerzeste Folge).
        Gegenprobe am alten Stand: jede der fuenf Folgen bricht mit einer
        Zusicherung ab, die letzte meldet die Konsistenzpruefung.
        1. Undo einer Gruppe aus mehreren Schritten, Widget nicht angezeigt:
           FindNewTopPosition verglich mit einem topIndex, dessen Zeile der
           erste Schritt geloescht hatte (eigene Korrektur).
        2. Zwei Loeschungen rueckwaerts (Ruecktaste) und Undo: der Anfang der
           zusammengelegten Loeschung wurde negativ (revised_text 35be095ae).
        3. replace ueber die oberste Zeile, Widget nicht angezeigt: das Einfuegen verglich mit dem
           gesicherten, nicht neu aufgebauten topIndex (eigene Korrektur).
        4. count bzw. replace ueber einen weichen Trennstrich (fe45aee0b).
        5. Zeichen neben einem weichen Trennstrich wurden nicht mit den
           Nachbarn zusammengelegt (759236914, 54008fb78)."""
        T = ".__probeR.t"
        # Nicht angezeigt (kein pack): die Faelle 1 und 3 greifen nur, wenn das
        # Widget nicht auf dem Bildschirm ist (verdeckter Reiter oder Bereich).
        neu = (f"destroy {T}; text {T} -undo 1 -width 30 -height 10 -wrap word; "
               f"update idletasks; ")
        try:
            INSTANZ.frage("toplevel .__probeR")
            faelle = [
                ("undo_gruppe",
                 f"{T} insert end {{abcdefgh }}; {T} edit separator; {T} insert 1.7 X; "
                 f"{T} edit undo; {T} see 1.6; {T} insert 1.1 {{K }}; "
                 f"{T} insert 1.4 \"\nY\"; {T} edit undo; {T} get 1.0 end-1c",
                 "abcdefgh "),
                ("ruecktaste",
                 f"{T} insert end {{Variante }}; {T} delete 1.3 1.8; {T} delete 1.1 1.3; "
                 f"{T} edit undo; {T} get 1.0 end-1c",
                 "Variante "),
                ("replace_oben",
                 f"{T} insert end \"\nZug\"; update idletasks; {T} see 2.2; "
                 f"{T} replace 1.0 end-1c Eroeffnung B; {T} get 1.0 end-1c",
                 "Eroeffnung"),
                ("trennstrich_count",
                 f"{T} insert end \"Kom\u00admentar\"; set n [{T} count -chars 1.0 end]; "
                 f"{T} replace 1.0 end-1c Variante B; list $n [{T} get 1.0 end-1c]",
                 "11 Variante"),
                ("trennstrich_segmente",
                 f"{T} debug 1; {T} insert end abcdef; {T} insert 1.2 \"u\u00adv\"; "
                 f"{T} insert end \"\nErö\u00adffnung\"; {T} insert 2.3 {{Zug }}; "
                 f"{T} insert 1.0 x; {T} debug 0; "
                 f"string map [list \u00ad -] [{T} get 1.0 end-1c]",
                 "xabu-vcdef\nEröZug -ffnung"),
                # revised_text d1aae4460 (btree-14.128)
                ("zwei_trennstriche",
                 f"{T} debug 1; {T} insert end abc; {T} insert 1.2 \"\u00ad\u00ad\"; "
                 f"{T} debug 0; {T} count -indices 1.0 end-1c",
                 "5"),
                # revised_text 2ae37b236 (btree-14.123)
                ("trennstrich_zeilenumbruch",
                 f"{T} debug 1; {T} insert end ab A; {T} insert end c; "
                 f"{T} insert 1.3 \"s\u00ad\no\"; {T} debug 0; "
                 f"split [string map [list \u00ad -] [{T} get 1.0 end-1c]] \\n",
                 "abcs- o"),
                # revised_text b1086fc58 (textIndex-30.2): Umlaut vor einem Bild
                ("umlaut_vor_bild",
                 f"image create photo ::__probeR_img -width 4 -height 4; "
                 f"{T} insert end \u00e9; {T} image create end -image ::__probeR_img; "
                 f"{T} insert end x; {T} tag add T 1.0; "
                 f"set r [list [{T} tag ranges T] [{T} index {{1.0 + 2 indices}}]]; "
                 f"image delete ::__probeR_img; set r",
                 "{1.0 1.1} 1.2"),
                # revised_text fe2ad007a (textTag-20.1): tag raise mit Undo
                ("tag_raise_undo",
                 f"{T} tag configure B; {T} tag configure P; {T} tag raise B; "
                 f"{T} edit undo; {T} edit redo; {T} edit undo; {T} insert 1.0 x B; "
                 f"destroy {T}; set ok 1",
                 "1"),
            ]
            for name, skript, erwartet in faelle:
                with self.subTest(name):
                    gut, text = INSTANZ.roh(neu + skript)
                    self.assertTrue(gut, text)
                    self.assertEqual(text, erwartet.replace("\\n", "\n"))
        finally:
            INSTANZ.frage("destroy .__probeR")

    def test_text_cursor_und_randfarbe(self):
        """Seit 26.12.22-b2, Bug 6e16952a49 von revised_text, gemessen an den
        Bildpunkten des Fensters (XGetImage): (1) bei -padx 0 war der Cursor
        unsichtbar, seine Breite wurde auf den Innenabstand begrenzt (wie
        Upstream 8ea887e51 ff.: immer -insertwidth, die linke Haelfte wird
        abgeschnitten). (2) -lmargincolor malte einen Streifen in den
        Innenabstand, auch ohne linken Rand (ff4381409, mit genauer Flaeche).
        Gegenprobe am alten Stand: beide Faelle rot. Hinter dem Cursor stehen
        Leerzeichen: je nach Schriftaufbereitung ragt sonst die Kantenglaettung
        des ersten Zeichens in die rechte Cursorspalte."""
        import ctypes
        try:
            X = ctypes.CDLL("libX11.so.6")
        except OSError:
            self.skipTest("libX11 nicht ladbar")
        X.XOpenDisplay.restype = ctypes.c_void_p
        X.XGetImage.restype = ctypes.c_void_p
        X.XGetImage.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
                                ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_int]
        X.XGetPixel.restype = ctypes.c_ulong
        X.XGetPixel.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
        anzeige = X.XOpenDisplay(None)
        if not anzeige:
            self.skipTest("keine Anzeige")
        X.XCloseDisplay.argtypes = [ctypes.c_void_p]

        def zeile(kennung, breite):
            time.sleep(0.6)  # die Instanz zeichnet in ihrer Ereignisschleife
            bild = X.XGetImage(anzeige, int(kennung, 16), 0, 0, breite, 8, 0xffffffff, 2)
            self.assertTrue(bild, "XGetImage")
            return [X.XGetPixel(bild, x, 6) for x in range(breite)]

        def rot(v):
            return (v >> 16) & 0xff > 0xc0 and (v >> 8) & 0xff < 0x40 and v & 0xff < 0x40

        def blau(v):
            return v & 0xff > 0xc0 and (v >> 16) & 0xff < 0x40 and (v >> 8) & 0xff < 0x40

        T = ".__probeC.t"
        try:
            for padx, erwartet in (("0", [0]), ("1", [0, 1])):
                with self.subTest(cursor_padx=padx):
                    kennung = INSTANZ.frage(
                        f"destroy .__probeC; toplevel .__probeC; wm geometry .__probeC +0+0; "
                        f"wm attributes .__probeC -topmost 1; "
                        f"text {T} -font {{Courier -12}} -width 10 -height 3 -bd 0 "
                        f"-highlightthickness 0 -padx {padx} -pady 0 -insertwidth 2 "
                        f"-insertofftime 0 -insertbackground #ff0000 -insertunfocussed solid "
                        f"-background #ffffff; pack {T}; {T} insert end {{  abc}}; "
                        f"{T} mark set insert 1.0; winfo id {T}")
                    werte = zeile(kennung, 6)
                    spalten = [x for x, v in enumerate(werte) if rot(v)]
                    self.assertEqual(spalten, erwartet, [hex(v) for v in werte])
            for rand, erwartet in (("0", []), ("8", list(range(7, 15)))):
                with self.subTest(randfarbe_lmargin=rand):
                    kennung = INSTANZ.frage(
                        f"destroy .__probeC; toplevel .__probeC; wm geometry .__probeC +0+0; "
                        f"wm attributes .__probeC -topmost 1; "
                        f"text {T} -font {{Courier -12}} -width 10 -height 3 -bd 2 "
                        f"-highlightthickness 1 -padx 4 -pady 0 -insertwidth 2 "
                        f"-background #ffffff; pack {T}; "
                        f"{T} tag configure M -lmargin1 {rand} -lmargin2 {rand} "
                        f"-lmargincolor #0000ff; {T} insert end abc M; winfo id {T}")
                    spalten = [x for x, v in enumerate(zeile(kennung, 16)) if blau(v)]
                    self.assertEqual(spalten, erwartet)
        finally:
            INSTANZ.frage("destroy .__probeC")
            X.XCloseDisplay(anzeige)

    def test_text_checksum(self):
        """Seit 26.12.20-b18. "$text checksum" stuerzte bei jedem Text ab:
        die Schleife lief ueber die letzte Zeile hinaus und dereferenzierte
        einen Nullzeiger. Gegenprobe am alten Stand: die Instanz stirbt."""
        try:
            gut, text = INSTANZ.roh(
                "text .__probeT1; text .__probeT2; "
                ".__probeT1 insert end {Hallo Welt}; .__probeT2 insert end {Hallo Welt}; "
                "set a [.__probeT1 checksum]; set b [.__probeT2 checksum]; "
                ".__probeT2 insert end {!}; set c [.__probeT2 checksum]; "
                "list [expr {$a == $b}] [expr {$a != $c}]")
            self.assertTrue(gut, text)
            self.assertEqual(text, "1 1")
        finally:
            INSTANZ.frage("destroy .__probeT1 .__probeT2")

    def test_tkhtml_stapeltabelle_und_suchcache(self):
        """Seit 26.12.20-b17. (1) Tcl merkt sich bei Tcl_GetIndexFromObjStruct
        die Adresse der Tabelle im Tcl_Obj. Tkhtml legt seine Unterbefehl-
        Tabellen auf den Stack; liegt die von "tag" dort, wo eben die von
        "text" lag, lieferte Tcl den alten Index -- "tag index" fuehrte
        "tag remove" aus, statt abzuweisen (Upstream TreeCtrl: "Brian
        Griffin's crash"). Jetzt TCL_INDEX_TEMP_TABLE. (2) Ein ungueltiger
        Selektor in "search" liess einen Cache-Eintrag mit NULL zurueck; das
        naechste reset stuerzte daran ab. Gegenprobe am alten Stand: (1) rot,
        (2) die Instanz stirbt. Kein "update" im send-Skript: es haengt."""
        INSTANZ.frage("__html_widget .__probeH; .__probeH parse -final {<p>Hallo Welt</p>}; .__probeH bbox")
        try:
            INSTANZ.frage("set ::__probeS [string range xindex 1 end]; "
                          "catch {.__probeH text $::__probeS 0}")
            gut, text = INSTANZ.roh(".__probeH tag $::__probeS sel 0 0 0 0")
            self.assertFalse(gut)
            self.assertIn('bad sub-command "index"', text)
            gut, text = INSTANZ.roh(".__probeH search {p[[[}")
            self.assertFalse(gut)
            self.assertIn("Bad css selector", text)
            INSTANZ.frage(".__probeH reset; .__probeH parse -final {<p>y</p>}; .__probeH bbox")
            self.assertEqual(INSTANZ.frage("llength [.__probeH search p]"), "1")
        finally:
            INSTANZ.frage("unset -nocomplain ::__probeS; destroy .__probeH")

    def test_silbentrennung_der_hilfe(self):
        """Bis 26.12.20-b14 fehlte $share/hyphen im AppImage, und
        HyphenationTree::table_index liess bei Kleinbuchstaben die Kinder
        unter 64 (den Punkt) aus -- "ge-s-etzt", "Sch-lues-sel". Gegenprobe
        am alten Stand: keine Trennung, mit Mustern falsche."""
        # Woerter, die NICHT im Woerterbuch stehen -- sonst verdeckt es den
        # Fehler (zwei Entwuerfe blieben am alten Stand gruen: er trifft nur
        # Wege, auf denen ein Wortende-Muster spaeter in einen Knoten kam).
        # Erwartung = Python-Nachbildung des Liang-Algorithmus mit
        # pattern/de.dat (hyph-utf8, seit 26.12.20-b15); am alten Stand
        # "Be-deut-ung", "Deut-sch", "Ch-an-cen", "Be-i-de".
        de = INSTANZ.frage("::html::hyphenate de {<p>Bedeutung Deutsch Chancen Beide "
                           "Erinnerung</p>}")
        self.assertEqual(de.replace("&shy;", "-"),
                         "<p>Be-deu-tung Deutsch Chan-cen Bei-de Er-in-ne-rung</p>")
        en = INSTANZ.frage("::html::hyphenate en {<p>tournament</p>}")
        self.assertEqual(en.replace("&shy;", "-"), "<p>tour-na-ment</p>")

    def test_umschalten_aendert_die_texte_wirklich(self):
        """Hin und zurueck: beide Richtungen muessen ankommen.

        Der Rueckweg ist der heikle: mc::selectLang setzt nur, was in
        der Datei steht, und stellt die eingebauten Vorgaben nie wieder
        her. Fehlt ein Schluessel in english.tcl, bleibt der Text beim
        Zurueckschalten in der alten Sprache stehen -- 26.10.28 traf
        das 18 Texte (siehe TestEnglischAlsRueckfall in
        test_sprachen.py). Die Erwartung kommt aus den Dateien, nicht
        aus der Erinnerung.
        """
        probe = "::playerdict::mc::WebSource"
        soll = {}

        for _, kuerzel, kodierung, datei in sprachen():
            for _, schluessel, rest in sprachzeilen(
                    os.path.join("tcl/lang", datei), python_kodierung(kodierung)):
                if schluessel == probe:
                    soll[kuerzel] = rest.strip().strip('"')

        self.assertIn("en", soll, "english.tcl fuehrt %s nicht" % probe)
        self.assertIn("de", soll, "deutsch.tcl fuehrt %s nicht" % probe)
        self.assertNotEqual(soll["en"], soll["de"])

        try:
            INSTANZ.frage("::mc::setLang en")
            englisch = INSTANZ.frage("set " + probe)
            INSTANZ.frage("::mc::setLang de")
            deutsch = INSTANZ.frage("set " + probe)
            INSTANZ.frage("::mc::setLang en")
            zurueck = INSTANZ.frage("set " + probe)
        finally:
            INSTANZ.frage("::mc::setLang en")

        self.assertEqual(englisch, soll["en"])
        self.assertEqual(deutsch, soll["de"])
        self.assertEqual(zurueck, soll["en"],
                         "der Text bleibt beim Zurueckschalten deutsch")

    def test_dokumentierte_widgetpfade_stimmen(self):
        # Diese Pfade stehen in CLAUDE.md; ein Umbau soll sie nicht
        # stillschweigend entwerten.
        for pfadname, klasse in (
                (".application.nb.database.contents.games.twm.games.table.top.table.t",
                 "TreeCtrl"),):
            self.assertEqual(INSTANZ.frage(f"winfo exists {pfadname}"), "1", pfadname)
            self.assertEqual(INSTANZ.frage(f"winfo class {pfadname}"), klasse, pfadname)

        for tab in ("database", "board", "information"):
            self.assertEqual(
                INSTANZ.frage(f"winfo exists .application.nb.{tab}"), "1", tab)

    def test_elo_spalten_bleiben_ziehbar(self):
        # Rueckfall-Probe zu 26.09.18-b5: aus (0, 0) wurde faelschlich
        # "feste Breite" gelesen, womit sich beide Elo-Spalten, Titel,
        # IDN und Stellung nicht mehr ziehen liessen. Nur zur Laufzeit
        # messbar.
        ziehbar = ("whiteRating1", "blackRating1", "whiteTitle", "idn", "position")

        for spalte in ziehbar:
            self.assertEqual(
                INSTANZ.frage(
                    "set t .application.nb.database.contents.games.twm.games"
                    ".table.top.table.t\n"
                    f"$t column cget {spalte} -resize"),
                "1", f"Spalte {spalte} ist eingefroren")

        # Gegenprobe: eine echte Festbreite bleibt fest (min == max == 5).
        self.assertEqual(
            INSTANZ.frage(
                "set t .application.nb.database.contents.games.twm.games"
                ".table.top.table.t\n"
                "$t column cget result -resize"),
            "0", "die feste Spalte result ist unerwartet ziehbar")

    def test_nachtmodus_loest_die_farben_auf(self):
        # ::colors::lookup gibt Unbekanntes unveraendert zurueck. Fuer
        # den Nachtmodus muessen die X11-Namen eingetragen sein, sonst
        # bleibt dunkelblauer Text auf dunklem Grund unsichtbar.
        antwort = INSTANZ.frage(
            "set vorher $::colors::Scheme\n"
            "set ::colors::Scheme night\n"
            # Zeilenweise, nicht als Tcl-Liste: ein Wert, der mit '#'
            # beginnt, wird dort geklammert ({#6fa8dc}), und eine
            # Zerlegung nach Leerzeichen liest ihn falsch.
            "set ergebnis [join [list [::colors::lookup darkblue]"
            " [::colors::lookup blue]] \\n]\n"
            "set ::colors::Scheme $vorher\n"
            "set ergebnis")

        dunkelblau, blau = antwort.split("\n")

        self.assertTrue(dunkelblau.startswith("#"), antwort)
        self.assertTrue(blau.startswith("#"), antwort)
        self.assertNotEqual(dunkelblau, "darkblue")

    def test_scv_archiv_fuehrt_si5_nicht(self):
        # Rueckfall-Probe zu 26.10.26-b1: das SCV-Archiv ist ein
        # Scidb-Format und darf SI5 nicht aufnehmen.
        self.assertEqual(INSTANZ.frage("::menu::archive::GetCount /x/y.si5"), "0")
        self.assertNotEqual(INSTANZ.frage("::menu::archive::GetCount /x/y.si4"), "0")
        self.assertIn(
            '.si5',
            INSTANZ.frage("info body ::menu::dbCreateArchive"),
            "der Riegel gegen SI5 fehlt in dbCreateArchive")

    def test_die_startseite_zeigt_den_tipp_des_tages(self):
        """Seit 26.12.05-b3 steht der Tipp unter den Texten der Startseite
        statt in einem Fenster beim Start; "Naechster Tipp" schaltet weiter."""
        self.assertIn("<div class='body'>", INSTANZ.frage("::tips::startPageTip"))
        INSTANZ.frage(".application.nb select .application.nb.information; "
                      "::application::information::update; update")
        text = INSTANZ.frage(
            "[$::application::information::Priv(html) drawable] text text")
        self.assertIn(INSTANZ.frage("set ::tips::mc::TipOfTheDay"), text)
        self.assertIn(INSTANZ.frage("set ::tips::mc::NextTip"), text)

        vorher = INSTANZ.frage("set ::tips::Priv(startpage)")
        INSTANZ.frage("::tips::startPageTip 1")
        self.assertNotEqual(vorher, INSTANZ.frage("set ::tips::Priv(startpage)"))
        # Seit 26.12.05-b16 gibt es das Fenster nicht mehr.
        self.assertEqual(INSTANZ.frage("info commands ::tips::open"), "")

    def test_menuedialoge_sind_reiter(self):
        """Seit 26.12.05-b4 gehen nichtmodale Menuedialoge als schliessbarer
        Reiter im Hauptfenster auf (::application::embedDialog). Erneutes
        Oeffnen waehlt den Reiter, statt einen zweiten anzulegen; Schliessen
        entfernt ihn und kehrt zum vorigen Reiter zurueck."""
        nb = ".application.nb"
        INSTANZ.frage(f"{nb} select {nb}.board; update")
        vorher = INSTANZ.frage(f"llength [{nb} tabs]")
        for oeffnen, dlg in (
                ("::info::openDialog .application", ".application.infoDialog"),
                ("::playerdict::open .application", ".application.playerDict"),
                # seit 26.12.06-b2; das Brett-Kontextmenue uebergibt den
                # Brettpfad, der Dialog landet trotzdem unter .application
                ("::board::options::openConfigDialog .application.nb.board"
                 " ::application::board::Redraw", ".application.boardConfigDialog"),
                # seit 26.12.06-b3; aus "Motor auswaehlen" bleibt sie modal
                ("::engine::openAdmininstration .application", ".application.adminEngines"),
                # seit 26.12.06-b8
                ("::help::open .application", ".application.help"),
                # seit 26.12.06-b11; aus dem Speichern-Dialog bleibt er modal
                ("::menu::setupPgnOptions .application", ".application.pgnOptions")):
            with self.subTest(dlg=dlg):
                INSTANZ.frage(f"{oeffnen}; update")
                self.assertEqual(INSTANZ.frage(f"{nb} select"), dlg)
                self.assertEqual(INSTANZ.frage(f"winfo toplevel {dlg}"), ".application",
                                 "der Dialog ist ein Reiter, kein eigenes Fenster")
                self.assertEqual(INSTANZ.frage(f"{nb} tab {dlg} -image"),
                                 INSTANZ.frage("set ::icon::16x16::close"))
                INSTANZ.frage(f"{nb} select {nb}.board; {oeffnen}; update")
                self.assertEqual(INSTANZ.frage(f"{nb} select"), dlg)
                self.assertEqual(INSTANZ.frage(f"llength [{nb} tabs]"), str(int(vorher) + 1))
                INSTANZ.frage(f"::application::closeDialog {dlg}; update; after 20; update")
                self.assertEqual(INSTANZ.frage(f"winfo exists {dlg}"), "0")
                self.assertEqual(INSTANZ.frage(f"llength [{nb} tabs]"), vorher)
                self.assertEqual(INSTANZ.frage(f"{nb} select"), f"{nb}.board")

    def test_speicherdialog_warnt_bei_laendercode(self):
        """Seit 26.12.06-b19 warnt der Speicherdialog bei einem Laendercode in
        nicht ueblicher Form (DEU statt GER). Dabei behoben: die Warnung zur
        Zeitkontrolle zeigte woertlich "InvalidTimeControl" (fehlendes $mc::)."""
        INSTANZ.frage("""
            catch {destroy .probeSave}
            toplevel .probeSave
            namespace eval ::.probeSave { variable Priv }
            array unset ::dialog::save::Lookup
            set ::dialog::save::Lookup(WhiteTeamCountry) DEU
            set ::dialog::save::Lookup(BlackTeamCountry) GER
            set ::dialog::save::Lookup(TimeControl) abc
            rename ::dialog::warning ::dialog::__warning_probe
            set ::__probeWarn {}
            proc ::dialog::warning {args} { lappend ::__probeWarn [dict get $args -message]; return ok }""")
        try:
            self.assertEqual(INSTANZ.frage("::dialog::save::CheckFields .probeSave Probe {}"), "1")
            meldungen = INSTANZ.frage("join $::__probeWarn \x01").split("\x01")
        finally:
            INSTANZ.frage("rename ::dialog::warning {}; "
                          "rename ::dialog::__warning_probe ::dialog::warning; "
                          "array unset ::dialog::save::Lookup; destroy .probeSave")
        self.assertEqual(len(meldungen), 2, meldungen)
        laender = [m for m in meldungen if "DEU" in m]
        self.assertEqual(len(laender), 1, meldungen)
        self.assertIn("GER", laender[0])
        self.assertFalse(any("InvalidTimeControl" in m for m in meldungen), meldungen)
        self.assertTrue(any("abc" in m for m in meldungen), meldungen)

    def test_partie_aus_geschlossener_datenbank(self):
        """Seit 26.12.06-b17 lehnt ::game::new eine Datenbank ab, die nicht
        offen ist (-1), statt in "::scidc::db::get codec" in eine Zusicherung
        zu laufen."""
        self.assertEqual(INSTANZ.frage(
            "::game::new .application -base /gibt/es/nicht.sci -variant Normal -number 0"), "-1")

    def test_hoechstgroesse_des_hauptfensters(self):
        """Seit 26.12.06-b24 setzt ::application::twm::geometry fuer eine
        fehlende Hoechsthoehe die Bildschirmhoehe ein. Vorher landete sie in
        der Hoechstbreite: nach einem Layout mit Hoechstbreite blieb das
        Hauptfenster auf Bildschirmhoehe breit (hier 1080 statt 3840 px)."""
        alt = INSTANZ.frage("list [wm geometry .application] [wm maxsize .application] "
                            "$::application::Vars(need:maxsize)")
        try:
            INSTANZ.frage("::application::twm::geometry {800 500 0 0 900 0}; update")
            breite, hoehe = map(int, INSTANZ.frage("wm maxsize .application").split())
            self.assertEqual(hoehe, int(INSTANZ.frage("winfo screenheight .application")))
            self.assertLess(breite, 1000)
            INSTANZ.frage("::application::twm::geometry {800 500 0 0 0 0}; update")
            self.assertEqual(INSTANZ.frage("wm maxsize .application"),
                             INSTANZ.frage("list [winfo screenwidth .application] "
                                           "[winfo screenheight .application]"))
        finally:
            INSTANZ.frage("lassign {%s} g m n; wm maxsize .application {*}$m; "
                          "wm geometry .application $g; "
                          "set ::application::Vars(need:maxsize) $n; update" % alt)

    def test_schriftgroesse_mit_umschalt_tasten(self):
        """Seit 26.12.06-b23 aendert Strg+Umschalt+Minus/Plus die Schrift auch
        auf der Haupttastatur: mit Umschalt liefern die Tasten "underscore"
        bzw. (deutsch) "asterisk", gebunden waren nur minus/plus. Der Test
        nennt die Keysyms, weil Tastencodes von der Belegung abhaengen."""
        INSTANZ.frage("rename ::font::changeFontSize ::font::__changeFontSize_probe; "
                      "set ::__probeFont {}; "
                      "proc ::font::changeFontSize {d} { lappend ::__probeFont $d }; "
                      "focus -force .application; update")
        try:
            for keysym in ("asterisk", "underscore", "plus", "minus"):
                INSTANZ.frage(f"event generate .application <KeyPress> -keysym {keysym} "
                              "-state 5 -when now; update")
            self.assertEqual(INSTANZ.frage("set ::__probeFont"), "+1 -1 +1 -1")
        finally:
            INSTANZ.frage("rename ::font::changeFontSize {}; "
                          "rename ::font::__changeFontSize_probe ::font::changeFontSize")

    def test_tastenleiste_hover_hintergrund(self):
        """Seit 26.12.06-b22 faerbt die Tastenleiste (Datums-, Ergebnis-,
        Geschlechtsfeld) eine Taste beim Ueberfahren ein. Die Regel ":hover"
        verlor vorher gegen die spezifischere "kbd.key"."""
        INSTANZ.frage("""
            catch {destroy .application.probeKb}
            set ::probeTip Probe
            keybar .application.probeKb {T ::probeTip}
            place .application.probeKb -x 10 -y 10
            update""")
        try:
            n = "[lindex [.application.probeKb search kbd] 0]"
            normal = INSTANZ.frage("::colors::lookupTheme keybar,background")
            hover = INSTANZ.frage("::colors::lookupTheme keybar,hover")
            self.assertNotEqual(normal, hover)
            self.assertEqual(INSTANZ.frage(f"{n} property background-color"), normal)
            INSTANZ.frage(f"::keybar::MouseEnter .application.probeKb {n}; update")
            self.assertEqual(INSTANZ.frage(f"{n} property background-color"), hover)
            INSTANZ.frage(f"::keybar::MouseLeave .application.probeKb {n}; update")
            self.assertEqual(INSTANZ.frage(f"{n} property background-color"), normal)
        finally:
            INSTANZ.frage("destroy .application.probeKb; unset -nocomplain ::probeTip; update")

    def test_notbremse_alt_f11_loest_den_grab(self):
        """Seit 26.12.06-b21 loest Alt-F11 einen haengenden Grab auch dann,
        wenn der Fokus im modalen Dialog liegt -- der Normalfall. Vorher hing
        die Bindung an .application und griff dort nie."""
        INSTANZ.frage("""
            catch {destroy .application.probeGrab}
            toplevel .application.probeGrab
            ttk::entry .application.probeGrab.e
            pack .application.probeGrab.e
            update
            focus -force .application.probeGrab.e
            ttk::globalGrab .application.probeGrab
            update""")
        try:
            self.assertEqual(INSTANZ.frage("grab current"), ".application.probeGrab")
            INSTANZ.frage("event generate .application.probeGrab.e <Alt-F11> -when now; update")
            self.assertEqual(INSTANZ.frage("grab current"), "")
        finally:
            INSTANZ.frage("catch {grab release .application.probeGrab}; "
                          "destroy .application.probeGrab; update")

    def test_hash_groessen_der_engine_auswahl(self):
        """Seit 26.12.06-b20: die graue Zusatzzeile der Hash-Auswahl ist die
        naechste Stufe ueber dem verfuegbaren Speicher und erscheint nur, wenn
        der Speicher begrenzt und die Engine sie annimmt. Vorher kam sie immer
        (Bytes gegen MB verglichen), auch ueber dem Hoechstwert der Engine."""
        mb = 1048576

        def groessen(hash_size, avail):
            antwort = INSTANZ.frage("::engine::HashSizes {%s} %d" % (hash_size, avail))
            return [tuple(int(x) for x in p.split()) for p in
                    INSTANZ.frage("join [::engine::HashSizes {%s} %d] |"
                                  % (hash_size, avail)).split("|")] if antwort else []

        # Speicher begrenzt: 3000 MB -> bis 2048, grau 3072
        g = groessen("1 33554432", 3000 * mb)
        self.assertEqual(g[0], (16, 0))
        self.assertEqual(g[-2:], [(2048, 0), (3072, 1)])
        # Engine begrenzt: hoechstens 1024, keine graue Zeile darueber
        g = groessen("1 1024", 22000 * mb)
        self.assertEqual(g[-1], (1024, 0))
        # Engine ohne Grenze: Speicher begrenzt
        g = groessen("", 22000 * mb)
        self.assertEqual(g[-2:], [(16384, 0), (24576, 1)])
        # Speicher unbekannt: bis 2048, ohne graue Zeile
        g = groessen("", -1)
        self.assertEqual(g[-1], (2048, 0))
        self.assertFalse(any(grau for _, grau in g))

    def test_verfuegbarer_speicher_aus_memavailable(self):
        """Seit 26.12.06-b15 liest ::scidc::misc::memAvail unter Linux den
        Eintrag MemAvailable des Kerns; vorher eine Summe aus MemFree, Cached
        und Buffers. Die Werte schwanken, verglichen wird auf 5 %."""
        try:
            with open("/proc/meminfo") as f:
                werte = dict(z.split(":", 1) for z in f)
        except OSError:
            self.skipTest("kein /proc/meminfo")
        if "MemAvailable" not in werte:
            self.skipTest("Kern ohne MemAvailable")
        kern = int(werte["MemAvailable"].split()[0]) * 1024
        alt = sum(int(werte[k].split()[0]) * 1024 for k in ("MemFree", "Cached", "Buffers"))
        avail = int(INSTANZ.frage("::scidc::misc::memAvail"))
        self.assertLess(abs(avail - kern), kern // 20, (avail, kern))
        if abs(alt - kern) > kern // 10:
            self.assertGreater(abs(avail - alt), kern // 20, "noch die alte Summe")

    def test_alte_optionen_der_variantenliste_lesbar(self):
        """Seit 26.12.06-b27 ist app-variation.tcl entfernt (toter Code, nie
        gebaut). Aeltere options.dat setzen noch ::application::vars::Options;
        ohne den Namensraum bricht options::sourceFile beim Start ab, und mit
        ihm alle folgenden Einstellungen."""
        datei = os.path.join(INSTANZ.heim, "alte-optionen.dat")
        with open(datei, "w", encoding="utf-8") as f:
            f.write("array set ::application::vars::Options {\n"
                    "  -background variation,background\n}\n"
                    "set ::__probeNachVars 1\n")
        try:
            INSTANZ.frage("::load::source {%s} -encoding utf-8 -throw 1" % datei)
            self.assertEqual(INSTANZ.frage("set ::__probeNachVars"), "1")
            # nur der Namensraum, keine Prozeduren des alten Fensters
            self.assertEqual(INSTANZ.frage("info procs ::application::vars::*"), "")
        finally:
            INSTANZ.frage("unset -nocomplain ::__probeNachVars ::application::vars::Options")

    def test_sprung_zur_partienummer_meldet_fehler(self):
        """Seit 26.12.06-b14 meldet das Feld "Partiennummer" der Partienliste
        eine fehlende Partie und eine Eingabe, die keine Zahl ist; vorher
        geschah dort nichts (zwei TODO-Marken). Leere Eingabe bleibt still."""
        tb = ".application.nb.database.contents.games.twm.games.table"
        INSTANZ.frage(".application.nb select .application.nb.database; update")
        INSTANZ.frage("rename ::dialog::error ::dialog::__error_probe; "
                      "set ::__probeError {}; "
                      "proc ::dialog::error {args} { "
                      "lappend ::__probeError [dict get $args -message] }")
        try:
            n = int(INSTANZ.frage(
                f"set v [set ::application::database::games::{tb}::Vars(variant)]; "
                f"set b [set ::application::database::games::{tb}::Vars(basename)]; "
                "::scidc::db::count games $b $v"))
            for eingabe in (str(n + 7), "abc", ""):
                INSTANZ.frage(f"::application::database::games::Goto {tb} {{{eingabe}}}")
            meldungen = INSTANZ.frage("join $::__probeError |").split("|")
            self.assertEqual(len(meldungen), 2, meldungen)
            self.assertEqual(meldungen[0], INSTANZ.frage(
                f"format $::application::database::games::mc::NoSuchGameNumber {n + 7}"))
            self.assertEqual(meldungen[1], INSTANZ.frage(
                "set ::application::database::games::mc::NumberExpected"))
        finally:
            INSTANZ.frage("rename ::dialog::error {}; "
                          "rename ::dialog::__error_probe ::dialog::error")

    def test_brettkonfiguration_folgt_der_fenstergroesse(self):
        """Seit 26.12.06-b13 fuellt die Vorschau der Brettkonfiguration die
        Hoehe des Reiters, und die Feldgroesse folgt der Fenstergroesse. Die
        alte Groesse wird dabei freigegeben, statt liegen zu bleiben."""
        dlg = ".application.boardConfigDialog"
        canv = f"{dlg}.top.preview.board"
        geo = INSTANZ.frage("wm geometry .application")
        zoom = INSTANZ.frage("wm attributes .application -zoomed")
        with open(INSTANZ.protokoll, "rb") as f:
            protokoll_vorher = len(f.read())

        def feld():
            # DelayConfigureBoard wartet 100 ms, dann werden Figuren gerechnet
            INSTANZ.frage("update; after 400; update")
            return int(INSTANZ.frage("set ::board::options::Options(squareSize)"))

        try:
            INSTANZ.frage("wm attributes .application -zoomed 0; "
                          "wm geometry .application 1100x620; update")
            INSTANZ.frage("::board::options::openConfigDialog .application"
                          " ::application::board::Redraw; update")
            klein = feld()
            hoehe = int(INSTANZ.frage(f"winfo height {canv}"))
            reiter = int(INSTANZ.frage(f"winfo height {dlg}"))
            self.assertGreater(hoehe, reiter * 2 // 3,
                               "die Vorschau fuellt die Hoehe des Reiters")
            self.assertGreaterEqual(klein, (hoehe - 60) // 4 - 30,
                                    "das Brett nutzt die Hoehe der Vorschau")

            INSTANZ.frage("wm geometry .application 1500x900; update")
            gross = feld()
            self.assertGreater(gross, klein, "das Brett waechst mit dem Fenster")
            groessen = INSTANZ.frage("dict keys $::board::BoardSizeDict").split()
            self.assertIn(str(gross), groessen)
            self.assertNotIn(str(klein), groessen, "die alte Groesse ist freigegeben")

            INSTANZ.frage("wm geometry .application 1100x620; update")
            self.assertEqual(feld(), klein, "und schrumpft wieder")
        finally:
            INSTANZ.frage(f"catch {{::application::closeDialog {dlg}}}; update")
            INSTANZ.frage(f"wm geometry .application {geo}; "
                          f"wm attributes .application -zoomed {zoom}; update")
        groessen = INSTANZ.frage("dict keys $::board::BoardSizeDict").split()
        self.assertNotIn(str(klein), groessen, "Schliessen gibt die Groesse frei")
        # DrawBoard zeichnet die Figuren 50 ms spaeter; das darf keine schon
        # freigegebene Groesse treffen (sonst bgerror, dessen Dialog die
        # Instanz anhaelt)
        INSTANZ.frage("after 150; update")
        with open(INSTANZ.protokoll, "rb") as f:
            neu = f.read()[protokoll_vorher:].decode("utf-8", "replace")
        self.assertNotIn("photo_Piece", neu)

    def test_ueber_fuellt_den_reiter(self):
        """Seit 26.12.06-b4 waechst der Ueber-Dialog mit dem Reiter, statt
        mit 580x400 klein in der Mitte zu stehen."""
        dlg = ".application.infoDialog"
        INSTANZ.frage("::info::openDialog .application; update")
        try:
            gross = INSTANZ.frage(f"list [winfo width {dlg}] [winfo height {dlg}]").split()
            nb = INSTANZ.frage(f"list [winfo width {dlg}.top.nb] [winfo height {dlg}.top.nb]").split()
            self.assertGreater(int(gross[0]), 800, "Reiter unerwartet schmal")
            self.assertGreaterEqual(int(nb[0]), int(gross[0]) - 40, f"Breite {nb} in {gross}")
            # unten stehen die Knoepfe des Dialogs
            self.assertGreaterEqual(int(nb[1]), int(gross[1]) - 120, f"Hoehe {nb} in {gross}")
        finally:
            INSTANZ.frage(f"::application::closeDialog {dlg}; update; after 20; update")

    def test_hilfe_als_reiter(self):
        """Seit 26.12.06-b8 ist die Hilfe ein Reiter, wenn sie aus dem
        Hauptfenster kommt. Ihre Tastenbindungen haengen an $dlg; ein Reiter
        ist kein toplevel mehr, darum muessen die Kinder $dlg in ihren
        bindtags fuehren -- sonst blaettert Alt+Links nicht mehr zurueck.
        Aus einem eigenen Dialogfenster heraus bleibt sie ein Fenster."""
        dlg = ".application.help"
        INSTANZ.frage("::help::open .application Whats-New; update")
        try:
            self.assertEqual(INSTANZ.frage(".application.nb select"), dlg)
            html = INSTANZ.frage("set ::help::Priv(html)")
            self.assertIn(dlg, INSTANZ.frage(f"bindtags {html}").split())
            INSTANZ.frage("::help::open .application Welcome; update")
            self.assertEqual(INSTANZ.frage("file tail $::help::Priv(current:file)"), "Welcome.html")
            # Tk leitet Tasten an das Fokusfenster um; wie ein Klick in die Seite
            INSTANZ.frage(f"focus -force {html}; update; event generate {html} <Alt-Left>; update")
            self.assertEqual(INSTANZ.frage("file tail $::help::Priv(current:file)"), "Whats-New.html",
                             "Alt+Links erreicht die Hilfe im Reiter nicht")
        finally:
            INSTANZ.frage(f"::application::closeDialog {dlg}; update; after 20; update")
        self.assertEqual(INSTANZ.frage(f"winfo exists {dlg}"), "0")
        INSTANZ.frage("toplevel .probeDlg; update; ::help::open .application Welcome -parent .probeDlg; update")
        try:
            self.assertEqual(INSTANZ.frage("winfo toplevel .help"), ".help")
            self.assertEqual(INSTANZ.frage(f"winfo exists {dlg}"), "0")
        finally:
            INSTANZ.frage("::help::Destroy; destroy .probeDlg; update")

    def test_strg_a_waehlt_alles_aus(self):
        """Seit 26.12.07-b6 waehlt Strg+A in Eingabe-, Text- und
        Kombinationsfeldern alles aus (mit und ohne Umschalt). Vorher lag es
        nach Tk-Vorgabe auf <<LineStart>>/<<SelectLineStart>> und sprang an
        den Zeilenanfang; Pos1 tut das weiterhin."""
        w = ".application.probeStrgA"
        INSTANZ.frage("toplevel %s; entry %s.e; ttk::entry %s.t; text %s.x -height 2; "
                      "ttk::combobox %s.c; pack %s.e %s.t %s.x %s.c; "
                      "foreach f {e t c} { %s.$f insert 0 {abc def} }; "
                      "%s.x insert end {abc def}; update" % ((w,) * 11))
        try:
            def auswahl(feld):
                if feld == "x":
                    return INSTANZ.frage("%s.x get sel.first sel.last" % w)
                return INSTANZ.frage(
                    "apply {{f} { if {![$f selection present]} { return {} }; "
                    "string range [$f get] [$f index sel.first] [expr {[$f index sel.last] - 1}] }} "
                    "%s.%s" % (w, feld))
            for feld in ("e", "t", "x", "c"):
                for taste in ("<Control-a>", "<Control-A>"):
                    INSTANZ.frage("focus -force %s.%s; update; "
                                  "%s.%s icursor end; " % (w, feld, w, feld)
                                  if feld != "x" else
                                  "focus -force %s.x; update; %s.x mark set insert end; " % (w, w))
                    INSTANZ.frage("catch {%s.%s selection clear}; catch {%s.%s tag remove sel 1.0 end}; "
                                  "event generate %s.%s %s; update" % (w, feld, w, feld, w, feld, taste))
                    self.assertEqual(auswahl(feld).strip(), "abc def", (feld, taste))
            # Pos1 springt weiter an den Zeilenanfang
            INSTANZ.frage("focus -force %s.e; update; %s.e selection clear; %s.e icursor end; "
                          "event generate %s.e <Home>; update" % (w, w, w, w))
            self.assertEqual(INSTANZ.frage("%s.e index insert" % w), "0")
        finally:
            INSTANZ.frage("destroy %s" % w)

    def test_html_mausrad(self):
        """Seit 26.12.06-b9 scrollt jede HTML-Ansicht mit dem Mausrad. Tk 9
        meldet das Rad unter X11 als <MouseWheel>; html.tcl band dort nur
        Knopf 4/5, die fuer das Rad nicht mehr ankommen -- gemeldet an
        "Ueber Scidc" -> Beteiligte, betroffen war auch die Hilfe."""
        dlg = ".application.infoDialog"
        INSTANZ.frage("::info::openDialog .application; update")
        try:
            h = INSTANZ.frage(f"""
                set nb {dlg}.top.nb
                $nb select 1; update
                return [lindex [$nb tabs] 1].t.sub.html""")
            self.assertEqual(INSTANZ.frage(f"winfo class {h}.document"), "Html")
            vorher = INSTANZ.frage(f"lindex [{h} yview] 0")
            INSTANZ.frage(f"event generate {h}.document <MouseWheel> -delta -120 -x 50 -y 50; update")
            nachher = INSTANZ.frage(f"lindex [{h} yview] 0")
            self.assertGreater(float(nachher), float(vorher), "Rad nach unten scrollt nicht")
            INSTANZ.frage(f"event generate {h}.document <MouseWheel> -delta 120 -x 50 -y 50; update")
            self.assertEqual(INSTANZ.frage(f"lindex [{h} yview] 0"), vorher, "Rad nach oben scrollt nicht")
        finally:
            INSTANZ.frage(f"::application::closeDialog {dlg}; update; after 20; update")

    def test_protokoll_als_reiter(self):
        """Seit 26.12.06-b10 ist das Protokoll ein Reiter. Anders als die
        anderen wird es beim Schliessen nur ausgehaengt
        (::application::releaseDialog), damit sein Inhalt bleibt; ein Fehler
        holt den Reiter wieder nach vorn. Ohne -setgrid, sonst rastete der
        Text das Hauptfenster auf Zeichenzellen."""
        nb = ".application.nb"
        log = ".application.log"
        INSTANZ.frage(f"{nb} select {nb}.board; ::log::info Probe-eins; ::log::show -force; update")
        try:
            self.assertEqual(INSTANZ.frage(f"{nb} select"), log)
            self.assertEqual(INSTANZ.frage(f"winfo toplevel {log}"), ".application")
            self.assertEqual(INSTANZ.frage("wm grid .application"), "")
            INSTANZ.frage(f"::application::closeDialog {log}; update")
            self.assertEqual(INSTANZ.frage(f"winfo exists {log}"), "1", "Schliessen darf nicht zerstoeren")
            self.assertEqual(INSTANZ.frage(f"expr {{\"{log}\" in [{nb} tabs]}}"), "0")
            self.assertEqual(INSTANZ.frage(f"{nb} select"), f"{nb}.board")
            INSTANZ.frage("::log::error Probe-zwei; update; after 20; update")
            self.assertEqual(INSTANZ.frage(f"{nb} select"), log, "ein Fehler holt den Reiter nicht nach vorn")
            text = INSTANZ.frage(f"{log}.top.text get 1.0 end")
            self.assertIn("Probe-eins", text)
            self.assertIn("Probe-zwei", text)
        finally:
            INSTANZ.frage(f"::application::closeDialog {log}; update")

    def test_reiter_merken(self):
        """Seit 26.12.06-b12 merkt sich Scidc die offenen Dialog-Reiter
        (WriteTabOptions beim Schreiben der Optionen) und oeffnet sie beim
        Start wieder (RestoreTabs aus Startup2). Abschaltbar ueber
        TabOptions(remember) -- dann wird nichts geschrieben und nichts
        geoeffnet. Der Neustart selbst ist von Hand nachgemessen; hier die
        beiden Haelften in einer Instanz."""
        nb = ".application.nb"
        schreiben = """
            set f [file tempfile pfad]
            ::application::WriteTabOptions $f
            close $f
            set f [open $pfad]; set inhalt [read $f]; close $f
            file delete $pfad
            return $inhalt"""
        INSTANZ.frage(f"{nb} select {nb}.board; ::help::open .application Whats-New; ::log::show -force; update")
        try:
            inhalt = INSTANZ.frage(schreiben)
            self.assertIn("{.application.help Whats-New}", inhalt)
            self.assertIn("{.application.log {}}", inhalt)
            self.assertIn("selected {.application.log}", inhalt)
            INSTANZ.frage("::application::closeDialog .application.help; ::application::closeDialog .application.log; update")
            INSTANZ.frage(f"{nb} select {nb}.information; update")
            vorn = INSTANZ.frage("::application::RestoreTabs")
            self.assertEqual(vorn, ".application.log")
            tabs = INSTANZ.frage(f"{nb} tabs").split()
            self.assertIn(".application.help", tabs)
            self.assertIn(".application.log", tabs)
            self.assertEqual(INSTANZ.frage("file tail $::help::Priv(current:file)"), "Whats-New.html")
            self.assertEqual(INSTANZ.frage("set ::application::Vars(dialog:previous:.application.help)"),
                             f"{nb}.information", "Schliessen soll zum Startreiter fuehren")

            INSTANZ.frage("set ::application::TabOptions(remember) 0")
            self.assertIn("tabs     {}", INSTANZ.frage(schreiben))
            INSTANZ.frage("::application::closeDialog .application.help; ::application::closeDialog .application.log; update")
            self.assertEqual(INSTANZ.frage("::application::RestoreTabs"), "")
            self.assertNotIn(".application.help", INSTANZ.frage(f"{nb} tabs").split())
        finally:
            INSTANZ.frage("""set ::application::TabOptions(remember) 1
                set ::application::TabOptions(tabs) {}
                set ::application::TabOptions(selected) {}
                catch {::application::closeDialog .application.help}
                catch {::application::closeDialog .application.log}
                update""")

    def test_brettkonfiguration_im_hauptmenue(self):
        """Seit 26.12.06-b2 steht die Brettkonfiguration auch im Hauptmenue
        unter Einstellungen; der Eintrag oeffnet den Reiter."""
        m = INSTANZ.frage("""
            set btn $::application::Vars(menu:main)
            ::application::BuildSettingsMenu $btn
            set m $btn.entries.mSetup
            set i -1
            for {set k 0} {$k <= [$m index end]} {incr k} {
                if {[$m type $k] eq "command" && [string match "*$::board::options::mc::BoardSetup*" [$m entrycget $k -label]]} { set i $k }
            }
            list $m $i""").split()
        self.assertNotEqual(m[1], "-1", "kein Eintrag Brettkonfiguration im Hauptmenue")
        dlg = ".application.boardConfigDialog"
        INSTANZ.frage(f"{m[0]} invoke {m[1]}; update")
        try:
            self.assertEqual(INSTANZ.frage(".application.nb select"), dlg)
        finally:
            INSTANZ.frage(f"::application::closeDialog {dlg}; update; after 20; update")
        self.assertEqual(INSTANZ.frage("::board::options::isOpen"), "0")

    def test_die_bruecke_antwortet(self):
        # Stichproben in die C++-Bruecke: sie ist kein Auto-Binding,
        # jeder Befehl ist von Hand registriert.
        self.assertNotEqual(INSTANZ.frage("::scidc::misc::julianDay"), "")
        self.assertEqual(INSTANZ.frage("llength [info commands ::scidc::db::*]") != "0",
                         True)
        self.assertEqual(INSTANZ.frage("::scidc::misc::suffixes x.si5"), "si5 sg5 sn5")


class TestEditorOhnePartie(unittest.TestCase):
    """Partietext-Einstellungen aus dem Kontextmenü des Editors, wenn dort
    keine Partie steht. Bis 26.12.08-b1 endete das Schließen des Dialogs
    mit 'can't read "Vars(successor:-1)"' (ConfigureEditor sprang danach
    zu einem Zug der nicht vorhandenen Partie)."""

    FENSTER = ".application.pgnSetup"

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        if INSTANZ.frage("set ::application::pgn::Vars(position)") != "-1":
            raise unittest.SkipTest("im Editor steht eine Partie")

    def test_einstellungen_ohne_partie_schliessen_ohne_fehler(self):
        INSTANZ.frage("after 0 ::application::pgn::ConfigureEditor")
        for _ in range(50):
            if INSTANZ.frage("winfo exists %s" % self.FENSTER) == "1":
                break
            time.sleep(0.1)
        else:
            self.fail("Dialog erscheint nicht")

        INSTANZ.frage("uplevel #0 [wm protocol %s WM_DELETE_WINDOW]" % self.FENSTER)

        # "return" auf oberster Ebene gilt als Fehler, solange ein
        # verschachtelter Ereignisloop läuft -- etwa der des Fehlerfensters.
        for _ in range(30):
            if INSTANZ.roh("return ok") == (True, "ok"):
                break
            time.sleep(0.1)
        fehler = INSTANZ.frage("winfo exists .bgerrorDialog")
        if fehler == "1":
            INSTANZ.roh("destroy .bgerrorDialog")
        self.assertEqual(fehler, "0", "Applikationsfehler nach dem Schließen")
        self.assertEqual(INSTANZ.roh("return ok"), (True, "ok"))


class TestFarbschema(unittest.TestCase):
    """Farbschema "Wie das System" (seit 26.12.05-b13).

    Die Instanz laeuft mit vorhandener options.dat, also nicht als
    Erststart: FollowSystem muss aus sein, sonst stellte ein Update
    jedem Benutzer das gespeicherte Schema um. Gemessen wird die Wahl
    ueber dieselbe Prozedur, die Menue und Assistent rufen; danach wird
    der Ausgangszustand wiederhergestellt.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        self.vorher = INSTANZ.frage(
            "list $::colors::Scheme $::colors::FollowSystem")

    def tearDown(self):
        if INSTANZ is not None:
            schema, folgen = self.vorher.split()
            INSTANZ.frage(f"set ::colors::Scheme {schema}; "
                          f"set ::colors::FollowSystem {folgen}")

    def test_kein_erststart_folgt_nicht_dem_system(self):
        self.assertEqual(self.vorher.split()[1], "0")
        self.assertEqual(INSTANZ.frage("::menu::schemeChoice"),
                         self.vorher.split()[0])

    def test_menue_fuehrt_vier_punkte(self):
        antwort = INSTANZ.frage(
            "catch {destroy .probeM}; menu .probeM; ::menu::build .probeM; "
            "set m .probeM.mColors; set r {}; "
            "for {set i 0} {$i <= [$m index end]} {incr i} "
            "{ lappend r [$m entrycget $i -value] }; destroy .probeM; set r")
        self.assertEqual(antwort.split(), ["dark", "lite", "night", "system"])

    def test_system_wird_gemerkt_und_wieder_verlassen(self):
        erkannt = INSTANZ.frage("::colors::systemScheme")
        self.assertIn(erkannt, ("", "dark", "night"))

        INSTANZ.frage("::menu::switchColorScheme system")
        self.assertEqual(INSTANZ.frage("::menu::schemeChoice"), "system")
        self.assertEqual(INSTANZ.frage("set ::colors::FollowSystem"), "1")
        if erkannt:
            self.assertEqual(INSTANZ.frage("set ::colors::Scheme"), erkannt)

        INSTANZ.frage("::menu::switchColorScheme lite")
        self.assertEqual(INSTANZ.frage("list $::colors::FollowSystem "
                                       "$::colors::Scheme [::menu::schemeChoice]"),
                         "0 lite lite")

    def test_neustart_nur_bei_anderem_schema(self):
        start = INSTANZ.frage("set ::colors::StartScheme")
        anderes = "night" if start != "night" else "lite"
        self.assertEqual(INSTANZ.frage(f"::menu::switchColorScheme {start}"), "0")
        self.assertEqual(INSTANZ.frage(f"::menu::switchColorScheme {anderes}"), "1")


class TestFigurensets(unittest.TestCase):
    """SVG-Figurensets (seit 26.12.05-b14 mit sieben aus lichess).

    Jedes SVG-Set muss sich mit Scidcs eigenem Leser zeichnen lassen, die
    Figur wie die Silhouette. Ein Fehler dort ("SVG parser error") liesse
    das Brett beim Umschalten ohne Figuren stehen. Dazu: Kreise und
    Ellipsen (vor b14 wies der Leser beide ab) und eine Figur, die nicht
    leer bleibt.
    """

    NEU = ("Chessnut", "Firi", "Letter", "MPChess", "Pirouetti", "Pixel", "Totoy")

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

    def test_die_neuen_sets_sind_angemeldet(self):
        namen = INSTANZ.frage("lmap e $::board_PieceSet {lindex $e 0}")
        for name in self.NEU:
            self.assertIn(name, namen.split())

    def test_jedes_svg_set_laesst_sich_zeichnen(self):
        antwort = INSTANZ.frage(r"""
            set fehler {}
            foreach e $::board_PieceSet {
                lassign $e name quelle
                if {$quelle ne "svg"} continue
                set var ::svg_[string map {- _ " " ""} $name]
                foreach p {wk wq wr wb wn wp bk bq br bb bn bp} {
                    foreach teil [list $p $p,mask] {
                        set ph [image create photo -width 40 -height 40]
                        if {[catch {::scidc::tk::image create ${var}($teil) $ph} r]} {
                            lappend fehler "$name $teil: $r"
                        } elseif {$teil eq $p && [string match *Pixel* $name] == 0
                                  && [lindex [$ph get 20 20 -withalpha] 3] == 0
                                  && [lindex [$ph get 20 30 -withalpha] 3] == 0} {
                            lappend fehler "$name $teil: leer"
                        }
                        image delete $ph
                    }
                }
            }
            set fehler""")
        self.assertEqual(antwort, "")

    def test_kreis_und_ellipse(self):
        antwort = INSTANZ.frage(r"""
            set ::probeSvg {<svg width="40" height="40">
              <path d="M 0,0 M 40,40" style="fill:none;stroke:none"/>
              <circle cx="10" cy="20" r="8" style="fill:black"/>
              <ellipse cx="30" cy="20" rx="6" ry="12" style="fill:black"/>
            </svg>}
            set ph [image create photo -width 40 -height 40]
            ::scidc::tk::image create ::probeSvg $ph
            set r {}
            foreach {x y} {10 20 30 20 30 10 20 20 30 4 10 30} {
                lappend r [expr {[lindex [$ph get $x $y -withalpha] 3] > 128}]
            }
            image delete $ph
            set r""")
        # Mitte Kreis, Mitte Ellipse, Ellipse oben innen -- ja;
        # zwischen beiden, ueber der Ellipse, unter dem Kreis -- nein.
        self.assertEqual(antwort.split(), ["1", "1", "1", "0", "0", "0"])


if __name__ == "__main__":
    unittest.main()



# ----------------------------------------------------------------------
# Datenbankbetrieb. Bis hierher fragte Lage 3 nur Zustaende ab -- keine
# Datenbank wurde angelegt, befuellt, geschlossen und wieder geoeffnet.
# Genau dort lagen aber die letzten echten Fehler: die falsche Meldung
# beim Aendern einer Scid-Partie (26.09.14-b2), die vier Importfehler
# samt appendResult (26.09.14-b3) und die vergessenen
# format::Scid5-Zweige.
#
# Alles laeuft im eigenen HOME der Instanz und wird mit ihr geloescht;
# die Bestaende des Benutzers werden nicht angefasst.
#
# Der Weg ist der, den die Oberflaeche geht (app-database.tcl):
#
#   anlegen   ::scidc::db::new <datei> <variante> <typ>
#             ::scidc::db::attach <datei> <datei>     <- ohne das wird
#                                                        nichts auf die
#                                                        Platte geschrieben
#   fuellen   ::scidc::db::import <db> <pgn> <log> {} <fortschritt> {}
#   zaehlen   ::scidc::db::count games <db> <variante>
#   schliessen ::scidc::db::close <db>
#   oeffnen   ::scidc::db::load <datei> <fortschritt> {} -readonly <flag>
#
# ::scidc::db::open ist **nicht** der Weg, eine Datenbank zu oeffnen:
# es nimmt nur pgn/gz/zip und meldet fuer alles andere "unsupported
# extension" -- das kostete beim ersten Anlauf Zeit.
# ----------------------------------------------------------------------

#: Endung, beim Wiederoeffnen beschreibbar, die drei Dateien des Formats.
#: SI3/SI4 oeffnet das Programm absichtlich nur lesend (app-database.tcl),
#: SCI und SI5 lesend und schreibend.
FORMATE = (
    ("sci", True,  ("sci", "scg", "scn")),
    ("si3", False, ("si3", "sg3", "sn3")),
    ("si4", False, ("si4", "sg4", "sn4")),
    ("si5", True,  ("si5", "sg5", "sn5")),
)

PROBE_PGN = """[Event "Probe"]
[Site "Nirgendwo"]
[Date "2026.11.14"]
[Round "1"]
[White "Weiss, W"]
[Black "Schwarz, S"]
[Result "1-0"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 1-0

[Event "Probe"]
[Site "Nirgendwo"]
[Date "2026.11.14"]
[Round "2"]
[White "Schwarz, S"]
[Black "Weiss, W"]
[Result "1/2-1/2"]

1. d4 d5 2. c4 e6 1/2-1/2
"""


# Narrenmatt: Matt, Schach und die schwarze Dame auf h4 kommen nur hier vor.
NARR_PGN = """[Event "Probe"]
[Site "Nirgendwo"]
[Date "2026.12.12"]
[Round "3"]
[White "Narr, N"]
[Black "Weiss, W"]
[Result "0-1"]

1. f3 e5 2. g4 Qh4# 0-1
"""


# Beginnt nicht in der Grundstellung -- faellt aus deren Stellungsfilter.
ENDSPIEL_PGN = """[Event "Probe"]
[Site "Nirgendwo"]
[Date "2026.12.06"]
[Round "3"]
[White "Weiss, W"]
[Black "Schwarz, S"]
[Result "1-0"]
[SetUp "1"]
[FEN "4k3/8/4K3/8/8/8/8/7Q w - - 0 1"]

1. Qh8# 1-0
"""


class TestDatenbank(unittest.TestCase):
    """Anlegen, importieren, schliessen, wieder oeffnen -- je Format."""

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

        self.pgn = os.path.join(INSTANZ.heim, "probe.pgn")

        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN)

        # Rueckrufe muessen echte Prozeduren sein: ::scidc::db::import
        # ruft seinen Protokoll- und Fortschrittsrueckruf auf, *bevor*
        # es die Argumente prueft. "puts" als Platzhalter erzeugt dort
        # irrefuehrende Fehler.
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")

    def datei(self, name, endung):
        return os.path.join(INSTANZ.heim, "%s.%s" % (name, endung))

    def anlegen(self, ziel):
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))

    def importieren(self, ziel):
        return INSTANZ.frage(
            "::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
            % (ziel, self.pgn))

    def partien(self, ziel):
        return INSTANZ.frage("::scidc::db::count games {%s} Normal" % ziel)

    def pgn_schliessen(self, ziel):
        """::scidc::db::open macht die PGN-Datei zur aktuellen Datenbank;
        ohne Rueckwechsel zeigt die Partienliste danach auf eine
        geschlossene Datei, und spaetere Faelle lesen dort nichts."""
        INSTANZ.frage("::scidc::db::close {%s}; "
                      "::scidc::db::switch [::scidc::db::get clipbase name] Normal" % ziel)

    def test_eigenschaften_speichern_meldet_ergebnis(self):
        """Seit 26.12.06-b16 liefert ::scidc::db::update (Partiedaten ohne
        Zuege speichern) zurueck, ob es gelang; vorher wurde der Zustand in
        app::Cursor verworfen und der Befehl lieferte nichts."""
        ziel = self.datei("eigenschaften", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
            self.assertNotEqual(self.partien(ziel), "0")
            tags = INSTANZ.frage("::scidc::db::get tags 0 {%s} Normal" % ziel)
            # get tags liefert Paare, update nimmt eine flache Liste
            neu = INSTANZ.frage("array unset ::__probeTags; foreach p {%s} { lassign $p k v; set ::__probeTags($k) $v }; "
                                "set ::__probeTags(Event) {Probe-Turnier}; array get ::__probeTags" % tags)
            self.assertEqual(INSTANZ.frage(
                "::scidc::db::update {%s} Normal 0 {%s} ::probeLog {}" % (ziel, neu)), "1")
            self.assertEqual(INSTANZ.frage(
                "array unset ::__probeTags; foreach p [::scidc::db::get tags 0 {%s} Normal] "
                "{ lassign $p k v; set ::__probeTags($k) $v }; set ::__probeTags(Event)" % ziel),
                "Probe-Turnier")
            gut, text = INSTANZ.roh("::scidc::db::update {%s} Normal 0" % ziel)
            self.assertFalse(gut)
            self.assertIn("wrong # args", text)
        finally:
            INSTANZ.frage("array unset ::__probeTags; ::scidc::db::close {%s}" % ziel)

    def test_si4_kommentar_in_cp1250_wird_erkannt(self):
        """Seit 26.12.20-b16 (uchardet statt universalchardet von 2012):
        der SI3-Decoder raet die Kodierung jeder Partie aus Tags und
        Kommentaren. Die alte Kopie hielt mitteleuropaeische Texte fuer
        iso8859-1 -- "Er\u00f5s", "k\u00fcl\u00f6n\u00f6sen" mit Tilde.
        Ungarisch, weil cp1250 und iso8859-2 sich dort decken (bei einem
        kurzen polnischen Text waehlt uchardet iso8859-2, dann fehlt nur
        das "z mit Akut"). Gegenprobe am alten Stand: rot."""
        text = ("Er\u0151s l\u00e9p\u00e9s, a fekete hossz\u00fa ideig "
                "gondolkodott, a v\u00e9gj\u00e1t\u00e9k k\u00fcl\u00f6n\u00f6sen "
                "neh\u00e9z volt, de a feh\u00e9r gyalogok er\u0151sebbek")
        quelle = self.datei("ungarisch", "pgn")
        with open(quelle, "w", encoding="utf-8") as f:
            f.write('[White "A"]\n[Black "B"]\n[Result "1-0"]\n\n'
                    '1. d4 d5 {%s} 1-0\n\n' % text)
        ziel = self.datei("ungarisch", "si4")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0 cp1250" % ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, quelle))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        with open(self.datei("ungarisch", "sg4"), "rb") as f:
            self.assertIn(text.encode("cp1250"), f.read())   # wirklich cp1250 geschrieben
        INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)
        try:
            pos = INSTANZ.frage("::scidc::game::current")
            INSTANZ.frage("::scidc::game::load %s {%s} Normal 0" % (pos, ziel))
            INSTANZ.frage("::scidc::game::go %s end" % pos)
            self.assertEqual(INSTANZ.frage("::scidc::game::query %s comment a" % pos), text)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)

    def test_zip_ohne_pgn_wird_abgewiesen(self):
        """Seit 26.12.06-b18 weist der Datenbank-Umschalter ein hineingezogenes
        Zip-Archiv ohne PGN-Datei ab, statt es zum Oeffnen weiterzureichen.
        Dabei liefert ::scidc::misc::zipContent fuer ein solches Archiv eine
        leere Liste (vorher ein Feld variabler Laenge 0)."""
        import zipfile
        mit = self.datei("mit_pgn", "zip")
        ohne = self.datei("ohne_pgn", "zip")
        with zipfile.ZipFile(mit, "w") as z:
            z.write(self.pgn, "partien.PGN")
        with zipfile.ZipFile(ohne, "w") as z:
            z.writestr("liesmich.txt", "keine Partien")
        self.assertEqual(INSTANZ.frage("::scidc::misc::zipContent {%s}" % mit), "partien.PGN")
        self.assertEqual(INSTANZ.frage("::scidc::misc::zipContent {%s}" % ohne), "")
        INSTANZ.frage("rename ::dialog::info ::dialog::__info_probe; "
                      "proc ::dialog::info {args} {}")
        try:
            angenommen = INSTANZ.frage(
                "::database::switcher::ParseUriFiles . "
                "{file://%s\nfile://%s} {.sci .pgn .zip} open" % (mit, ohne))
        finally:
            INSTANZ.frage("rename ::dialog::info {}; "
                          "rename ::dialog::__info_probe ::dialog::info")
        self.assertEqual(angenommen, mit)

    def test_sci_export_behaelt_die_wertungsaenderung(self):
        """Seit 26.12.06-b33 gehoert White/BlackRatingDiff zur Vorgabe der Tags,
        die der Export in eine Scidb-Datenbank uebernimmt ("Vorgabe
        wiederherstellen" setzt es also)."""
        INSTANZ.frage("::export::tags::ResetTags sci -1")
        self.assertEqual(INSTANZ.frage("set ::export::sci::Tags(White/BlackRatingDiff)"), "1")
        self.assertEqual(INSTANZ.frage("set ::export::sci::Tags(White/BlackClock)"), "1")

    def test_export_kennt_nur_noch_scidb_scid_pgn(self):
        """Seit 26.12.06-b38 bietet der Exportdialog nur noch Scidb, Scid und
        PGN an -- HTML, LaTeX und PDF sind samt C++-Seite entfernt (es waren
        Attrappen). Dabei nachgemessen und behoben: die Wahl im
        Kommentarreiter kam nicht an. Fuer eine Datenbank blieb "Keine
        Kommentare"/"Alle Sprachen" ohne Wirkung (und die Sprachliste wurde
        von Values(tex,...) gelesen), fuer eine einzelne Partie wurden immer
        alle ihre Sprachen exportiert."""
        ziel = self.datei("export", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        nb = ".application.export.top.nb"
        # Export und Fortschritt abfangen: gemessen wird, was ankommt
        INSTANZ.frage("rename ::progress::start ::__probePs; "
                      "proc ::progress::start {parent cmd args} { set ::__probeCmd $cmd; return {2 0} }; "
                      "rename ::scidc::game::export ::__probeGe; "
                      "proc ::scidc::game::export {args} { set ::__probeCmd $args; return 1 }")
        try:
            def exportieren(oeffnen, wahl, datenbank):
                # der Dialog ist modal (tkwait): ueber after oeffnen
                INSTANZ.frage("after 0 {%s}" % oeffnen)
                for _ in range(50):
                    # erst nach wm deiconify ist der Dialog fertig aufgebaut
                    if INSTANZ.frage("expr {[winfo exists .application.export] "
                                     "&& [winfo ismapped .application.export]}") == "1":
                        break
                    time.sleep(0.1)
                if datenbank:
                    typen = INSTANZ.frage("set ::export::Values(Types)")
                    INSTANZ.frage("::export::Select %s 2; update" % nb)
                INSTANZ.frage("%s select %s.comment; update" % (nb, nb))
                INSTANZ.frage(
                    "apply {{nb wahl} { foreach w [winfo children $nb.comment.lt] { "
                    "if {[winfo class $w] eq \"TRadiobutton\" && [$w cget -value] eq $wahl} "
                    "{ $w invoke } } }} %s {%s}" % (nb, wahl))
                INSTANZ.frage("set ::__probeCmd {}; ::export::DoExport .application "
                              ".application.export {%s}" % self.datei("aus", "pgn"))
                INSTANZ.frage("catch {destroy .application.export}; catch {::log::close}; update")
                ergebnis = INSTANZ.frage("lindex $::__probeCmd end")
                return (typen, ergebnis) if datenbank else ergebnis

            db = ("::export::open .application -base {%s} -variant Normal "
                  "-extension sci -name export -view 0" % ziel)
            typen, keine = exportieren(db, "none", True)
            self.assertEqual(typen, "scidb scid pgn")
            self.assertEqual(keine, "")
            self.assertEqual(exportieren(db, "all", True)[1], "{* yes}")
            gewaehlt = exportieren(db, "", True)[1]
            self.assertTrue(gewaehlt.startswith("{"), gewaehlt)
            partie = ("::export::open .application -base {%s} -variant Normal "
                      "-extension sci -index 0 -title t -languages {de en fr} "
                      "-preferred {de}" % ziel)
            self.assertEqual(exportieren(partie, "none", False), "")
            self.assertEqual(exportieren(partie, "all", False), "{de yes} {en yes} {fr yes}")
            self.assertEqual(exportieren(partie, "", False), "{de yes}")
        finally:
            INSTANZ.frage("rename ::progress::start {}; rename ::__probePs ::progress::start; "
                          "rename ::scidc::game::export {}; rename ::__probeGe ::scidc::game::export; "
                          "unset -nocomplain ::__probeCmd")
            INSTANZ.frage("::application::database::closeBase .application {%s}" % ziel)

    def test_namen_im_steckbrief_und_in_der_kreuztabelle_maskiert(self):
        """Seit 26.12.06-b39 gehen Spieler-, Turnier- und Ortsnamen maskiert
        in das HTML von Spieler-Steckbrief und Kreuztabelle, und der Titel
        wird fuer den TeXt-Tokenizer maskiert. Vorher stand ein <b> aus dem
        Namen als Markup im HTML (in einer gespeicherten Kreuztabelle also
        auch ein <script>), eine "}" leerte die Ausgabe, und \\input im Namen
        wurde ausgefuehrt. Dazu: ein "%" im Namen zerlegte die bind-Skripte
        des Steckbriefs, der Fehlerdialog hielt das Programm an."""
        name = r"Weiss<b>f</b> & {K}} \input\nichtda #1 50% a@b"
        event = r"Ev<i>k</i> & {x}} \input\nichtda"
        html_name = r"Weiss&lt;b&gt;f&lt;/b&gt; &amp; {K}} \input\nichtda #1 50% a@b"
        html_event = r"Ev&lt;i&gt;k&lt;/i&gt; &amp; {x}} \input\nichtda"
        def tcl_text(t):
            # unausgeglichene Klammern lassen sich nicht quotieren
            return "[encoding convertfrom utf-8 [binary decode base64 %s]]" % (
                base64.b64encode(t.encode("utf-8")).decode("ascii"))
        ziel = self.datei("maskiert", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
            for g in (0, 1):
                INSTANZ.frage(
                    "apply {{ziel g name event} { "
                    "foreach p [::scidc::db::get tags $g $ziel Normal] { lassign $p k v; set T($k) $v }; "
                    "if {$T(White) eq {Weiss, W}} { set T(White) $name } else { set T(Black) $name }; "
                    "set T(Event) $event; "
                    "::scidc::db::update $ziel Normal $g [array get T] ::probeLog {} }} "
                    "{%s} %d %s %s" % (ziel, g, tcl_text(name), tcl_text(event)))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        # Ergebnisse mitschneiden; die Huellen liegen in ::scidc::..., dort
        # waere "set" ::scidc::db::set -- daher ::set
        INSTANZ.frage("set ::__probeBg {}; set ::__probeBgAlt [interp bgerror {}]; "
                      "interp bgerror {} {apply {{m o} { lappend ::__probeBg $m }}}; "
                      "rename ::scidc::db::playerCard ::__probePc; "
                      "proc ::scidc::db::playerCard {args} { ::lappend ::__probePcR [::__probePc {*}$args] }; "
                      "rename ::scidc::crosstable::emit ::__probeCe; "
                      "proc ::scidc::crosstable::emit {args} { ::set ::__probeCeR [::__probeCe {*}$args] }")
        try:
            INSTANZ.frage("set ::__probePcR {}; set ::__probeVorher [winfo children .application]; "
                          "foreach i {0 1} { ::playercard::show {%s} Normal $i }; update" % ziel)
            karte = INSTANZ.frage(
                "foreach r $::__probePcR { lassign $r h l; "
                "if {[string first Weiss $h] >= 0} { set ::__probeLog $l; break } }; set h")
            self.assertIn("<title>", karte)
            titel = karte.split("<title>")[1].split("</title>")[0]
            self.assertTrue(titel.endswith(": " + html_name), titel)
            self.assertEqual(INSTANZ.frage("set ::__probeLog"), "")
            self.assertNotIn("<b>f</b>", karte)
            self.assertGreaterEqual(karte.count(html_name), 2, "Titel und Namensfeld")

            INSTANZ.frage("::crosstable::open .application {%s} Normal 0 0 game; update" % ziel)
            tabelle = INSTANZ.frage("lindex $::__probeCeR 0")
            self.assertEqual(INSTANZ.frage("lindex $::__probeCeR 1"), "")
            titel = tabelle.split("<title>")[1].split("</title>")[0]
            self.assertTrue(titel.endswith(":" + html_event) or titel.endswith(": " + html_event), titel)
            self.assertIn(html_name, tabelle)
            self.assertNotIn("<b>f</b>", tabelle)
            self.assertNotIn("<i>k</i>", tabelle)

            # Schliessen: die bind-Skripte tragen den Namen samt "%"
            INSTANZ.frage("foreach w [winfo children .application] { "
                          "if {$w ni $::__probeVorher && [winfo toplevel $w] eq $w} { destroy $w } }; "
                          "update")
            self.assertEqual(INSTANZ.frage("set ::__probeBg"), "")
            self.assertEqual(INSTANZ.frage(
                "llength [lsearch -all -glob [array names ::playercard::Vars] *Weiss*]"), "0")
        finally:
            INSTANZ.frage("rename ::scidc::db::playerCard {}; rename ::__probePc ::scidc::db::playerCard; "
                          "rename ::scidc::crosstable::emit {}; rename ::__probeCe ::scidc::crosstable::emit; "
                          "interp bgerror {} $::__probeBgAlt; "
                          "unset -nocomplain ::__probeBg ::__probeBgAlt ::__probePcR ::__probeCeR "
                          "::__probeLog ::__probeVorher")
            INSTANZ.frage("::application::database::closeBase .application {%s}" % ziel)

    def test_html_kopf_ohne_fremdzugriff_und_gespeichert_vollstaendig(self):
        """Seit 26.12.07-b1 beginnen Spieler-Steckbrief und Kreuztabelle mit
        einem HTML5-Kopf. Vorher: XHTML 1.0 mit XML-Prolog, "xml:lang" fest
        auf "en", Autor "Scidb", Erzeuger "scidb.sourceforge.net" und ein
        Symbol, das von dort geladen wurde -- eine gespeicherte Kreuztabelle
        fragte beim Oeffnen im Browser also eine fremde Seite an. Dazu
        verlor "Als HTML-Datei speichern" das "</head>" (es wurde durch den
        Flaggen-Stil ersetzt statt ergaenzt), und das Stylesheet blieb ein
        relativer Verweis auf eine Datei, die neben der gespeicherten nie
        liegt. Gemessen wird auch, dass die Darstellung im Programm bleibt:
        Tkhtml3 waehlt seinen Modus nicht nach dem Doctype (-mode, Vorgabe
        "standards")."""
        ziel = self.datei("kopf", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        gespeichert = self.datei("kopf-gespeichert", "html")
        INSTANZ.frage("set ::__probeBg {}; set ::__probeBgAlt [interp bgerror {}]; "
                      "interp bgerror {} {apply {{m o} { lappend ::__probeBg $m }}}; "
                      "rename ::scidc::db::playerCard ::__probePc; "
                      "proc ::scidc::db::playerCard {args} { ::lappend ::__probePcR [::__probePc {*}$args] }; "
                      "rename ::scidc::crosstable::emit ::__probeCe; "
                      "proc ::scidc::crosstable::emit {args} { ::set ::__probeCeR [::__probeCe {*}$args] }; "
                      "rename ::dialog::saveFile ::__probeSf; "
                      "proc ::dialog::saveFile {args} { return [list {%s}] }" % gespeichert)
        try:
            INSTANZ.frage("set ::__probePcR {}; set ::__probeVorher [winfo children .application]; "
                          "::playercard::show {%s} Normal 0; update" % ziel)
            INSTANZ.frage("::crosstable::open .application {%s} Normal 0 0 game; update" % ziel)
            sprache = INSTANZ.frage("set ::mc::langID")
            karte = INSTANZ.frage("lindex $::__probePcR 0 0")
            tabelle = INSTANZ.frage("lindex $::__probeCeR 0")
            for html in (karte, tabelle):
                kopf = html.split("</head>")[0]
                self.assertTrue(html.startswith("<!DOCTYPE html>"), html[:120])
                self.assertIn('<html lang="%s">' % sprache, kopf)
                self.assertIn('<meta charset="utf-8" />', kopf)
                for alt in ("<?xml", "XHTML", "xml:lang", "sourceforge", "Scidb", "http"):
                    self.assertNotIn(alt, kopf)
                self.assertEqual(html.count("</head>"), 1)

            # Darstellung: gemessen vor und nach dem Wechsel, gleiche Flaeche,
            # gleicher Text bis auf sieben Weissraum-Knoten aus dem alten Kopf
            INSTANZ.frage(
                "set ::__probeT {}; foreach t [winfo children .application] { "
                "if {$t in $::__probeVorher} continue; "
                "foreach w [info commands $t.*.sub.html] { "
                "lappend ::__probeT [$w cget -mode] [lindex [$w bbox] 2] [$w text text] } }")
            self.assertEqual(INSTANZ.frage("llength $::__probeT"), "6")
            for i in (0, 3):
                self.assertEqual(INSTANZ.frage("lindex $::__probeT %d" % i), "standards")
                self.assertGreater(int(INSTANZ.frage("lindex $::__probeT %d" % (i + 1))), 100)
            self.assertIn("Schwarz", INSTANZ.frage("lindex $::__probeT 2"))
            self.assertIn("Weiss, W", INSTANZ.frage("lindex $::__probeT 5"))

            # Speichern
            INSTANZ.frage("foreach t [winfo children .application] { "
                          "if {$t ni $::__probeVorher && [namespace exists ::crosstable::$t]} { "
                          "::crosstable::SaveAsHTML $t } }")
            with open(gespeichert, encoding="utf-8") as f:
                datei = f.read()
            kopf = datei.split("</head>")[0]
            self.assertEqual(datei.count("</head>"), 1)
            self.assertNotIn('href="crosstable.css"', datei)
            with open(pfad("tcl", "scripts", "crosstable.css"),
                      encoding="utf-8") as f:
                css = [z.strip() for z in f if "{" in z and not z.lstrip().startswith("/*")]
            self.assertTrue(css)
            for z in css:
                self.assertIn(z, kopf)
            self.assertEqual(INSTANZ.frage("set ::__probeBg"), "")
        finally:
            INSTANZ.frage("foreach w [winfo children .application] { "
                          "if {$w ni $::__probeVorher && [winfo toplevel $w] eq $w} { destroy $w } }; "
                          "update")
            INSTANZ.frage("rename ::scidc::db::playerCard {}; rename ::__probePc ::scidc::db::playerCard; "
                          "rename ::scidc::crosstable::emit {}; rename ::__probeCe ::scidc::crosstable::emit; "
                          "rename ::dialog::saveFile {}; rename ::__probeSf ::dialog::saveFile; "
                          "interp bgerror {} $::__probeBgAlt; "
                          "unset -nocomplain ::__probeBg ::__probeBgAlt ::__probePcR ::__probeCeR "
                          "::__probeVorher ::__probeT")
            INSTANZ.frage("::application::database::closeBase .application {%s}" % ziel)

    def test_pgn_backslash_im_tag_wert(self):
        r"""Seit 26.12.07-b2 behaelt der PGN-Leser einen Backslash im
        Tag-Wert samt folgendem Zeichen. Vorher schrieb er statt des
        Zeichens einen Backslash zurueck, und jedes weitere Zeichen bis zum
        Anfuehrungszeichen wurde ebenfalls zum Backslash: aus
        "a \input b" wurde "a " und acht Backslashes. \" bleibt das maskierte
        Anfuehrungszeichen, ein Backslash vor dem schliessenden ist einer."""
        faelle = {
            "Event": (r'a \input b', r'a \input b'),
            "Site": (r'x \"y\" z', r'x "y" z'),
            "Annotator": ('c:\\\\d\\e ende\\', 'c:\\\\d\\e ende\\'),
        }
        with open(self.pgn, "w", encoding="utf-8") as f:
            for k, (roh, _) in faelle.items():
                f.write('[%s "%s"]\n' % (k, roh))
            f.write('[White "W"]\n[Black "S"]\n[Result "1-0"]\n\n1. e4 e5 1-0\n')
        ziel = self.datei("backslash", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
            self.assertEqual(self.partien(ziel), "1")
            INSTANZ.frage("set ::__probeT {}; foreach p [::scidc::db::get tags 0 {%s} Normal] { "
                          "lassign $p k v; dict set ::__probeT $k $v }" % ziel)
            for k, (roh, erwartet) in faelle.items():
                self.assertEqual(INSTANZ.frage("dict get $::__probeT %s" % k), erwartet, k)
        finally:
            INSTANZ.frage("unset -nocomplain ::__probeT; ::scidc::db::close {%s}" % ziel)

    def test_spielerlexikon_erkennt_comp_praefix(self):
        """Seit 26.12.07-b5 findet das Spielerlexikon Programme auch unter
        "Comp <Name>", wie ChessBase sie schreibt. Vorher wurde aus dem
        ganzen Namen der Kurzname "Comp" gebildet, und nichts passte.
        Gespeichert bleibt der Name wie gelesen; Namen mit Komma sind
        Personen und bleiben unberuehrt."""
        partien = [("Fritz 6", "Comp Fritz 6"), ("Comp, A", "Mueller, Hans")]
        with open(self.pgn, "w", encoding="utf-8") as f:
            for n, (w, b) in enumerate(partien):
                f.write('[Event "E"]\n[Site "S"]\n[Date "2026.01.01"]\n[Round "%d"]\n'
                        '[White "%s"]\n[Black "%s"]\n[Result "1-0"]\n\n1. e4 e5 1-0\n\n'
                        % (n + 1, w, b))
        ziel = self.datei("comp", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
            art = lambda g, seite: INSTANZ.frage(
                "lindex [::scidc::db::playerInfo {%s} Normal %d %s] 2" % (ziel, g, seite))
            self.assertEqual(art(0, "white"), "program")      # Gegenprobe
            self.assertEqual(art(0, "black"), "program")
            self.assertEqual(art(1, "white"), "")
            self.assertEqual(INSTANZ.frage(
                "foreach p [::scidc::db::get tags 0 {%s} Normal] { lassign $p k v; "
                "if {$k eq {Black}} { return $v } }" % ziel), "Comp Fritz 6")
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)

    def test_dateiinfo_zeigt_partien_und_gesamtgroesse(self):
        """Seit 26.12.06-b32 zeigt die Dateiinfo des Dateidialogs (mittlere
        Maustaste) fuer eine Datenbank Partienzahl und Beschreibung, und die
        Groesse ist die Summe aller ihrer Dateien. Vorher ueberschrieb eine
        Schleife die Endung, der Zweig fuer Datenbanken traf nie, und die
        Groesse war die der .sci allein."""
        ziel = self.datei("dateiinfo", "sci")
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        summe = sum(os.path.getsize(os.path.splitext(ziel)[0] + e)
                    for e in (".sci", ".scg", ".scn"))
        try:
            INSTANZ.frage("::dialog::fsbox::Inspect .application {%s} {%s}"
                          % (os.path.dirname(ziel), ziel))
            text = lambda name: INSTANZ.frage(
                "[lindex [info commands .application.__inspect__*.%s] 0] cget -text" % name)
            self.assertEqual(text("tngames"), "2")
            self.assertEqual(text("tsize"),
                             INSTANZ.frage("::locale::formatFileSize %d" % summe))
        finally:
            INSTANZ.frage("destroy .application.__inspect__")

    def test_schliessen_laesst_eine_auswahl_im_umschalter(self):
        """Seit 26.12.06-b31 waehlt der Datenbank-Umschalter nach dem
        Schliessen der aktuellen Datenbank die Ablage, auch wenn der
        Datenbank-Reiter seit dem Start nie zu sehen war (wie in dieser
        Instanz). Vorher blieb die Auswahl leer: "current?" scheiterte, und
        der naechste Sprachwechsel brachte einen Fehlerdialog."""
        ziel = self.datei("schliessen", "sci")
        self.anlegen(ziel)
        INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        sw = "$::application::database::Vars(switcher)"
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        try:
            self.assertEqual(INSTANZ.frage("%s current?" % sw), ziel)
        finally:
            INSTANZ.frage("::application::database::closeBase .application {%s}" % ziel)
        self.assertEqual(INSTANZ.frage("%s current?" % sw),
                         INSTANZ.frage("set ::scidc::clipbaseName"))

    def test_zugfolge_sortiert_nach_klassifikation(self):
        """Seit 26.12.06-b30 sortiert die Spalte "Zugfolge" der Partienliste
        nach der Klassifikation, wie die ECO-Spalte. Vorher nach der
        Ausgangsstellung -- bei Partien aus der Grundstellung ueberall gleich,
        die Reihenfolge blieb also die der Datei."""
        quelle = os.path.join(INSTANZ.heim, "eroeffnungen.pgn")
        partien = (("D", "1. d4 d5 2. c4 *"), ("A", "1. c4 e5 *"), ("C", "1. e4 e5 2. Nf3 *"))
        with open(quelle, "w", encoding="utf-8") as f:
            for weiss, zuege in partien:
                f.write('[Event "?"]\n[Site "?"]\n[Date "????.??.??"]\n[Round "?"]\n'
                        '[White "%s"]\n[Black "?"]\n[Result "*"]\n\n%s\n\n' % (weiss, zuege))
        ziel = self.datei("eroeffnungen", "sci")
        self.anlegen(ziel)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, quelle))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        # wie die Oberflaeche oeffnen: erst dann fuehrt Ansicht 0 die Partien
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        try:
            def reihenfolge(spalte):
                # erst auf die Dateireihenfolge (D A C) zuruecksetzen -- eine
                # stabile Sortierung behielte sonst die vorige Reihenfolge
                return INSTANZ.frage(
                    "::scidc::db::sort gameInfo {%s} Normal "
                    "[::gamestable::columnIndex number] 0 -ascending; "
                    "::scidc::db::sort gameInfo {%s} Normal "
                    "[::gamestable::columnIndex %s] 0 -ascending; "
                    "set r {}; for {set i 0} {$i < 3} {incr i} { append r "
                    "[::gamestable::column [::scidc::db::get gameInfo $i 0 {%s} Normal] white] }; "
                    "set r" % (ziel, ziel, spalte, ziel))
            self.assertEqual(reihenfolge("number"), "DAC")
            self.assertEqual(reihenfolge("eco"), "ACD")
            self.assertEqual(reihenfolge("moveList"), "ACD")
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)

    def test_speichern_oeffnet_die_geschlossene_datenbank_der_partie(self):
        """Seit 26.12.06-b36 oeffnet "Partie ersetzen" die Datenbank der
        Partie wieder, wenn sie inzwischen geschlossen wurde. Vorher wurde
        daraus stillschweigend "in die aktuelle Datenbank anfuegen"."""
        ziel = self.datei("wiederoeffnen", "sci")
        self.anlegen(ziel)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, self.pgn))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        pos = INSTANZ.frage("::scidc::game::current")
        INSTANZ.frage("::scidc::game::load %s {%s} Normal 0" % (pos, ziel))
        INSTANZ.frage("::application::database::closeBase .application {%s}" % ziel)
        self.assertEqual(INSTANZ.frage("::scidc::db::get open? {%s}" % ziel), "0")
        INSTANZ.frage("""
            set ::__probeSave {}
            rename ::dialog::save::open ::dialog::save::__open_probe
            proc ::dialog::save::open {parent base variant position args} {
                set ::__probeSave [list $base $variant $args]
            }""")
        try:
            INSTANZ.frage("::application::pgn::saveGame replace")
            self.assertEqual(INSTANZ.frage("set ::__probeSave"), "%s Normal 1" % ziel)
            self.assertEqual(INSTANZ.frage("::scidc::db::get open? {%s}" % ziel), "1")
            # die aktuelle Datenbank wechselt dabei nicht
            self.assertNotEqual(INSTANZ.frage("::scidc::db::get name"), ziel)
        finally:
            INSTANZ.frage("""
                rename ::dialog::save::open {}
                rename ::dialog::save::__open_probe ::dialog::save::open
                unset -nocomplain ::__probeSave""")
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)

    def test_geaenderte_kopfdaten_warnen_nicht(self):
        """Seit 26.12.06-b37 warnt "Partie wurde geaendert" nur noch, wenn
        sich die Zug-Pruefsumme unterscheidet. Andere Kopfdaten bei gleichen
        Zuegen (geaendert von einem anderen Programm, waehrend die Pruefsumme
        im Verlauf gespeichert lag) sind dieselbe Partie. Nachgestellt wird
        die veraltete Pruefsumme, denn innerhalb einer Sitzung fuehren
        Update und UpdateHistory sie nach -- dort gab es nie eine Warnung."""
        ziel = self.datei("kopfdaten", "sci")
        self.anlegen(ziel)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, self.pgn))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        INSTANZ.frage("""
            set ::__probeWarn {}
            rename ::dialog::warning ::dialog::__warning_probe
            proc ::dialog::warning {args} { lappend ::__probeWarn x; return ok }""")
        offen = []
        try:
            def oeffnen():
                p = INSTANZ.frage("::game::new .application -base {%s} -number 0 -variant Normal" % ziel)
                offen.append(p)
                return p

            def schliessen(p):
                INSTANZ.frage("::application::pgn::release %s; update" % p)
                while p in offen:
                    offen.remove(p)

            def warnungen():
                n = INSTANZ.frage("llength $::__probeWarn")
                INSTANZ.frage("set ::__probeWarn {}")
                return n

            # aus dem Verlauf: nur die Index-Pruefsumme veraltet
            for teil, erwartet in ((0, "0"), (1, "1")):
                p = oeffnen()
                schliessen(p)
                i = INSTANZ.frage("lsearch -exact -index {1 0} $::game::History {%s}" % ziel)
                INSTANZ.frage("lset ::game::History %s 2 %s 4711" % (i, teil))
                self.assertEqual(INSTANZ.frage("::game::openGame .application %s" % i), "1")
                offen.append(INSTANZ.frage("::scidc::game::current"))
                self.assertEqual(warnungen(), erwartet, "Verlauf, Teil %d veraltet" % teil)
                schliessen(offen[-1])

            # offene Partie: neu geladen wird in beiden Faellen (ein unveraenderter,
            # ungesperrter Platz wird dabei wiederverwendet), gewarnt nur bei den Zuegen
            for teil, erwartet in ((0, "0"), (1, "1")):
                p = oeffnen()
                INSTANZ.frage("lset ::game::List %s 5 %s 4711" % (p, teil))
                q = oeffnen()
                self.assertEqual(warnungen(), erwartet, "offen, Teil %d veraltet" % teil)
                self.assertNotIn("4711", INSTANZ.frage("lindex $::game::List %s 5" % q))
                for x in sorted(set(offen)):
                    schliessen(x)
                del offen[:]
        finally:
            for p in sorted(set(offen)):
                INSTANZ.roh("::application::pgn::release %s; update" % p)
            INSTANZ.frage("""
                rename ::dialog::warning {}
                rename ::dialog::__warning_probe ::dialog::warning
                unset -nocomplain ::__probeWarn""")
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)

    def test_partie_speichern_meldet_fehler_ins_protokoll(self):
        """Seit 26.12.06-b29 meldet ::scidc::game::save einen Speicherfehler
        ueber den Protokoll-Rueckruf. cmdSave baute ihn aus objv[4]/objv[5]
        -- den Wertungsarten --, statt aus objv[6]/objv[7]; der Fehlerweg rief
        dann den Befehl "Elo" auf. Ausgeloest mit einer Partie ueber 1023
        Halbzuegen, mehr nimmt SI4 nicht (GameTooLong)."""
        lang = os.path.join(INSTANZ.heim, "lang.pgn")
        zuege = " ".join("%d. Nf3 Nf6 %d. Ng1 Ng8" % (2*i + 1, 2*i + 2) for i in range(260))
        with open(lang, "w", encoding="utf-8") as f:
            f.write('[Event "Lang"]\n[Site "?"]\n[Date "????.??.??"]\n[Round "?"]\n'
                    '[White "A"]\n[Black "B"]\n[Result "*"]\n\n%s *\n' % zuege)
        quelle = self.datei("langquelle", "sci")
        ziel = self.datei("langziel", "si4")
        self.anlegen(quelle)
        self.anlegen(ziel)
        INSTANZ.frage("set ::__probeSaveLog {}; "
                      "proc ::probeSaveLog {args} { lappend ::__probeSaveLog $args; return 0 }")
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (quelle, lang))
            self.assertEqual(self.partien(quelle), "1")
            pos = INSTANZ.frage("::scidc::game::current")
            self.assertEqual(INSTANZ.frage(
                "::scidc::game::load %s {%s} Normal 0" % (pos, quelle)), "1")
            ergebnis = INSTANZ.frage(
                "::scidc::game::save {%s} Normal {Event Lang Site ? Date ????.??.?? "
                "Round ? White A Black B Result *} Elo Elo ::probeSaveLog {}" % ziel)
            self.assertEqual(ergebnis, "0")
            self.assertIn("GameTooLong", INSTANZ.frage("set ::__probeSaveLog"))
            self.assertEqual(self.partien(ziel), "0")
        finally:
            INSTANZ.frage("unset -nocomplain ::__probeSaveLog")
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
            INSTANZ.frage("::scidc::db::close {%s}" % quelle)

    def test_jede_figurensprache_hat_sechs_buchstaben(self):
        """Seit 26.12.06-b35 fuehrt jede Sprache in ::figurines::langSet
        genau sechs Figurenbuchstaben (K D T L S B). Bei Ukrainisch fehlte
        ein Leerzeichen ("\\u0424T"): Dame und Turm waren ein Element, der
        Turm ein lateinisches T, und Import und Notation griffen daneben."""
        falsch = INSTANZ.frage("""apply {{} {
            set r {}
            foreach {lang set} [array get ::figurines::langSet] {
                if {[llength $set] != 6} { lappend r $lang:[llength $set]; continue }
                foreach f $set { if {[string length $f] != 1} { lappend r $lang:$f } }
            }
            return [lsort $r]
        }}""")
        self.assertEqual(falsch, "")
        self.assertEqual(INSTANZ.frage("lindex $::figurines::langSet(uk) 2"), "\u0422")

    def test_engine_angaben_werden_erst_nach_rueckfrage_ersetzt(self):
        """Seit 26.12.06-b34 fragt ProbeNewEngine, bevor es bei einer schon
        eingetragenen Engine Autor, E-Mail, Land, Elo, CCRL oder URL ersetzt.
        Bei "Nein" bleiben diese sechs, das Technische wird uebernommen. Eine
        nicht ermittelte Elo (0) ueberschrieb frueher eine bekannte."""
        INSTANZ.frage("""
            set ::__probeEngines $::engine::Engines
            set ::__probeFragen {}
            rename ::engine::ProbeEngine ::engine::__ProbeEngine_probe
            proc ::engine::ProbeEngine {parent entry protocols} {
                array set e $entry
                array set e {Author Neu Email {} Elo 0 CCRL 0 Url {} Country DEU
                             Identifier {Probe 2} Parameters {-x}}
                return [array get e]
            }
            rename ::dialog::question ::dialog::__question_probe
            proc ::dialog::question {args} {
                lappend ::__probeFragen [dict get $args -detail]
                return $::__probeAntwort
            }
            apply {{} {
                array set e $::engine::EmptyEngine
                array set e {Name Probe Command /probe/engine Author Alt Email a@b
                             Elo 2800 CCRL 2700 Country GER Identifier {Probe 1} Protocol UCI}
                set ::engine::Engines [list [array get e]]
            }}""")
        try:
            def lauf(antwort):
                # in apply: ein globales Feld e stoert spaetere Faelle, die e
                # als Schleifenvariable benutzen
                return INSTANZ.frage("""apply {{} {
                    set ::__probeAntwort %s
                    set ::engine::Engines [lrange $::engine::Engines 0 0]
                    array set e [lindex $::engine::Engines 0]
                    array set e {Author Alt Email a@b Elo 2800 CCRL 2700 Country GER}
                    set ::engine::Engines [list [array get e]]
                    ::engine::ProbeNewEngine .application {Command /probe/engine}
                    array set e [lindex $::engine::Engines 0]
                    return [list $e(Author) $e(Email) $e(Elo) $e(CCRL) $e(Country) \
                                 $e(Identifier) $e(Parameters) [llength $::engine::Engines]]
                }}""" % antwort)
            self.assertEqual(lauf("no"), "Alt a@b 2800 2700 GER {Probe 2} -x 1")
            self.assertEqual(lauf("yes"), "Neu a@b 2800 2700 DEU {Probe 2} -x 1")
            fragen = INSTANZ.frage("set ::__probeFragen")
            self.assertIn("Alt", fragen)
            self.assertIn("GER", fragen)
            self.assertNotIn("2800", fragen)
        finally:
            INSTANZ.frage("""
                rename ::engine::ProbeEngine {}
                rename ::engine::__ProbeEngine_probe ::engine::ProbeEngine
                rename ::dialog::question {}
                rename ::dialog::__question_probe ::dialog::question
                set ::engine::Engines $::__probeEngines
                unset -nocomplain ::__probeEngines ::__probeFragen ::__probeAntwort""")

    def test_umschalter_kopiert_den_stellungsfilter(self):
        """Seit 26.12.06-b28 kopiert "Partien des aktuellen Filters" im
        Kopiermenue des Datenbank-Umschalters den Stellungsfilter der
        Partienliste; vorher war der Eintrag immer gesperrt (Zahl 0) und
        sein Zweig leer. Die dritte Partie beginnt mit eigener Stellung und
        faellt deshalb aus dem Filter der Grundstellung."""
        quelle = os.path.join(INSTANZ.heim, "filter.pgn")
        with open(quelle, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN + "\n" + ENDSPIEL_PGN)
        ziel = self.datei("filterziel", "sci")
        tb = INSTANZ.frage("set ::application::database::games::[lindex "
                           "$::application::database::games::Tables 0]::Priv(table)")
        ns = "::application::database::games::%s::Vars" % tb
        INSTANZ.frage("::scidc::db::open {%s} ::probeLog {} ::probeProgress {}" % quelle)
        self.anlegen(ziel)
        INSTANZ.frage("rename ::tk_popup ::__tk_popup_probe; "
                      "proc ::tk_popup {args} { after idle "
                      "{set ::database::switcher::trigger_ filter} }")
        try:
            INSTANZ.frage("::scidc::db::switch {%s} Normal; update" % quelle)
            self.assertEqual(self.partien(quelle), "3")
            self.assertEqual(INSTANZ.frage(
                "::application::database::games::filterView {%s} Normal" % quelle), "-1")
            INSTANZ.frage("set %s(posfilter:on) 1; "
                          "::application::database::games::TogglePositionFilter %s"
                          % (ns, tb))
            view = INSTANZ.frage(
                "::application::database::games::filterView {%s} Normal" % quelle)
            self.assertNotEqual(view, "-1")
            self.assertEqual(INSTANZ.frage(
                "::scidc::view::count games {%s} Normal %s" % (quelle, view)), "2")
            INSTANZ.frage("::database::switcher::CopyDatabase $::application::database::Vars(switcher) "
                          "{%s} {%s} Normal 0 0"
                          % (quelle, ziel))
            self.assertEqual(self.partien(ziel), "2")
        finally:
            INSTANZ.frage("rename ::tk_popup {}; rename ::__tk_popup_probe ::tk_popup")
            INSTANZ.frage("set %s(posfilter:on) 0; "
                          "catch {::application::database::games::TogglePositionFilter %s}"
                          % (ns, tb))
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
            self.pgn_schliessen(quelle)

    def test_pgn_speichern_nach_loeschen(self):
        """Seit 26.12.06-b26 laesst sich eine PGN-Datei speichern, nachdem
        eine Partie geloescht wurde. Endet die Datei mit einem unveraenderten
        Abschnitt, liest MultiBase::save die Endmarke der Versatzliste --
        FileOffsets::get liess sie nicht zu, und das Speichern endete mit
        einer Zusicherungsverletzung (Fehler aus Scidb r1531)."""
        ziel = os.path.join(INSTANZ.heim, "loeschen.pgn")
        with open(ziel, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN + "\n" + PROBE_PGN)
        INSTANZ.frage("::scidc::db::open {%s} ::probeLog {} ::probeProgress {}" % ziel)
        try:
            self.assertEqual(self.partien(ziel), "4")
            # wie openBase: nach dem Oeffnen beschreibbar schalten
            INSTANZ.frage("::scidc::db::set readonly {%s} 0" % ziel)
            INSTANZ.frage("::scidc::db::set delete 0 0 {%s} Normal 1" % ziel)
            self.assertEqual(INSTANZ.frage(
                "::scidc::db::savePGN {%s} iso8859-1 0 ::probeProgress {}" % ziel), "Updated")
        finally:
            self.pgn_schliessen(ziel)
        with open(ziel, encoding="utf-8") as f:
            inhalt = f.read()
        # geloescht ist die erste Partie (Runde 1, Weiss gegen Schwarz)
        self.assertEqual(inhalt.count("[Event "), 3)
        self.assertEqual(inhalt.count('[Round "1"]'), 1)
        INSTANZ.frage("::scidc::db::open {%s} ::probeLog {} ::probeProgress {}" % ziel)
        try:
            self.assertEqual(self.partien(ziel), "3")
        finally:
            self.pgn_schliessen(ziel)

    def test_stellung_wird_auch_in_varianten_gefunden(self):
        """Seit 26.12.07-b8 sucht ::scidc::game::go position auch in den
        Varianten (Game::goToPosition). Vorher nur in der Hauptvariante:
        eine Stellung aus einer Variante endete am Ende der Partie (m-0.4).
        Die Hauptvariante bleibt bevorzugt, eine fremde Stellung endet wie
        bisher am Ende der Hauptvariante."""
        quelle = self.datei("varianten", "pgn")
        with open(quelle, "w", encoding="utf-8") as f:
            f.write('[Event "V"]\n[Site "?"]\n[Date "????.??.??"]\n[Round "?"]\n'
                    '[White "A"]\n[Black "B"]\n[Result "*"]\n\n'
                    '1. e4 e5 (1... c5 2. Nf3 (2. Nc3 Nc6 (2... e6 3. g3)) 2... d6) '
                    '2. Nf3 Nc6 *\n\n')
        ziel = self.datei("varianten", "sci")
        self.anlegen(ziel)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, quelle))
            pos = INSTANZ.frage("::scidc::game::current")
            INSTANZ.frage("::scidc::game::load %s {%s} Normal 0" % (pos, ziel))
            faelle = [
                # Variante 1... c5, nach 2... d6
                ("rnbqkbnr/pp2pppp/3p4/2p5/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 0 3",
                 "m-0.2.0.4"),
                # zweifach geschachtelt, nach 3. g3
                ("rnbqkbnr/pp1p1ppp/4p3/2p5/4P3/2N3P1/PPPP1P1P/R1BQKBNR b KQkq - 0 3",
                 "m-0.2.0.3.0.4.0.5"),
                ("r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3",
                 "m-0.4"),
                ("8/8/8/8/8/8/k7/K7 w - - 0 1", "m-0.4"),
            ]
            for fen, schluessel in faelle:
                with self.subTest(fen=fen):
                    INSTANZ.frage("::scidc::game::go %s position {%s}" % (pos, fen))
                    self.assertEqual(
                        INSTANZ.frage("::scidc::game::position %s key" % pos), schluessel)
        finally:
            # zurueck auf den Anfang: der Stellungsfilter folgt dem Brett
            # (test_umschalter_kopiert_den_stellungsfilter)
            INSTANZ.frage("::scidc::game::go [::scidc::game::current] start")
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)

    def test_gescheitertes_umbenennen_wird_gemeldet(self):
        """Seit 26.12.07-b7 meldet sys::file::rename sein Ergebnis, und die
        Aufrufer werfen einen Schreibfehler. Vorher wurde es uebergangen:
        "PGN speichern" meldete "Updated", die Datei blieb alt und die
        Aenderungen lagen nur in <datei>.part. Provoziert wird das Scheitern
        ohne Root-Rechte: die Zwischendatei liegt beschreibbar bereit, der
        Ordner ist schreibgeschuetzt -- alles gelingt bis aufs Umbenennen."""
        ordner = os.path.join(INSTANZ.heim, "festordner")
        os.makedirs(ordner, exist_ok=True)
        ziel = os.path.join(ordner, "umbenennen.pgn")
        with open(ziel, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN + "\n" + PROBE_PGN)
        with open(ziel, encoding="utf-8") as f:
            vorher = f.read()
        speichern = "::scidc::db::savePGN {%s} iso8859-1 0 ::probeProgress {}" % ziel
        INSTANZ.frage("::scidc::db::open {%s} ::probeLog {} ::probeProgress {}" % ziel)
        try:
            INSTANZ.frage("::scidc::db::set readonly {%s} 0" % ziel)
            INSTANZ.frage("::scidc::db::set delete 0 0 {%s} Normal 1" % ziel)
            open(ziel + ".part", "w").close()
            os.chmod(ordner, 0o555)
            try:
                gut, antwort = INSTANZ.roh(speichern)
            finally:
                os.chmod(ordner, 0o755)
            self.assertFalse(gut and antwort == "Updated", antwort[:200])
            with open(ziel, encoding="utf-8") as f:
                self.assertEqual(f.read(), vorher)
            # nichts verloren: ein zweiter Versuch schreibt die Loeschung
            self.assertEqual(INSTANZ.frage(speichern), "Updated")
            with open(ziel, encoding="utf-8") as f:
                self.assertEqual(f.read().count("[Event "), 3)
        finally:
            self.pgn_schliessen(ziel)

    def test_gescheitertes_ersetzen_der_namensdatei_wird_gemeldet(self):
        """Seit 26.12.07-b7: kann die Namensdatei nicht ersetzt werden, meldet
        das Schliessen einen Schreibfehler, die Datenbank bleibt offen, und
        ein zweiter Versuch schreibt alles. Vorher meldete das Schliessen
        Erfolg -- und die Datenbank liess sich danach nicht mehr oeffnen:
        der Index verwies auf Namen, die in der Namensdatei fehlten."""
        ordner = os.path.join(INSTANZ.heim, "festordner2")
        os.makedirs(ordner, exist_ok=True)
        ziel = os.path.join(ordner, "namen.sci")
        neu = os.path.join(INSTANZ.heim, "neue-namen.pgn")
        with open(neu, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN.replace("Weiss, W", "Neu, N").replace("Probe", "Neues Turnier"))
        self.anlegen(ziel)
        try:
            self.importieren(ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 0" % ziel)
        offen = True
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, neu))
            open(os.path.join(ordner, "namen.scn.temp.38583276"), "w").close()
            os.chmod(ordner, 0o555)
            try:
                gut, antwort = INSTANZ.roh("::scidc::db::close {%s}" % ziel)
            finally:
                os.chmod(ordner, 0o755)
            self.assertFalse(gut, antwort)
            self.assertIn("WriteFailed", antwort)
            self.assertEqual(self.partien(ziel), "4")
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
            offen = False
            INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)
            offen = True
            self.assertEqual(self.partien(ziel), "4")
            self.assertEqual(INSTANZ.frage(
                "foreach p [::scidc::db::get tags 2 {%s} Normal] { lassign $p k v; "
                "if {$k eq {White}} { return $v } }" % ziel), "Neu, N")
        finally:
            if offen:
                INSTANZ.frage("::scidc::db::close {%s}" % ziel)

    def test_pgn_speichern_meldet_fremde_aenderung(self):
        """Seit 26.12.06-b25 meldet "Aenderungen speichern", wenn ein anderes
        Programm die PGN-Datei seit dem Oeffnen veraendert hat. Gespeichert
        wurde dann schon vorher nicht (MultiBase::save -> HasChanged), aber
        ohne Hinweis -- die Aenderungen schienen gesichert."""
        ziel = os.path.join(INSTANZ.heim, "fremd.pgn")
        with open(self.pgn, "rb") as q, open(ziel, "wb") as z:
            z.write(q.read())
        INSTANZ.frage("::scidc::db::open {%s} ::probeLog {} ::probeProgress {}" % ziel)
        INSTANZ.frage("rename ::dialog::error ::dialog::__error_probe; "
                      "set ::__probeError {}; "
                      "proc ::dialog::error {args} { lappend ::__probeError [dict get $args -message] }")
        try:
            INSTANZ.frage("::scidc::db::set delete 0 0 {%s} Normal 1" % ziel)
            self.assertEqual(INSTANZ.frage("::scidc::db::get unsaved? {%s}" % ziel), "1")
            # checkFileTime vergleicht die ctime in ganzen Sekunden -- eine
            # Aenderung in derselben Sekunde wie das Oeffnen bliebe unbemerkt.
            time.sleep(1.1)
            zeit = os.path.getmtime(ziel) + 60
            os.utime(ziel, (zeit, zeit))
            INSTANZ.frage("toplevel .probeSave; update; "
                          "::application::database::DoSaveChanges .probeSave {%s}" % ziel)
            meldung = INSTANZ.frage("join $::__probeError")
            self.assertEqual(meldung, INSTANZ.frage(
                "format $::application::database::mc::FileHasChanged fremd.pgn"))
        finally:
            INSTANZ.frage("rename ::dialog::error {}; "
                          "rename ::dialog::__error_probe ::dialog::error; "
                          "catch {destroy .probeSave}")
            self.pgn_schliessen(ziel)

    def test_jedes_format_nimmt_den_import_auf(self):
        """Hier ist das Format das *Ziel* -- also der Schreibpfad.

        Fuer SI5 ist das der nachtraeglich eingezogene: er geht durch
        dieselben Format-Gates, die beim Nachruesten reihenweise
        vergessen wurden (`format::Scid5`). Die Quelle ist stets PGN;
        das Gegenstueck -- eine Datenbank *als Quelle* -- steht in
        `test_jedes_format_taugt_auch_als_quelle`.

        Der Rueckgabewert von import ist
        {angenommen abgewiesen {...} {...} {}} -- die beiden Zahlen
        kamen aus demselben Fehlerbild wie appendResult.
        """
        for endung, _, dateien in FORMATE:
            ziel = self.datei("import", endung)

            with self.subTest(format=endung):
                try:
                    self.anlegen(ziel)
                    antwort = self.importieren(ziel)
                    felder = antwort.split(None, 2)

                    self.assertEqual(felder[0], "2", "angenommene Partien: " + antwort)
                    self.assertEqual(felder[1], "0", "abgewiesene Partien: " + antwort)
                    self.assertEqual(self.partien(ziel), "2")
                finally:
                    INSTANZ.roh("::scidc::db::close {%s}" % ziel)

                for teil in dateien:
                    name = self.datei("import", teil)
                    self.assertTrue(os.path.isfile(name), name)
                    self.assertGreater(os.path.getsize(name), 0, name)

    def test_eine_geschriebene_datenbank_laesst_sich_wieder_oeffnen(self):
        """Erst das belegt, dass der Import auf der Platte gelandet ist."""
        for endung, beschreibbar, _ in FORMATE:
            ziel = self.datei("umlauf", endung)

            with self.subTest(format=endung):
                try:
                    self.anlegen(ziel)
                    self.importieren(ziel)
                finally:
                    INSTANZ.frage("::scidc::db::close {%s}" % ziel)

                lesemodus = 0 if beschreibbar else 1

                try:
                    INSTANZ.frage(
                        "::scidc::db::load {%s} ::probeProgress {} -readonly %d"
                        % (ziel, lesemodus))
                    self.assertEqual(self.partien(ziel), "2")
                finally:
                    INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def test_der_lesemodus_je_format_steht_noch_so_da(self):
        """SCI und SI5 schreibend, SI3 und SI4 nur lesend.

        Nachgefragt wird der Rumpf von openBase in der laufenden
        Instanz, nicht der Quelltext auf der Platte -- so faellt auch
        ein Bundle auf, das nicht neu erzeugt wurde.

        Nicht gemessen wird das, indem SI3 schreibend geoeffnet wird:
        die DB-Schicht antwortet darauf mit einer
        **Zusicherungsverletzung** (db_database.cpp:252), nicht mit
        einem geordneten Fehler. Das schreibt einen Backtrace ins
        Protokoll, und in einem Bau mit NREQ gaebe es die Meldung gar
        nicht -- der Fall haenge dann an der Bauart statt am Verhalten.
        """
        rumpf = INSTANZ.frage("info body ::application::database::openBase")

        self.assertIn("sci - si3 - si4 - si5 {", rumpf,
                      "der Format-Zweig von openBase sieht anders aus")
        self.assertIn('$ext ne "sci" && $ext ne "si5"', rumpf,
                      "die Unterscheidung schreibbar/nur lesend fehlt")

    def test_jedes_format_taugt_auch_als_quelle(self):
        """Das Gegenstueck: die Datenbank ist die *Quelle*, Ziel ist SCI.

        Darauf sieht `cmdImport` die Endung der Quelle an
        (tcl_database.cpp), und genau dort fehlte `si5` bis 26.09.14-b3
        -- eine .si5-Quelle fiel bis in den Zweig "unsupported
        extension" durch. Gegengeprobt: mit entferntem `|| ext ==
        "si5"` meldet dieser Fall fuer si5 "unsupported extension
        'si5'", die uebrigen drei bleiben gruen.

        Die Quelle wird vorher geschlossen -- dann nimmt cmdImport den
        anderen der beiden Wege (`scidb->contains(src)` ist falsch, es
        oeffnet die Datei selbst als ::db::Database).
        """
        for endung, _, _ in FORMATE:
            quelle = self.datei("quelle", endung)
            ziel = self.datei("ziel-%s" % endung, "sci")

            with self.subTest(format=endung):
                try:
                    self.anlegen(quelle)
                    self.importieren(quelle)
                finally:
                    INSTANZ.frage("::scidc::db::close {%s}" % quelle)

                try:
                    self.anlegen(ziel)
                    antwort = INSTANZ.frage(
                        "::scidc::db::import {%s} {%s} ::probeLog {} "
                        "::probeProgress {}" % (ziel, quelle))

                    self.assertEqual(antwort.split(None, 2)[0], "2",
                                     "%s als Quelle: %s" % (endung, antwort))
                    self.assertEqual(self.partien(ziel), "2")
                finally:
                    INSTANZ.roh("::scidc::db::close {%s}" % ziel)


class TestSc7(unittest.TestCase):
    """SC7-Archive (Scidc2go): Packen, Erkennen, Entpacken, Oeffnen.

    Lage 2 (`src/tests/t_sevenzip.cpp`) prueft den 7z-Container gegen die
    Testdateien von Scidc2go und gegen praeparierte Archive. Hier geht es
    um das, was erst im Programm zusammenkommt: dass die Dateien, die der
    DB-Schreiber jedes Formats erzeugt, ueber die Bruecke durch ein
    Archiv kommen und danach wieder als Datenbank aufgehen -- und dass
    `openBase` eine .sc7 neben sich entpackt und die Datenbank oeffnet.
    """

    def setUp(self):
        TestDatenbank.setUp(self)

    def ordner(self, name):
        pfadname = os.path.join(INSTANZ.heim, "sc7", name)
        os.makedirs(pfadname, exist_ok=True)
        return pfadname

    def datenbank(self, ordner, endung):
        ziel = os.path.join(ordner, "partien.%s" % endung)
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        return ziel

    @staticmethod
    def tcl_liste(dateien):
        return " ".join("{%s}" % d for d in dateien)

    def test_jedes_format_ueberlebt_den_umlauf_durch_sc7(self):
        """Erst die Prueffolge belegt etwas: packen, die Hauptdatei
        erkennen, entpacken, byteweise vergleichen und **wieder
        oeffnen**. SI5 ist das Format, das Scidc2go selbst schreibt."""
        for endung, beschreibbar, teile in FORMATE + (("pgn", True, ("pgn",)),):
            with self.subTest(format=endung):
                quelle = self.ordner("quelle-" + endung)
                ziel = self.ordner("ziel-" + endung)

                if endung == "pgn":
                    shutil.copy(self.pgn, os.path.join(quelle, "partien.pgn"))
                else:
                    self.datenbank(quelle, endung)

                dateien = [os.path.join(quelle, "partien.%s" % t) for t in teile]
                archiv = os.path.join(INSTANZ.heim, "sc7", "partien-%s.sc7" % endung)

                INSTANZ.frage("::scidc::misc::sc7 create {%s} [list %s]"
                              % (archiv, self.tcl_liste(dateien)))

                with open(archiv, "rb") as f:
                    self.assertEqual(f.read(6), b"7z\xbc\xaf\x27\x1c")

                namen = INSTANZ.frage("::scidc::misc::sc7 inspect {%s}" % archiv).split()
                self.assertEqual(namen, ["partien.%s" % t for t in teile])

                INSTANZ.frage("::scidc::misc::sc7 extract {%s} {%s} [list %s]"
                              % (archiv, ziel, " ".join(namen)))

                for t in teile:
                    with open(os.path.join(quelle, "partien.%s" % t), "rb") as a, \
                         open(os.path.join(ziel, "partien.%s" % t), "rb") as b:
                        self.assertEqual(a.read(), b.read(), "partien.%s" % t)

                self.assertEqual(sorted(os.listdir(ziel)),
                                 sorted("partien.%s" % t for t in teile),
                                 "Zwischendateien zurueckgeblieben")

                if endung != "pgn":
                    db = os.path.join(ziel, "partien.%s" % endung)
                    try:
                        INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly %d"
                                      % (db, 0 if beschreibbar else 1))
                        self.assertEqual(TestDatenbank.partien(self, db), "2")
                    finally:
                        INSTANZ.roh("::scidc::db::close {%s}" % db)

    def test_openbase_entpackt_neben_das_archiv_und_oeffnet(self):
        """Der Weg ueber die Oberflaeche, wie bei .scv."""
        quelle = self.ordner("quelle-open")
        self.datenbank(quelle, "si5")
        dateien = [os.path.join(quelle, "partien.%s" % t) for t in ("si5", "sg5", "sn5")]

        ablage = self.ordner("ablage")
        archiv = os.path.join(ablage, "Turnier.SC7")   # Endung in Grossbuchstaben
        INSTANZ.frage("::scidc::misc::sc7 create {%s} [list %s]"
                      % (archiv, self.tcl_liste(dateien)))

        db = os.path.join(ablage, "partien.si5")
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % archiv)
            self.assertEqual(INSTANZ.frage("::scidc::db::get open? {%s}" % db), "1")
            self.assertEqual(TestDatenbank.partien(self, db), "2")
            self.assertEqual(sorted(os.listdir(ablage)),
                             ["Turnier.SC7", "partien.sg5", "partien.si5", "partien.sn5"])
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % db)

    def test_unbrauchbare_archive_werden_mit_grund_abgewiesen(self):
        ordner = self.ordner("kaputt")

        kein7z = os.path.join(ordner, "zip.sc7")
        with open(kein7z, "wb") as f:
            f.write(b"PK\x03\x04 kein 7z")
        ok, text = INSTANZ.roh("::scidc::misc::sc7 inspect {%s}" % kein7z)
        self.assertFalse(ok)
        self.assertIn("not a 7z archive", text)

        notiz = os.path.join(ordner, "liesmich.txt")
        with open(notiz, "w") as f:
            f.write("keine Datenbank\n")
        nurtext = os.path.join(ordner, "text.sc7")
        INSTANZ.frage("::scidc::misc::sc7 create {%s} [list {%s}]" % (nurtext, notiz))
        ok, text = INSTANZ.roh("::scidc::misc::sc7 inspect {%s}" % nurtext)
        self.assertFalse(ok)
        self.assertIn("no database", text)

        # Eine SI5 ohne Namensdatei ist ungueltig, nicht etwa eine halbe Datenbank.
        quelle = self.ordner("quelle-halb")
        self.datenbank(quelle, "si5")
        halb = os.path.join(ordner, "halb.sc7")
        INSTANZ.frage("::scidc::misc::sc7 create {%s} [list {%s} {%s}]"
                      % (halb, os.path.join(quelle, "partien.si5"),
                         os.path.join(quelle, "partien.sg5")))
        ok, text = INSTANZ.roh("::scidc::misc::sc7 inspect {%s}" % halb)
        self.assertFalse(ok)
        self.assertIn("partien.sn5", text)

    def test_der_menueeintrag_ist_verdrahtet(self):
        self.assertIn("dbCreateSc7", INSTANZ.frage("info body ::application::database::PopupMenu"))
        self.assertIn("sc7 create", INSTANZ.frage("info body ::menu::dbCreateSc7"))
        self.assertIn("OpenSc7", INSTANZ.frage("info body ::application::database::openBase"))


def scv_archiv(eintraege, kopf=()):
    """Ein SCV-Archiv von Hand, so wie packFiles es schreibt.

    `eintraege` sind Paare (Attributzeilen, Daten); `kopf` sind
    zusaetzliche Kopfzeilen. Die Attribute stehen hier ausdruecklich,
    damit ein Fall auch Unsinn hineinschreiben kann.
    """
    teile = [b"iveArch\n<TotalSize> 0\n<Format> sci\n"]
    teile += [z.encode("utf-8") + b"\n" for z in kopf]
    teile.append(b"<Type> single")
    for attribute, daten in eintraege:
        teile.append(b"\n<-- H E A D -->\n")
        teile += [z.encode("utf-8") + b"\n" for z in attribute]
        teile.append(b"<-- D A T A -->\n")
        teile.append(daten)
    return b"".join(teile)


class TestScvArchiv(unittest.TestCase):
    """SCV-Archive (`tcl/utils/archive.tcl`) sind fremde Dateien.

    Bis 26.12.05-b10 kam der Name jedes Eintrags ungeprueft aus dem
    Archiv und wurde mit `file join` zum Zielpfad -- `../x` und
    absolute Namen schrieben ausserhalb des Zielordners, und ein
    Kopfeintrag `<destDir>` lenkte ueber `set $attr $value` das ganze
    Ziel um. Jetzt gilt die SC7-Regel: nur der Dateiname zaehlt, und
    angenommen werden nur bekannte Attribute.

    Jeder Angriffsfall prueft beide Seiten: draussen liegt nichts,
    **und** drinnen liegt die Datei -- sonst belegte der Fall nur, dass
    das Archiv abgewiesen wurde.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

        # Die Fortschritts- und Protokollrueckrufe des Archivs gehoeren der
        # Oberflaeche; fuer den Fall werden sie ersetzt und danach
        # wiederhergestellt.
        INSTANZ.frage(r"""
            foreach p {tick setMaxTick setInformation logError} {
                rename ::archive::$p ::archive::__probe_$p
            }
            proc ::archive::tick {args} {}
            proc ::archive::setMaxTick {args} {}
            proc ::archive::setInformation {args} {}
            proc ::archive::logError {msg detail} { lappend ::__probeLog $msg $detail }
            proc ::__probeName {n} { return $n }
            proc ::__probeZlib {ext} { return zlib }
            proc ::__probeRaw {ext} { return raw }
            set ::__probeLog {}
        """)
        self.ordner = tempfile.mkdtemp(prefix="scv-", dir=INSTANZ.heim)

    def tearDown(self):
        INSTANZ.frage(r"""
            foreach p {tick setMaxTick setInformation logError} {
                rename ::archive::$p {}
                rename ::archive::__probe_$p ::archive::$p
            }
        """)

    def schreiben(self, name, inhalt):
        pfad = os.path.join(self.ordner, name)
        with open(pfad, "wb") as f:
            f.write(inhalt)
        return pfad

    def entpacken(self, archiv, ziel):
        os.makedirs(ziel, exist_ok=True)
        return INSTANZ.frage(
            "::archive::unpack {%s} ::__probeName {} {%s}" % (archiv, ziel))

    def test_ein_gepacktes_archiv_ueberlebt_den_umlauf(self):
        """Gegenprobe: was packFiles schreibt, kommt byteweise zurueck --
        komprimiert und roh. Roh war unter Tcl 9 kaputt: der Kanal las die
        Daten als UTF-8 und brach am ersten fremden Byte ab."""
        quelle = os.path.join(self.ordner, "quelle")
        os.makedirs(quelle)
        daten = bytes(range(256)) * 64
        with open(os.path.join(quelle, "partien.bin"), "wb") as f:
            f.write(daten)

        for art in ("Zlib", "Raw"):
            with self.subTest(art=art):
                archiv = os.path.join(self.ordner, "%s.scv" % art)
                INSTANZ.frage(
                    "::archive::packFiles {%s} {%s} {partien.bin} {} ::__probe%s ::__probeName"
                    % (archiv, quelle, art))
                ziel = os.path.join(self.ordner, "ziel-" + art)
                self.assertEqual(self.entpacken(archiv, ziel), "1",
                                 INSTANZ.frage("set ::__probeLog"))
                with open(os.path.join(ziel, "partien.bin"), "rb") as f:
                    self.assertEqual(f.read(), daten)

    def test_kein_eintrag_verlaesst_den_zielordner(self):
        draussen = os.path.join(self.ordner, "draussen")
        umgelenkt = os.path.join(self.ordner, "umgelenkt")
        os.makedirs(draussen)
        os.makedirs(umgelenkt)
        archiv = self.schreiben("boese.scv", scv_archiv(
            [
                (["<FileName> ../flucht.txt", "<Size> 2"], b"aa"),
                (["<FileName> %s" % os.path.join(draussen, "absolut.txt"),
                  "<Size> 2"], b"bb"),
                (["<FileName> unter/ordner.txt", "<Size> 2"], b"cc"),
                (["<FileName> ..\\rueck.txt", "<Size> 2"], b"dd"),
            ],
            kopf=["<destDir> %s" % umgelenkt]))
        ziel = os.path.join(self.ordner, "ziel")

        self.assertEqual(self.entpacken(archiv, ziel), "1",
                         INSTANZ.frage("set ::__probeLog"))

        self.assertEqual(os.listdir(draussen), [])
        self.assertEqual(os.listdir(umgelenkt), [])
        self.assertFalse(os.path.exists(os.path.join(self.ordner, "flucht.txt")))
        self.assertEqual(
            sorted(os.listdir(ziel)),
            ["absolut.txt", "flucht.txt", "ordner.txt", "rueck.txt"])

        # inspect nennt dieselben Ziele wie unpack -- danach fragt
        # OpenArchive nach dem Ueberschreiben.
        namen = INSTANZ.frage(
            "set r {}; foreach e [lindex [::archive::inspect {%s} {%s}] 1] {"
            " foreach p $e { if {[lindex $p 0] eq {FileName}} { lappend r [lindex $p 1] } } };"
            " join $r \\n" % (archiv, ziel)).split("\n")
        self.assertEqual(namen, [os.path.join(ziel, n) for n in
                                 ("flucht.txt", "absolut.txt", "ordner.txt", "rueck.txt")])

    def test_unbrauchbare_eintraege_werden_abgewiesen(self):
        """Jeder Fall endet mit 0 und einer Meldung, und keiner haengt:
        frueher las die Kopfschleife hinter dem Dateiende ewig weiter,
        und eine negative Groesse sprang zurueck."""
        faelle = {
            "punktpunkt": [(["<FileName> ..", "<Size> 2"], b"aa")],
            "leer": [(["<FileName> unter/", "<Size> 2"], b"aa")],
            "ohnename": [(["<Size> 2"], b"aa")],
            "negativ": [(["<FileName> a.txt", "<Size> -20"], b"aa")],
            "keinezahl": [(["<FileName> a.txt", "<Size> [exit]"], b"aa")],
            "zugross": [(["<FileName> a.txt", "<Size> 99999"], b"aa")],
        }
        for name, eintraege in faelle.items():
            with self.subTest(fall=name):
                INSTANZ.frage("set ::__probeLog {}")
                archiv = self.schreiben(name + ".scv", scv_archiv(eintraege))
                ziel = os.path.join(self.ordner, "ziel-" + name)
                self.assertEqual(self.entpacken(archiv, ziel), "0")
                self.assertNotEqual(INSTANZ.frage("set ::__probeLog"), "")
                self.assertEqual(INSTANZ.frage(
                    "llength [::archive::inspect {%s} {%s}]" % (archiv, ziel)), "0")
                self.assertEqual(os.listdir(ziel), [])

        # Ohne Datenmarke endet die Datei mitten im Eintrag.
        abgebrochen = self.schreiben("abgebrochen.scv",
            b"iveArch\n<Format> sci\n<Type> single\n<-- H E A D -->\n<FileName> a.txt\n")
        ziel = os.path.join(self.ordner, "ziel-abgebrochen")
        self.assertEqual(self.entpacken(abgebrochen, ziel), "0")
        self.assertEqual(os.listdir(ziel), [])

    def test_openarchive_prueft_ob_die_datenbank_offen_ist(self):
        rumpf = INSTANZ.frage("info body ::application::database::OpenArchive")
        self.assertIn("contains?", rumpf)
        self.assertNotIn("TODO: check if already open",
                         INSTANZ.frage("info body ::application::database::openBase"))


#: Sechs Partien um die Stellung nach 1.e4 e5 2.Nf3 Nc6. A, B (ueber
#: Zugumstellung) und F erreichen sie in der Hauptvariante; C nie, E nur
#: mit vertauschten Springern, D nur in einer Variante.
STELLUNG_PGN = "".join(
    '[Event "%s"]\n[White "W"]\n[Black "S"]\n[Result "*"]\n\n%s *\n\n' % p
    for p in (
        ("A", "1. e4 e5 2. Nf3 Nc6 3. Bb5 a6"),
        ("B", "1. Nf3 Nc6 2. e4 e5 3. Bc4 Bc5"),
        ("C", "1. d4 d5 2. c4 e6"),
        ("D", "1. e4 c5 (1... e5 2. Nf3 Nc6 3. d4) 2. Nf3 d6"),
        ("E", "1. e4 e5 2. Nf3 Nf6 3. Nc3 Nc6"),
        ("F", "1. e4 e5 2. Nf3 Nc6 3. d4 exd4 4. Nxd4 Nxd4 5. Qxd4"),
    ))
STELLUNG_FEN = "r1bqkbnr/pppp1ppp/2n5/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R w KQkq - 2 3"


class TestStellungssuche(unittest.TestCase):
    """Die Lupe der Partienliste: Partien mit der Brettstellung.

    Geht den Weg der Oberflaeche -- Datenbank ueber openBase, Stellung
    ueber ::game::load -fen aufs Brett, dann TogglePositionFilter -- und
    liest die Treffer aus der Ansicht, die die Liste dabei zeigt. Die
    Stellung kommt aus Partie B, die sie ueber eine Zugumstellung
    erreicht: die Heimbauern-Signatur ist dann eine andere als bei A und
    F, und beide muessen trotzdem durch den Vorfilter kommen.

    D steht ausdruecklich *nicht* in der Erwartung. Die Decoder brechen
    die Suche ab, wenn die Hauptvariante die Bauernstruktur verliert, und
    sehen Varianten dann nicht mehr an -- die Suche gilt der
    Hauptvariante (db_search.h, SearchBoard).
    """

    TABELLE = ".application.nb.database.contents.games.twm.games.table"

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(STELLUNG_PGN)

    def test_findet_die_stellung_in_der_hauptvariante(self):
        ns = "::application::database::games::%s::Vars" % self.TABELLE
        for endung, _, _ in FORMATE:
            ziel = TestDatenbank.datei(self, "stellung", endung)
            with self.subTest(format=endung):
                TestDatenbank.anlegen(self, ziel)
                try:
                    TestDatenbank.importieren(self, ziel)
                finally:
                    INSTANZ.frage("::scidc::db::close {%s}" % ziel)
                try:
                    INSTANZ.frage(
                        "::application::database::openBase .application {%s} no" % ziel)
                    INSTANZ.frage(
                        "::game::load .application [::scidc::game::current] {%s} "
                        "-number 1 -fen {%s}" % (ziel, STELLUNG_FEN))
                    INSTANZ.frage(
                        "set %s(posfilter:on) 1; "
                        "::application::database::games::TogglePositionFilter %s"
                        % (ns, self.TABELLE))
                    treffer = INSTANZ.frage(
                        "set v [::application::database::games::View %s {%s} Normal]; "
                        "set r {}; "
                        "for {set i 0} {$i < [::scidc::view::count games {%s} Normal $v]} "
                        "{incr i} { lappend r [lindex [::scidc::db::get gameInfo $i $v {%s} Normal] 19] }; "
                        "list $v $r" % (self.TABELLE, ziel, ziel, ziel))
                    ansicht, namen = treffer.split(" ", 1)
                    self.assertNotEqual(ansicht, "0",
                                        "der Filter von Ansicht 0 kopiert ganze Datenbanken")
                    self.assertEqual(namen, "{A B F}")
                    # Ausschalten zeigt wieder alles, Ansicht 0 blieb unberuehrt
                    INSTANZ.frage(
                        "set %s(posfilter:on) 0; "
                        "::application::database::games::TogglePositionFilter %s"
                        % (ns, self.TABELLE))
                    self.assertEqual(INSTANZ.frage(
                        "::application::database::games::View %s {%s} Normal"
                        % (self.TABELLE, ziel)), "0")
                    self.assertEqual(INSTANZ.frage(
                        "::scidc::view::count games {%s} Normal 0" % ziel), "6")
                finally:
                    INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)


class TestNagUmlauf(unittest.TestCase):
    """Nicht-Standard-NAGs über PGN → SCI → PGN, zweimal.

    Der Schreiber gibt die eigenen Nummern aus (db_pgn_writer.cpp), der
    Leser bildet Scids und ChessPads Nummern darauf ab (nag::map): $201
    und $220 werden zum Diagramm $155, $156 (Diagramm von Schwarz) und
    $173 (Raum) bleiben. Der zweite Umlauf muss den ersten genau treffen.
    """

    PGN = """[Event "N"]
[Site "?"]
[Date "2026.12.08"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 $156 $173 $160 e5 $201 2. Nf3 $220 Nc6 $140 *
"""

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)

    def umlauf(self, quelle, runde):
        ziel = TestDatenbank.datei(self, "nag%d" % runde, "sci")
        aus = TestDatenbank.datei(self, "nag%d" % runde, "pgn")
        TestDatenbank.anlegen(self, ziel)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, quelle))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            self.assertEqual(INSTANZ.frage(
                "::scidc::view::export {%s} Normal 0 {%s} 0 0 utf-8 0 {} {} "
                "::probeProgress {} ::probeLog {}" % (ziel, aus)), "1 0")
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)
        with open(aus, encoding="utf-8") as f:
            return [z for z in f.read().splitlines() if z.startswith("1.")]

    def test_eigene_nummern_bleiben_fremde_werden_abgebildet(self):
        erwartet = ["1.e4 $156 $173 $160 e5 $155 2.Nf3 $155 Nc6 $140 *"]
        erst = self.umlauf(self.pgn, 1)
        self.assertEqual(erst, erwartet)
        self.assertEqual(self.umlauf(TestDatenbank.datei(self, "nag1", "pgn"), 2), erwartet)


class TestSprachauswahl(unittest.TestCase):
    """Export nach SCI und SI4 mit Sprachauswahl (seit 26.12.12-b6).

    Bis b5 kam die Menge der benutzten Sprachen aus dem SCI-Decoder leer
    beim Consumer an -- mstl::vector verschob *this statt des Arguments.
    Mit einer Sprachauswahl fielen dadurch *alle* Kommentare weg. Der
    Rueckfall auf eine nicht bevorzugte Sprache ({fr 1} {en 0}) griff
    ausserdem nie: dort stand "< empty()" statt "< size()".
    Gemessen wird ueber das Ziel und dessen Rueckexport ohne Auswahl.

    Bis b6 reichte der PGN-Export die Auswahl nicht weiter
    (View::exportGames gab sie nur an SCI/SI3/SI4) -- jede Auswahl lieferte
    dort alle Sprachen. Seit b7 gilt sie auch fuer PGN (test_pgn_ziel).
    """

    PGN = """[Event "L"]
[Site "?"]
[Date "2026.12.12"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 { <de> Hallo <en> Hello} e5 { <de> Gut} *
"""

    ERWARTET = {
        "{* 1}": "1.e4 {<de> Hallo <en> Hello} 1...e5 {<de> Gut} *",
        "{de 1}": "1.e4 {Hallo} 1...e5 {Gut} *",
        "{en 1}": "1.e4 {Hello} 1...e5 *",
        "{fr 1} {en 0}": "1.e4 {Hello} 1...e5 *",
    }

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)

    def test_auswahl_je_zielformat(self):
        quelle = TestDatenbank.datei(self, "sprachen", "sci")
        TestDatenbank.anlegen(self, quelle)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (quelle, self.pgn))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % quelle)

        INSTANZ.frage("::application::database::openBase .application {%s} no" % quelle)
        try:
            n = 0
            for endung in ("sci", "si4"):
                for auswahl, erwartet in self.ERWARTET.items():
                    n += 1
                    with self.subTest(endung=endung, auswahl=auswahl):
                        ziel = TestDatenbank.datei(self, "sprache%d" % n, endung)
                        aus = TestDatenbank.datei(self, "sprache%d" % n, "pgn")
                        self.assertEqual(INSTANZ.frage(
                            "::scidc::view::export {%s} Normal 0 {%s} 3 0 utf-8 0 {} {%s} "
                            "::probeProgress {} ::probeLog {}" % (quelle, ziel, auswahl)), "1 0")
                        INSTANZ.frage("::application::database::openBase .application {%s} no"
                                      % ziel)
                        try:
                            INSTANZ.frage(
                                "::scidc::view::export {%s} Normal 0 {%s} 3 0 utf-8 0 {} {} "
                                "::probeProgress {} ::probeLog {}" % (ziel, aus))
                        finally:
                            INSTANZ.roh("::application::database::closeBase .application {%s}"
                                        % ziel)
                        with open(aus, encoding="utf-8") as f:
                            zeilen = [z for z in f.read().splitlines() if z.startswith("1.")]
                        self.assertEqual(zeilen, [erwartet])
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % quelle)

    def test_pgn_ziel(self):
        quelle = TestDatenbank.datei(self, "sprachenp", "sci")
        TestDatenbank.anlegen(self, quelle)
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (quelle, self.pgn))
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % quelle)

        INSTANZ.frage("::application::database::openBase .application {%s} no" % quelle)
        try:
            for n, (auswahl, erwartet) in enumerate(self.ERWARTET.items()):
                with self.subTest(auswahl=auswahl):
                    aus = TestDatenbank.datei(self, "sprachep%d" % n, "pgn")
                    self.assertEqual(INSTANZ.frage(
                        "::scidc::view::export {%s} Normal 0 {%s} 3 0 utf-8 0 {} {%s} "
                        "::probeProgress {} ::probeLog {}" % (quelle, aus, auswahl)), "1 0")
                    with open(aus, encoding="utf-8") as f:
                        zeilen = [z for z in f.read().splitlines() if z.startswith("1.")]
                    self.assertEqual(zeilen, [erwartet])
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % quelle)


class TestSvgVerlauf(unittest.TestCase):
    """Zwei Verlaeufe in einer SVG-Datei (seit 26.12.12-b6).

    svg_parser.cpp setzt den Verlauf nach jedem </linearGradient> mit
    "m_gradient = gradient()" zurueck. Das war bis b5 wirkungslos (die
    Verschiebe-Zuweisung von mstl::vector tat nichts): jeder weitere
    Verlauf erbte die Farbstopps der vorigen, das blaue Rechteck wurde rot.
    """

    SVG = ('<svg xmlns="http://www.w3.org/2000/svg" width="20" height="20" '
           'viewBox="0 0 20 20"><defs>'
           '<linearGradient id="r" x1="0" y1="0" x2="1" y2="0">'
           '<stop offset="0" stop-color="#ff0000"/><stop offset="1" stop-color="#ff0000"/>'
           '</linearGradient>'
           '<linearGradient id="b" x1="0" y1="0" x2="1" y2="0">'
           '<stop offset="0" stop-color="#0000ff"/><stop offset="1" stop-color="#0000ff"/>'
           '</linearGradient>'
           '</defs><rect x="0" y="0" width="20" height="20" fill="url(#b)"/></svg>')

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

    def test_zweiter_verlauf_hat_eigene_farben(self):
        try:
            self.assertEqual(INSTANZ.frage(
                "set ::svgProbe {%s}; "
                "image create photo ::svgProbeImg -width 20 -height 20; "
                "::scidc::tk::image create ::svgProbe ::svgProbeImg; "
                "list [::svgProbeImg get 3 10] [::svgProbeImg get 16 10]" % self.SVG),
                "{0 0 255} {0 0 255}")
        finally:
            INSTANZ.roh("catch {image delete ::svgProbeImg}; unset -nocomplain ::svgProbe")


class TestSvgRundeEcken(unittest.TestCase):
    """<rect> mit rx/ry (seit 26.12.19-b14).

    Bis dahin meldete svg_parser.cpp "rx not implemented" und zeichnete
    eckig: die Ecke war voll gedeckt wie die Mitte. Gemessen wird die
    Deckung (Alpha) an (0,0) und (1,1); <rect rx="10"> und <circle r="10">
    ergeben Pixel fuer Pixel dasselbe Bild.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

    def deckung(self, attrs):
        svg = ('<svg xmlns="http://www.w3.org/2000/svg" width="20" height="20" '
               'viewBox="0 0 20 20"><rect x="0" y="0" width="20" height="20" '
               'fill="#ff0000" %s/></svg>' % attrs)
        try:
            text = INSTANZ.frage(
                "set ::svgProbe {%s}; "
                "image create photo ::svgProbeImg -width 20 -height 20; "
                "::scidc::tk::image create ::svgProbe ::svgProbeImg; "
                "lmap p {{0 0} {1 1} {10 10}} "
                "{lindex [::svgProbeImg get {*}$p -withalpha] 3}" % svg)
            return [int(v) for v in text.split()]
        finally:
            INSTANZ.roh("catch {image delete ::svgProbeImg}; unset -nocomplain ::svgProbe")

    def gerundet(self, attrs):
        ecke, innen, mitte = self.deckung(attrs)
        self.assertEqual(ecke, 0, attrs)
        self.assertLess(innen, 255, attrs)
        self.assertEqual(mitte, 255, attrs)

    def test_ohne_radius_eckig(self):
        self.assertEqual(self.deckung(""), [255, 255, 255])

    def test_rx_rundet_die_ecken(self):
        self.gerundet('rx="6"')

    def test_ry_allein_gilt_fuer_beide(self):
        self.gerundet('ry="6"')

    def test_zu_grosser_radius_wird_begrenzt(self):
        # rx=50 wird auf 10 begrenzt: Ecke bis (3,3) frei
        self.gerundet('rx="50" ry="50"')
        self.assertEqual(self.deckung('rx="50"')[1], 0)


class TestEngineKommentare(unittest.TestCase):
    """Kommentare aus Engine-Turnieren (Arena, CCRL) werden zu Zuginfos.

    "(Rd6) +1.85/17 88s": Bewertung mit Tiefe und Zeit gehen in [%eval]
    und [%emt], der vorhergesagte Zug bleibt Kommentar. Bis 26.12.08-b3
    blieb alles Kommentar, sobald ein Zug in SAN davorstand, Text dazwischen
    oder Matt ("+M5/20"). Verlangt werden genau zwei Nachkommastellen, damit
    "+1/2 reicht" oder "+0.5/10" Kommentare bleiben.

    Dazu der Export: die Zeittabelle einer Engine-Partie hält je Zug einen
    Platz für jede Art Zuginfo; bis 26.12.08-b3 schrieb der PGN-Export jeden
    leeren Platz als "{}".
    """

    PGN = """[Event "E"]
[Site "?"]
[Date "2026.12.08"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 {(e7e5) +0.31/15 12s} e5 {(Ng1f3) -0.25/16 9s} 2. Nf3 {(Rd6) +1.85/17 88s} Nc6 {(Kc3) Draw accepted +0.00/18 510s} 3. Bb5 {+M5/20 3s} a6 {-0.40/14} 4. Ba4 {+1/2 reicht} b5 {Draw accepted +0.00/18 510s} 5. Bb3 {+0.31/15 12s} Nf6 {Weiss steht +0.5/10} *
"""

    ERWARTET = (
        "1.e4 {(e7e5)} {[%eval 15:+0.31]} {[%emt 12.0]} "
        "1...e5 {(Ng1f3)} {[%eval 16:-0.25]} {[%emt 9.0]} "
        "2.Nf3 {(Rd6)} {[%eval 17:+1.85]} {[%emt 88.0]} "
        "2...Nc6 {(Kc3) Draw accepted} {[%eval 18:+0.00]} {[%emt 510.0]} "
        "3.Bb5 {[%eval 20:+M5]} {[%emt 3.0]} a6 {[%eval 14:-0.40]} "
        "4.Ba4 {+1/2 reicht} "
        "4...b5 {Draw accepted} {[%eval 18:+0.00]} {[%emt 510.0]} "
        "5.Bb3 {[%eval 15:+0.31]} {[%emt 12.0]} "
        "Nf6 {Weiss steht +0.5/10} *")

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)

    def test_bewertung_und_zeit_werden_zuginfos(self):
        ziel = TestDatenbank.datei(self, "engine", "sci")
        aus = TestDatenbank.datei(self, "engine", "pgn")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            # 15: Varianten, Kommentare, Anmerkungen, Zuginfos
            self.assertEqual(INSTANZ.frage(
                "::scidc::view::export {%s} Normal 0 {%s} 15 0 utf-8 0 {} {} "
                "::probeProgress {} ::probeLog {}" % (ziel, aus)), "1 0")
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)
        with open(aus, encoding="utf-8") as f:
            zuege = " ".join(f.read().split("\n\n", 1)[1].split())
        self.assertEqual(zuege, self.ERWARTET)


class TestExportProtokoll(unittest.TestCase):
    """Meldungen beim Exportieren (db_database.cpp exportGames, tcl_log.cpp)
    und das Zielformat im Exportdialog (export.tcl).

    Nach 40 ungültigen Runden (Scid -> Scidb) kam bis 26.12.08-b4 für jede
    weitere Partie "maximal warning count exceeded", obwohl der Text
    verspricht, dass danach keine mehr kommen. Der Dialog bot "Scid" auch
    für eine Crazyhouse-Datenbank an; Scid nimmt nur Normal und
    Three-Check auf, der Export endete mit einer Vorbedingungsverletzung."""

    PARTIE = """[Event "E"]
[Site "S"]
[Date "2026.12.08"]
[Round "%s"]
[White "A"]
[Black "B"]
[Result "*"]
%s
1. e4 *

"""

    def setUp(self):
        TestDatenbank.setUp(self)

    def schreiben(self, runden, variante=""):
        zusatz = '[Variant "%s"]\n' % variante if variante else ""
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write("".join(self.PARTIE % (r, zusatz) for r in runden))

    def test_rundenwarnung_nur_bis_zur_grenze(self):
        self.schreiben("x%d" % i for i in range(60))
        quelle = TestDatenbank.datei(self, "runde", "si4")
        ziel = TestDatenbank.datei(self, "runde_aus", "sci")
        TestDatenbank.anlegen(self, quelle)
        try:
            TestDatenbank.importieren(self, quelle)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % quelle)
        INSTANZ.frage("set ::probeZeilen {}; "
                      "proc ::probeSammle {unused args} { lappend ::probeZeilen $args; return 0 }")
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % quelle)
            self.assertEqual(INSTANZ.frage(
                "::scidc::view::export {%s} Normal 0 {%s} 0 0 utf-8 0 {} {} "
                "::probeProgress {} ::probeSammle {}" % (quelle, ziel)), "60 0")
            arten = INSTANZ.frage("lmap z $::probeZeilen {lindex $z 0 1}").split()
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % quelle)
            INSTANZ.frage("unset -nocomplain ::probeZeilen")
        self.assertEqual(arten, ["InvalidRoundTag"] * 40 + ["MaximalWarningCountExceeded"])

    def test_scid_nur_fuer_normal_und_dreischach(self):
        self.schreiben(["1", "2"], "Crazyhouse")
        quelle = TestDatenbank.datei(self, "zh", "sci")
        INSTANZ.frage("::scidc::db::new {%s} Crazyhouse 0" % quelle)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (quelle, quelle))
        try:
            TestDatenbank.importieren(self, quelle)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % quelle)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % quelle)
            # Normal (alle drei Formate) prueft test_export_kennt_nur_noch_scidb_scid_pgn;
            # hier gibt es keine Normal-Partien, der Dialog ginge gar nicht auf.
            INSTANZ.frage("after 0 {::export::open .application -base {%s} -variant Crazyhouse "
                          "-extension sci -name zh -view 0}" % quelle)
            for _ in range(50):
                if INSTANZ.frage("expr {[winfo exists .application.export] "
                                 "&& [winfo ismapped .application.export]}") == "1":
                    break
                time.sleep(0.1)
            else:
                self.fail("Exportdialog erscheint nicht")
            typen = INSTANZ.frage("set ::export::Values(Types)")
            INSTANZ.frage("catch {destroy .application.export}; update")
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % quelle)
        self.assertEqual(typen, "scidb pgn")


class TestBrowserAbmeldung(unittest.TestCase):
    """Partiebrowser schliessen (browser.tcl, Destroy). gameData blieb bis
    26.12.08-b5 nach jedem Schliessen bei der Datenbank angemeldet. Gemessen
    wird über die Warnung, die ::scidc::db::unsubscribe für einen nicht
    (mehr) angemeldeten Rückruf auf stderr schreibt: nach dem Schliessen muss
    sie für gameData kommen -- wie für gameInfo, das immer abgemeldet wurde."""

    def setUp(self):
        TestDatenbank.setUp(self)

    def test_schliessen_meldet_alles_ab(self):
        ziel = TestDatenbank.datei(self, "browser", "sci")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            vorher = set(INSTANZ.frage(
                "lsearch -all -inline [winfo children .application] *browser*").split())
            INSTANZ.frage("set info [::scidc::db::get gameInfo 0 0 {%s} Normal]; "
                          "::browser::open .application {%s} Normal $info 0 0; update"
                          % (ziel, ziel))
            neu = set(INSTANZ.frage(
                "lsearch -all -inline [winfo children .application] *browser*").split()) - vorher
            self.assertEqual(len(neu), 1, neu)
            dlg = neu.pop()
            position = dlg.replace(".application.browser", "")
            INSTANZ.frage("destroy %s; update" % dlg)

            for art, proc in (("gameInfo", "UpdateInfo"), ("gameData", "UpdateData")):
                stand = len(INSTANZ.ausgabe())
                INSTANZ.frage("::scidc::db::unsubscribe %s [list ::browser::%s %s]"
                              % (art, proc, position))
                self.assertIn("unsubscribe failed", INSTANZ.ausgabe()[stand:],
                              "%s nach dem Schliessen noch angemeldet" % art)
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)


class TestListenSpaltenbreite(unittest.TestCase):
    """Spalten einer tlistbox mit Breite in Zeichen (tlistbox.tcl,
    FontChanged). Bis 26.12.08-b5 blieb die beim Anlegen errechnete Breite
    stehen; nach einer Schriftvergrößerung passte "2850" nicht mehr in die
    Elo-Spalte des wiederverwendeten Speicherdialogs (save-replace.tcl)."""

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        self.groesse = INSTANZ.frage("font configure TkTextFont -size")

    def tearDown(self):
        INSTANZ.frage("catch {destroy .probeLb}; font configure TkTextFont -size %s; update"
                      % self.groesse)

    def test_elo_spalte_waechst_mit_der_schrift(self):
        INSTANZ.frage("toplevel .probeLb; pack [tlistbox .probeLb.lb -height 3 -borderwidth 0]; "
                      ".probeLb.lb addcol text -id elo -width 4 -justify right; update")
        t = ".probeLb.lb.__tlistbox__"
        for groesse in (-20, -26):
            INSTANZ.frage("font configure TkTextFont -size %d; update" % groesse)
            text = int(INSTANZ.frage("font measure TkTextFont 2850"))
            spalte = int(INSTANZ.frage("%s column cget elo -width" % t))
            self.assertGreater(spalte, text, "Groesse %d" % groesse)


class TestTurnierUrl(unittest.TestCase):
    """"URL öffnen" im Kontextmenü eines Turniers (eventtable.tcl,
    popupMenu/GetSite). Bis 26.12.08-b4 las GetSite den Turniernamen statt
    des Orts, der Eintrag erschien nie; aus Partieleiste und Browser kommt
    eine Partie, die als Zeile der Turnierliste gelesen wurde. Gemessen
    wird nur, ob der Eintrag da ist und wohin er zeigt -- geöffnet wird
    nichts."""

    URL = "https://lichess.org/abcd1234"
    PGN = """[Event "Rated Blitz game"]
[Site "%s"]
[Date "2026.12.08"]
[Round "-"]
[White "A"]
[Black "B"]
[Result "1-0"]

1. e4 e5 1-0

[Event "Open"]
[Site "Berlin GER"]
[Date "2026.12.08"]
[Round "1"]
[White "C"]
[Black "D"]
[Result "0-1"]

1. d4 d5 0-1
""" % URL

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)

    def eintraege(self, ziel, index, quelle):
        INSTANZ.frage("destroy .probeMenu; menu .probeMenu")
        try:
            INSTANZ.frage("::eventtable::popupMenu .application .probeMenu {%s} Normal %s %d %s"
                          % (ziel, "0" if quelle == "game" else "-1", index, quelle))
            return INSTANZ.frage(
                "set r {}; for {set i 0} {$i <= [.probeMenu index end]} {incr i} "
                "{ if {[string match *$::engine::mc::OpenUrl [.probeMenu entrycget $i -label]]} "
                "{ lappend r [.probeMenu entrycget $i -command] } }; set r")
        finally:
            INSTANZ.frage("destroy .probeMenu")

    def test_url_nur_beim_turnier_mit_weblink(self):
        ziel = TestDatenbank.datei(self, "url", "sci")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            for quelle in ("event", "game"):
                treffer = []
                for index in (0, 1):
                    eintrag = self.eintraege(ziel, index, quelle)
                    if eintrag:
                        self.assertIn(self.URL, eintrag, quelle)
                        treffer.append(index)
                # Turniere: 0 ist "Open" (sortiert), Partien: 0 ist Lichess.
                self.assertEqual(treffer, [1] if quelle == "event" else [0], quelle)
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)


class TestTwmAndocken(unittest.TestCase):
    """Ein schwebendes Fenster, das wieder angedockt wird (tk_twm.cpp,
    Node::unfloat). "fullscreen" wird mit set! am Rahmen im Metarahmen
    gesetzt, unfloat setzte es bis 26.12.08-b3 nur am Metarahmen zurück:
    der angedockte Rahmen behielt "fullscreen 1", es ging ins Layout und
    kam beim nächsten Abdocken wieder mit."""

    TWM = ".application.nb.board"

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        if INSTANZ.frage("%s floats" % self.TWM):
            raise unittest.SkipTest("es schwebt schon ein Fenster")
        self.reiter = INSTANZ.frage(".application.nb select")

    def tearDown(self):
        for tl in INSTANZ.frage("%s floats" % self.TWM).split():
            INSTANZ.roh("::twm::Dock %s %s; update" % (self.TWM, tl))
        INSTANZ.roh(".application.nb select %s; update" % self.reiter)

    def abdocken(self):
        ok, text = INSTANZ.roh(
            "::twm::Undock %s [%s leaf tree]; update; %s floats"
            % (self.TWM, self.TWM, self.TWM))
        self.assertTrue(ok, text)
        self.assertEqual(len(text.split()), 1, text)
        return text

    def test_fullscreen_bleibt_nicht_am_angedockten_rahmen(self):
        INSTANZ.frage(".application.nb select %s; update" % self.TWM)
        tl = self.abdocken()
        self.assertEqual(INSTANZ.frage(
            "%s set! %s fullscreen 1; %s get! %s fullscreen"
            % (self.TWM, tl, self.TWM, tl)), "1")
        ok, text = INSTANZ.roh("::twm::Dock %s %s; update; %s floats"
                               % (self.TWM, tl, self.TWM))
        self.assertTrue(ok, text)
        self.assertEqual(text, "")

        self.assertEqual(INSTANZ.frage(
            "%s get! [%s leaf tree] fullscreen 0" % (self.TWM, self.TWM)), "0")
        self.assertNotIn("fullscreen", INSTANZ.frage("%s inspect" % self.TWM))

        tl = self.abdocken()
        self.assertEqual(INSTANZ.frage(
            "%s get! %s fullscreen 0" % (self.TWM, tl)), "0")

    def test_verschmelzen_geht_nicht_als_eintrag_ins_layout(self):
        """Node::updateHeader setzt m_amalgamate zurueck, wenn ein Rahmen
        nicht mehr verschmolzen werden kann; bis 26.12.09-b4 blieb
        "amalgamate 1" in der Attributliste und damit im Layout stehen.
        Aufbau: "games" und "tree" uebereinander in einem Reiter des
        Reiterfensters, "games" verschmolzen, dann "tree" abgedockt."""
        T = self.TWM
        INSTANZ.frage(".application.nb select %s; update" % T)
        vorher = INSTANZ.frage("%s inspect" % T)
        # Die Maße wechseln mit der Fenstergröße; ersetzt wird der Aufbau.
        mw = re.search(r"multiwindow \{\} \{(frame editor \{[^{}]*\{[^{}]*\}\}) "
                       r"(frame games \{[^{}]*\{[^{}]*\}\})\}", vorher)
        tr = re.search(r" panedwindow \{-orient horizontal\} \{"
                       r"(frame tree \{[^{}]*\{[^{}]*\}\}) ", vorher)
        if not mw or not tr:
            self.skipTest("Brett-Layout weicht vom Vorgabelayout ab")
        neu = (vorher[:mw.start()]
               + "multiwindow {} {%s panedwindow {-orient vertical} {%s %s}}"
               % (mw.group(1), mw.group(2), tr.group(1))
               + vorher[mw.end():tr.start()]
               + " panedwindow {-orient horizontal} {"
               + vorher[tr.end():])
        try:
            ok, text = INSTANZ.roh("%s load {%s}; update" % (T, neu))
            self.assertTrue(ok, text)
            games = INSTANZ.frage("%s leaf games" % T)
            self.assertEqual(INSTANZ.frage("%s amalgamatable %s" % (T, games)), "1")
            INSTANZ.frage("%s amalgamate %s; update" % (T, games))
            self.assertEqual(INSTANZ.frage("%s get! %s amalgamate 0" % (T, games)), "1")

            INSTANZ.frage("::twm::Undock %s [%s leaf tree]; update" % (T, T))
            self.assertEqual(INSTANZ.frage("%s amalgamatable %s" % (T, games)), "0")
            self.assertEqual(INSTANZ.frage("%s get! %s amalgamate 0" % (T, games)), "0")
            self.assertNotIn("amalgamate 1", INSTANZ.frage("%s inspect" % T),
                             "das Layout sagt noch verschmolzen")
        finally:
            for tl in INSTANZ.frage("%s floats" % T).split():
                INSTANZ.roh("::twm::Dock %s %s; update" % (T, tl))
            INSTANZ.roh("%s load {%s}; update" % (T, vorher))


class TestOrtUndLand(unittest.TestCase):
    """Verwechselte Ländercodes beim Einlesen (db_reader.cpp, checkCountry).

    MON (Monaco) steht oft für die Mongolei (MGL). Korrigiert wird, wenn der
    Ort zur Mongolei gehört und nicht zu Monaco. Bis 26.12.08-b2 fand
    Site::searchSite nur den ganzen Ortsnamen: "Ulaanbaatar Open" blieb
    Monaco. Jetzt gewinnt die längste bekannte Wortfolge; Monte Carlo
    bleibt in beiden Schreibweisen Monaco.
    """

    PGN = """[Event "M1"]
[Site "Ulaanbaatar MON"]
[Date "2026.12.08"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 *

[Event "M2"]
[Site "Ulaanbaatar Open MON"]
[Date "2026.12.08"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 *

[Event "M3"]
[Site "Monte Carlo MON"]
[Date "2026.12.08"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 *

[Event "M4"]
[Site "Monte Carlo Rapid MON"]
[Date "2026.12.08"]
[Round "1"]
[White "W"]
[Black "S"]
[Result "*"]

1. e4 *
"""

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)

    def test_ortsname_mit_zusatz_berichtigt_den_laendercode(self):
        ziel = TestDatenbank.datei(self, "orte", "sci")
        aus = TestDatenbank.datei(self, "orte", "pgn")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            self.assertEqual(INSTANZ.frage(
                "::scidc::view::export {%s} Normal 0 {%s} 0 0 utf-8 0 {} {} "
                "::probeProgress {} ::probeLog {}" % (ziel, aus)), "4 0")
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)
        with open(aus, encoding="utf-8") as f:
            land = re.findall(r'\[EventCountry "([A-Z]+)"\]', f.read())
        self.assertEqual(land, ["MGL", "MGL", "MNC", "MNC"])


class TestSuchabfrage(unittest.TestCase):
    """::scidc::view::search mit den Abfrageköpfen, die buildSearch kennt.

    Die Oberfläche schickt nur player, event, gameevent, site und
    annotator. AND, OR, REMOVE, RESET und NULL sind nicht umgesetzt und
    scheiterten bis 26.12.08-b1 ohne jede Meldung; NOT mit ungültiger
    Unterabfrage gab einen Nullzeiger an SearchOpNot (Vorbedingung
    db_search.cpp:47, mit -DNREQ ein Absturz).
    """

    def setUp(self):
        TestDatenbank.setUp(self)

    def test_koepfe_melden_sich_und_not_prueft_die_unterabfrage(self):
        ziel = TestDatenbank.datei(self, "suche", "sci")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        try:
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            v = INSTANZ.frage(
                "::scidc::view::new {%s} Normal unused unused unused unused unused slave" % ziel)

            def suche(abfrage):
                return INSTANZ.roh(
                    "::scidc::view::search {%s} Normal %s null none {%s}" % (ziel, v, abfrage))

            def zahl():
                return INSTANZ.frage("::scidc::view::count games {%s} Normal %s" % (ziel, v))

            vorher = len(INSTANZ.ausgabe())

            # Beide Spieler stehen in beiden Partien.
            self.assertEqual(suche("player 0"), (True, ""))
            self.assertEqual(zahl(), "2")
            self.assertEqual(suche("NOT {player 0}"), (True, ""))
            self.assertEqual(zahl(), "0")

            for kopf in ("AND", "OR", "REMOVE", "RESET", "NULL"):
                with self.subTest(kopf=kopf):
                    self.assertEqual(
                        suche("%s {player 0} {player 0}" % kopf),
                        (False, "::scidc::view::search %s: not implemented" % kopf))

            self.assertEqual(
                suche("NOT {AND {player 0} {player 0}}"),
                (False, "::scidc::view::search AND: not implemented"))
            self.assertNotIn("precondition", INSTANZ.ausgabe()[vorher:])
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)


class TestKommentareditor(unittest.TestCase):
    """Der Kommentareditor (comment.tcl).

    Bis 26.12.07-b9 liess er sich unter Tcl 9 gar nicht oeffnen: "open"
    las $icon::iconClear, und Tcl 9 loest einen relativ qualifizierten
    Namen nur noch im aktuellen Namensraum auf -- dort gibt es
    ::comment::icon, aber kein iconClear. Tcl 8 fiel noch auf ::icon
    zurueck. Der Editor ist modal, er wird deshalb ueber "after" geoeffnet.
    """

    def setUp(self):
        TestDatenbank.setUp(self)
        self.ziel = TestDatenbank.datei(self, "kommentar", "sci")
        TestDatenbank.anlegen(self, self.ziel)
        try:
            TestDatenbank.importieren(self, self.ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % self.ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % self.ziel)
        INSTANZ.frage("::game::load .application [::scidc::game::current] {%s} -number 0"
                      % self.ziel)
        INSTANZ.frage("::scidc::game::go [::scidc::game::current] ply 1; update")
        INSTANZ.frage("after 0 {::comment::open .application after xx}")
        ende = time.time() + 10
        while time.time() < ende:
            if INSTANZ.frage("winfo exists .application.__comment__") == "1":
                break
            time.sleep(0.1)

    def tearDown(self):
        INSTANZ.roh("destroy .application.__comment__")
        INSTANZ.roh("::scidc::game::go [::scidc::game::current] start")
        INSTANZ.roh("::application::database::closeBase .application {%s}" % self.ziel)

    def test_editor_oeffnet_und_erkennt_emoticons_beim_einfuegen(self):
        """Seit b9 erkennt das Einfuegen Emoticons wie das Laden eines
        Kommentars; vorher blieb ":-)" Text. Dazu DumpToComment: ein
        Emoticon zaehlt als Element, aus "gut :-)" wurde vorher "gut:-)"."""
        # Das Fenster entsteht vor dem Absturz, die Knoepfe danach.
        self.assertEqual(INSTANZ.frage(
            "winfo exists .application.__comment__.top.buttons.clear"), "1",
            "der Kommentareditor oeffnet nicht")
        w = INSTANZ.frage("string cat $::comment::Vars(widget:text:xx) .text")
        # Bilder im Editor, und was daraus beim Uebernehmen wird. Vorher stand
        # ":-)" im Editor als Text (DumpToComment erkennt es erst danach), und
        # ein echtes Bild am Ende kostete das Leerzeichen davor.
        for text, bilder, erwartet in (
            ("gut :-)", 1, "{str {gut }} {emo :-)}"),
            ("  vorn ;-) weiter", 1, "{str {vorn }} {emo {;-)}} {str { weiter}}"),
            ("kein Emoticon", 0, "{str {kein Emoticon}}"),
        ):
            with self.subTest(text=text):
                INSTANZ.frage("%s delete 1.0 end; ::comment::PasteText %s {%s}" % (w, w, text))
                self.assertEqual(INSTANZ.frage(
                    "llength [%s dump -image 1.0 end]" % w), str(3 * bilder))
                self.assertEqual(INSTANZ.frage(
                    "::comment::DumpToComment [%s dump -tag -image -text 1.0 end]" % w),
                    erwartet)

        # Der Hilfe-Knopf legt ueber ::mc::stripped eine Schreibspur auf
        # ::widget::mc::Label(help), die das Schliessen ueberdauert. Bis b9
        # scheiterte danach jeder Sprachwechsel ("variable is array").
        INSTANZ.frage("destroy .application.__comment__; update")
        INSTANZ.frage("::mc::setLang de")
        INSTANZ.frage("::mc::setLang en")


class TestSymbolverweise(unittest.TestCase):
    """Kein Rumpf einer Prozedur liest eine relativ qualifizierte Variable
    ($icon::..., $mc::..., ...), die es in ihrem Namensraum nicht gibt.
    Tcl 9 loest solche Namen nur noch im aktuellen Namensraum auf, Tcl 8
    fiel auf den globalen zurueck (siehe TestKommentareditor) -- Befehle
    fallen weiterhin zurueck, nachgemessen mit tclsh 9.0.4, darum nur
    Variablen. Gemessen wird in der laufenden Instanz, nicht am Quelltext:
    dort ist der Namensraum jeder Prozedur bekannt. Importierte Prozeduren
    laufen im Namensraum ihres Ursprungs (namespace origin).

    Bis 26.12.07-b10 rot an zwei weiteren Stellen: ::import::makeLog las
    $mc::VariantName (gemeint ::mc::), ::font::installChessBaseFonts einen
    Text, den es nirgends gab."""

    # Prozeduren, die ihre Variablen selbst erst bei Bedarf anlegen
    BEI_BEDARF = {
        "::fsbox::bookmarks::Build", "::fsbox::filelist::Build",
        # legt icon::16x16::filesystem ueber "variable" in fsbox.tcl an
        "::fsbox::fsbox",
    }

    def test_alle_relativen_variablen_sind_aufloesbar(self):
        INSTANZ.frage(r"""
            proc ::__probeWalk {ns} {
                set r [list $ns]
                foreach c [namespace children $ns] { lappend r {*}[::__probeWalk $c] }
                return $r
            }""")
        try:
            treffer = INSTANZ.frage(r"""
                set out {}
                foreach ns [::__probeWalk ::] {
                    foreach p [namespace eval $ns {::info procs}] {
                        set full [string trimright $ns :]::$p
                        set origin [namespace origin $full]
                        if {$origin ne $full} continue
                        if {[catch {::info body $full} body]} continue
                        foreach {m v} [regexp -all -inline {\$\{?((?:[A-Za-z0-9_]+::)+[A-Za-z0-9_]+)} $body] {
                            if {![namespace eval $ns [list ::info exists $v]]
                                && ![namespace eval $ns [list ::array exists $v]]} {
                                lappend out [list $full $v]
                            }
                        }
                    }
                }
                lsort -unique $out""")
        finally:
            INSTANZ.frage("rename ::__probeWalk {}")
        fehlt = [t for t in re.findall(r"\{(\S+) (\S+)\}", treffer)
                 if t[0] not in self.BEI_BEDARF]
        self.assertEqual(fehlt, [])

    # Tks eigener Bibliothekscode (::tk::print legt dlg:: erst beim Drucken an)
    FREMD = ("::tk::", "::ttk::", "::tcl::", "::msgcat::", "::oo::")

    def test_zugriffe_ohne_dollar_sind_aufloesbar(self):
        """Dieselbe Pruefung fuer Zugriffe ohne $: [set a::b], info exists,
        array names/get/size/exists -- gelesen wird im Namensraum der
        Prozedur. Ein Name mit veraenderlichem Ende (a::b::$x) wird am
        Namensraum a::b gemessen. Schreibzugriffe (set/lappend/append/incr/
        array set/unset) brauchen den Elternnamensraum. Bis b11 rot:
        ::application::database::LogCopyDb fragte "info exists
        import::mc::$code" -- unter Tcl 9 immer 0. Die Prozedur hatte keinen
        Aufrufer (benutzt wird die in database-switcher.tcl) und ist entfernt."""
        INSTANZ.frage(r"""
            proc ::__probeWalk {ns} {
                set r [list $ns]
                foreach c [namespace children $ns] { lappend r {*}[::__probeWalk $c] }
                return $r
            }""")
        try:
            treffer = INSTANZ.frage(r"""
                set N {(?:[A-Za-z0-9_]+::)+[A-Za-z0-9_]+}
                set R [list \
                    read   [format {\[set (%s)()\]} $N] \
                    exists [format {info exists (%s)(::\$)?} $N] \
                    read   [format {array (?:names|get|size|exists) (%s)()\M} $N] \
                    write  [format {(?:^|[[;\s])(?:set|lappend|append|incr|array set|unset) (%s)()[\s(]} $N]]
                set out {}
                foreach ns [::__probeWalk ::] {
                    if {$ns eq "::"} continue
                    foreach p [namespace eval $ns {::info procs}] {
                        set full ${ns}::$p
                        if {[namespace origin $full] ne $full} continue
                        if {[catch {::info body $full} body]} continue
                        foreach {art re} $R {
                            foreach {m v dyn} [regexp -all -inline $re $body] {
                                if {$art eq "write"} {
                                    set ok [namespace eval $ns [list ::namespace exists [namespace qualifiers $v]]]
                                } elseif {$art eq "exists" && $dyn ne ""} {
                                    set ok [namespace eval $ns [list ::namespace exists $v]]
                                } else {
                                    set ok [expr {[namespace eval $ns [list ::info exists $v]]
                                                  || [namespace eval $ns [list ::array exists $v]]}]
                                }
                                if {!$ok} { lappend out [list $full $v] }
                            }
                        }
                    }
                }
                lsort -unique $out""")
        finally:
            INSTANZ.frage("rename ::__probeWalk {}")
        fehlt = [t for t in re.findall(r"\{(\S+) (\S+)\}", treffer)
                 if not t[0].startswith(self.FREMD)]
        self.assertEqual(fehlt, [])

    def test_skripte_ausserhalb_von_prozeduren_sind_aufloesbar(self):
        """Bindungen aller Bindtags, -command & Co. jedes Widgets,
        Menueeintraege und after-Skripte laufen im globalen Namensraum
        (oder dem aus "namespace inscope"); ebenso werden -variable/
        -textvariable/-listvariable global aufgeloest. Gemessen am
        Startzustand; die spaeter entstehenden Dialoge misst TestDialoge.
        Beim Einfuehren 26.12.07 gruen (gut 4000 Skripte)."""
        INSTANZ.frage(SKRIPTSCAN)
        try:
            anzahl, rest = INSTANZ.frage("::__probeScan").split(" ", 1)
        finally:
            INSTANZ.frage("rename ::__probeScan {}; rename ::__probeTree {}")
        self.assertGreater(int(anzahl), 1000, "zu wenige Skripte gefunden -- Lauf greift nicht")
        self.assertEqual(rest, "{}")


# Sammelt die Skripte ausserhalb von Prozeduren -- Bindungen aller Bindtags,
# "wm protocol", -command & Co., Menueeintraege, Text- und Canvas-Bindungen,
# after-Skripte -- und meldet jeden relativ qualifizierten Variablennamen,
# der im Namensraum des Skripts nicht aufloesbar ist. Ergebnis:
# "<Anzahl Skripte> {<Funde>}". Die Klammer um RV entsteht ueber format,
# weil eine "{" im Tcl-Quelltext die geschweifte Klammerung stoeren wuerde.
SKRIPTSCAN = r"""
proc ::__probeTree {w} {
    set r [list $w]
    foreach c [winfo children $w] { lappend r {*}[::__probeTree $c] }
    return $r
}
proc ::__probeScan {} {
    set N {(?:[A-Za-z0-9_]+::)+[A-Za-z0-9_]+}
    set RV [format {\$[%c]?(%s)} 123 $N]
    set skripte {}; set vars {}; set tags {}
    foreach w [::__probeTree .] {
        foreach t [bindtags $w] { dict set tags $t 1 }
        if {[winfo toplevel $w] eq $w} {
            foreach p [wm protocol $w] { lappend skripte [list "$w wm $p" [wm protocol $w $p]] }
        }
        foreach o {-command -postcommand -validatecommand -invalidcommand
                   -xscrollcommand -yscrollcommand} {
            if {![catch {$w cget $o} v] && $v ne ""} { lappend skripte [list "$w $o" $v] }
        }
        foreach o {-variable -textvariable -listvariable} {
            if {![catch {$w cget $o} v] && $v ne ""} { lappend vars [list "$w $o" $v] }
        }
        set k [winfo class $w]
        if {$k eq "Menu" && [$w index end] ne "none"} {
            for {set i 0} {$i <= [$w index end]} {incr i} {
                if {![catch {$w entrycget $i -command} v] && $v ne ""} {
                    lappend skripte [list "$w#$i" $v]
                }
                if {![catch {$w entrycget $i -variable} v] && $v ne ""} {
                    lappend vars [list "$w#$i" $v]
                }
            }
        }
        # Eigene Widgetklassen tragen teils dieselben Klassennamen
        if {$k eq "Text"} {
            catch {
                foreach t [$w tag names] {
                    foreach e [$w tag bind $t] { lappend skripte [list "$w tag $t $e" [$w tag bind $t $e]] }
                }
            }
        }
        if {$k eq "Canvas"} {
            catch {
                set ct {}
                foreach i [$w find all] { foreach t [$w gettags $i] { dict set ct $t 1 } }
                foreach t [dict keys $ct] {
                    foreach e [$w bind $t] { lappend skripte [list "$w bind $t $e" [$w bind $t $e]] }
                }
            }
        }
    }
    foreach t [dict keys $tags] {
        foreach e [bind $t] { lappend skripte [list "bind $t $e" [bind $t $e]] }
    }
    foreach a [after info] {
        catch { lappend skripte [list "after $a" [lindex [after info $a] 0]] }
    }
    set out {}
    foreach s $skripte {
        lassign $s wo skript
        set ns ::
        regexp {^\s*:*namespace inscope (\S+) (.*)$} $skript -> ns skript
        foreach {m v} [regexp -all -inline $RV $skript] {
            if {![namespace eval $ns [list ::info exists $v]]
                && ![namespace eval $ns [list ::array exists $v]]} {
                lappend out [list $wo $v]
            }
        }
    }
    foreach s $vars {
        lassign $s wo v
        if {[string match ::* $v] || ![string match *::* $v]} continue
        set basis [regsub {\(.*$} $v {}]
        if {![::info exists ::$basis] && ![::array exists ::$basis]} {
            lappend out [list $wo $v]
        }
    }
    list [llength $skripte] [lsort -unique $out]
}
"""


class TestDialoge(unittest.TestCase):
    """Oeffnet die Dialoge, die beim Start noch nicht existieren, und misst
    danach dasselbe wie TestSymbolverweise an den Skripten ausserhalb von
    Prozeduren. Dazu muss jeder Dialog ohne Fehler aufgehen.

    Beim Einfuehren 26.12.08-b1 war der Namensscan in allen Dialogen
    gruen, aber "PGN-Partie importieren/einfuegen" ging auf keinem der
    drei Wege auf: import.tcl setzte die Eintraege von ::log::colors roh
    als Farbe ein, seit dem Nachtmodus-Umbau steht dort aber der Schluessel
    log,foreground; und unter Tk 9 meldet combobox "current" ohne Auswahl
    "" statt -1 (SetVariants: 'index "-1" out of range'). Dazu liess der
    Zusammenfuehren-Dialog eine Schreibspur zurueck, an der danach jeder
    Sprachwechsel scheiterte (merge.tcl). Und das Schliessen der
    Partietext-Einstellungen wie ein zweiter Sprachwechsel mit einer Partie
    im Editor brachte das Programm zum Absturz (tkRangeList.c, siehe
    src/tests/t_range_list.cpp)."""

    # Oeffner, Art: "reiter" laeuft sofort durch (Reiter oder nicht modal),
    # "modal" wird ueber after geoeffnet und nach dem Messen zerstoert.
    OEFFNER = (
        ("::help::open .application", "reiter"),
        ("::info::openDialog .application", "reiter"),
        ("::log::show 1", "reiter"),
        ("::menu::setupPgnOptions .application", "reiter"),
        ("::board::options::openConfigDialog .application ::application::board::Redraw", "reiter"),
        ("::playerdict::open .application", "reiter"),
        ("::engine::openAdmininstration .application", "reiter"),
        ("::engine::openEngineLog .application", "modal"),
        ("::engine::openSetup .application", "modal"),
        ("::engine::download::open .application", "modal"),
        ("::menu::AssignFileTypes .application", "modal"),
        ("::setup::board::open .application", "modal"),
        ("::setup::position::open .application", "modal"),
        ("::marks::open .application", "modal"),
        ("::annotation::open .application", "modal"),
        ("::comment::open .application after xx", "modal"),
        ("::export::open .application -base {%(db)s} -variant Normal -extension sci -name d -view 0", "modal"),
        ("::gamebar::exportGame .application", "modal"),
        ("::gamebar::mergeGame .application [::scidc::game::current]", "modal"),
        ("::dialog::save::open .application {%(db)s} Normal [::scidc::game::current] 1", "modal"),
        ("::application::pgn::PasteClipboardGame", "modal"),
        ("::application::pgn::PasteClipboardVariation", "modal"),
        ("::application::pgn::ConfigureEditor", "modal"),
        ("::gamestable::Open(browse) %(tabelle)s 0", "modal"),
        ("::gamestable::Open(overview) %(tabelle)s 0", "modal"),
        ("::gamestable::Open(tourntable) %(tabelle)s 0", "modal"),
        ("::playercard::show {%(db)s} Normal 0 white", "modal"),
        ("application::eco::open .application -id ecobox -mode compact", "modal"),
        ("::figurines::openDialog .application graphic", "modal"),
        # zuletzt: ersetzt nach Rueckfrage die Partie im Editor
        ("::application::pgn::importGame", "modal"),
    )

    TABELLE = ".application.nb.database.contents.games.twm.games.table"

    TOPLEVELS = "lsort [lmap w [::__probeTree .] {expr {[winfo toplevel $w] eq $w ? $w : [continue]}}]"

    def setUp(self):
        TestDatenbank.setUp(self)
        self.ziel = TestDatenbank.datei(self, "dialoge", "sci")
        TestDatenbank.anlegen(self, self.ziel)
        try:
            TestDatenbank.importieren(self, self.ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % self.ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % self.ziel)
        # wie die Oberflaeche: in die Partieleiste, nicht in die Ablage 9
        self.partie = INSTANZ.frage("::game::new .application -base {%s} -number 0"
                                    " -variant Normal" % self.ziel)
        INSTANZ.frage("::scidc::game::go %s ply 1; update" % self.partie)
        INSTANZ.frage(SKRIPTSCAN)

    def tearDown(self):
        INSTANZ.roh("rename ::__probeScan {}; rename ::__probeTree {}")
        INSTANZ.roh("::application::pgn::release %s; update" % self.partie)
        INSTANZ.roh("::application::database::closeBase .application {%s}" % self.ziel)
        INSTANZ.roh(".application.nb select .application.nb.board; update")

    def test_jeder_dialog_oeffnet_und_ist_aufloesbar(self):
        werte = {"db": self.ziel, "tabelle": self.TABELLE}
        fehler = []
        for skript, art in self.OEFFNER:
            skript = skript % werte
            with self.subTest(dialog=skript):
                vorher = INSTANZ.frage(self.TOPLEVELS).split()
                if art == "reiter":
                    # Reiter im Hauptfenster: laeuft durch, danach wieder zu
                    reiter = INSTANZ.frage(".application.nb tabs").split()
                    gut, text = INSTANZ.roh(skript + "; update")
                    if not gut:
                        fehler.append((skript, text))
                    gefunden = INSTANZ.frage("lindex [::__probeScan] 1")
                    if gefunden:
                        fehler.append((skript, "unaufloesbar: " + gefunden))
                    neu = [t for t in INSTANZ.frage(".application.nb tabs").split()
                           if t not in reiter]
                    if gut and not neu:
                        fehler.append((skript, "kein Reiter erschienen"))
                    for t in neu:
                        INSTANZ.roh("::application::closeDialog %s; update" % t)
                    continue
                INSTANZ.frage("set ::__probeFehler {}; after 0 {if {[catch {%s} e]} "
                              "{set ::__probeFehler $e}}" % skript)
                neu = []
                ende = time.time() + 5
                while time.time() < ende:
                    if INSTANZ.frage("set ::__probeFehler"):
                        break
                    neu = [w for w in INSTANZ.frage(self.TOPLEVELS).split() if w not in vorher]
                    if neu:
                        break
                    time.sleep(0.1)
                # Fehler nach dem Anlegen des Fensters abwarten (so brach der
                # Importdialog ab)
                time.sleep(0.3)
                INSTANZ.roh("update")
                gefunden = INSTANZ.frage("lindex [::__probeScan] 1")
                if gefunden:
                    fehler.append((skript, "unaufloesbar: " + gefunden))
                text = INSTANZ.frage("set ::__probeFehler")
                if text:
                    fehler.append((skript, text))
                elif not neu:
                    fehler.append((skript, "kein Fenster erschienen"))
                # Schliessen wie der Benutzer (Fensterknopf): ein blosses
                # destroy beendet das vwait einer Meldung nicht. Reihum, bis
                # kein neues Fenster mehr steht: hinter einer Rueckfrage
                # (importGame: "Partie ersetzen?") geht der Dialog erst auf,
                # wenn sie beantwortet ist.
                for runde in range(4):
                    for w in sorted(neu, key=len):
                        INSTANZ.roh("if {[winfo exists %s]} { set c [wm protocol %s WM_DELETE_WINDOW];"
                                    " if {$c ne {}} { uplevel #0 $c } }; update" % (w, w))
                        # Meldungen (messagebox.tcl) verwerfen den Fensterknopf
                        # und warten mit vwait auf einen ihrer Knoepfe
                        INSTANZ.roh("if {[winfo exists %s]} { foreach b [::__probeTree %s] {"
                                    " if {[string match *.bt-* $b]} { $b invoke; break } } }; update"
                                    % (w, w))
                        INSTANZ.roh("if {[winfo exists %s]} { destroy %s }; update" % (w, w))
                    time.sleep(0.3)
                    neu = [w for w in INSTANZ.frage(self.TOPLEVELS).split() if w not in vorher]
                    if not neu:
                        break
                if neu:
                    fehler.append((skript, "bleibt offen: %s" % " ".join(neu)))
                # Kein Dialog darf danach noch in einer eigenen Ereignisschleife
                # warten: dort gaebe "return" auf oberster Ebene einen Fehler.
                # (ConfigureEditor baut danach noch den Editor neu auf.)
                ende = time.time() + 3
                while INSTANZ.roh("return ok") != (True, "ok"):
                    if time.time() > ende:
                        fehler.append((skript, "wartet nach dem Schliessen weiter"))
                        break
                    time.sleep(0.1)
        # Geschlossene Dialoge duerfen keine Schreibspur auf einem Sprachtext
        # zuruecklassen: bis 26.12.07-b11 ersetzte merge.tcl die <Destroy>-Bindung des
        # Abbrechen-Knopfs, die Spur auf ::widget::mc::Label(cancel) blieb,
        # und jeder Sprachwechsel scheiterte an ".mergeDialog.cancel".
        # Mit der Partie im Editor: bis 26.12.07-b11 stuerzte dabei der zweite Wechsel
        # (de -> en) ab, ebenso das Schliessen der Partietext-Einstellungen
        # (ConfigureEditor oben) -- TkRangeListDelete, tkRangeList.c:68,
        # siehe src/tests/t_range_list.cpp.
        INSTANZ.roh("::application::pgn::release %s; update" % self.partie)
        self.partie = INSTANZ.frage("::game::new .application -base {%s} -number 0"
                                    " -variant Normal" % self.ziel)
        INSTANZ.frage("::scidc::game::go %s ply 1; update" % self.partie)
        for sprache in ("de", "en", "de", "en"):
            gut, text = INSTANZ.roh("::mc::setLang %s; update" % sprache)
            if not gut:
                fehler.append(("::mc::setLang " + sprache, text))
        self.assertEqual(fehler, [])


class TestBeschaedigteDatenbank(unittest.TestCase):
    """Eine praeparierte Datei muss einen geordneten Fehler ergeben.

    Hintergrund ist Befund H1 des Audits vom 08.11.2026: in den vier
    Namensbasis-Lesern von `sci_codec.cpp` wurde der Index des
    **ersten** Eintrags nicht geprueft, waehrend die Folgeschleife es
    tat. Ein Index jenseits von `nextId` schrieb damit hinter den
    Vektor (`lookup[index] = 0`).

    Die Probe wird hier **erzeugt**, nicht als Datei mitgefuehrt: eine
    frische SCI-Datenbank, dann ein Feld der `.scn` verfaelscht. Der
    erste Spielereintrag steht unverkuerzt in der Datei -- drei Bytes
    Index (uint24), ein Laengenbyte, dann der Name. Gesucht wird
    deshalb nach Laenge+Name, und die drei Bytes davor sind der Index.

    Geprueft werden drei Dinge, denn der blosse Fehlschlag belegt
    wenig: die Meldung muss die **des Codecs** sein (ohne den Fix
    scheiterte es mit dem leeren Tcl-Ergebnis "0"), es darf **keine
    Zusicherungsverletzung** ins Protokoll laufen (ohne den Fix stand
    dort `(what) precondition violation: n < size()` samt Backtrace,
    und in einem Bau mit -DNREQ waere es ein Heap-Overflow gewesen),
    und die Instanz muss hinterher **weiterlaufen**.
    """

    NAME = b"Schwarz, S"

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

        self.pgn = os.path.join(INSTANZ.heim, "kaputt.pgn")

        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN)

        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")

    def anlegen(self, ziel):
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
        INSTANZ.frage(
            "::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
            % (ziel, self.pgn))
        INSTANZ.frage("::scidc::db::close {%s}" % ziel)

    def verfaelsche_ersten_spielerindex(self, datei, wert=0x004000):
        with open(datei, "rb") as f:
            rohdaten = f.read()

        marke = bytes([len(self.NAME)]) + self.NAME
        stelle = rohdaten.find(marke)

        self.assertGreater(stelle, 3,
                           "der erste Spielereintrag steht nicht wie erwartet "
                           "in %s" % datei)
        self.assertEqual(rohdaten.count(marke), 1,
                         "die Marke kommt mehrfach vor")

        index = stelle - 3
        neu = (rohdaten[:index]
               + bytes(((wert >> 16) & 0xff, (wert >> 8) & 0xff, wert & 0xff))
               + rohdaten[stelle:])

        self.assertEqual(len(neu), len(rohdaten))
        self.assertNotEqual(neu, rohdaten, "die Datei ist unveraendert")

        with open(datei, "wb") as f:
            f.write(neu)

    def test_ein_zu_grosser_namensindex_wird_abgewiesen(self):
        ziel = os.path.join(INSTANZ.heim, "kaputt.sci")
        self.anlegen(ziel)
        self.verfaelsche_ersten_spielerindex(
            os.path.join(INSTANZ.heim, "kaputt.scn"))

        vorher = len(INSTANZ.ausgabe())

        ok, text = INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)

        if ok:
            # Nur schliessen, was wirklich geoeffnet wurde: ein close auf
            # eine nicht geoeffnete Datenbank ist selbst eine
            # Zusicherungsverletzung (app_application.cpp:806) und
            # verfaelschte die Protokollpruefung unten.
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

        self.assertFalse(ok, "die praeparierte Datei wurde geoeffnet: " + text)
        self.assertIn("Namebase", text, "nicht die Meldung des Codecs: " + text)
        self.assertIn("Corrupted", text, "nicht die Meldung des Codecs: " + text)

        # Die Ausnahme druckt ihre M_THROW-Diagnose auf stderr -- erwartet
        # ist die des Codecs, nicht die einer Zusicherung. Ohne den Fix
        # stand hier "(func) operator[] ... precondition violation:
        # n < size()", also der Griff hinter den Vektor.
        neu = INSTANZ.ausgabe()[vorher:]

        self.assertIn("namebase file is broken", neu,
                      "die Diagnose des Codecs fehlt:\n" + neu[-1500:])
        self.assertIn("db::IOException", neu,
                      "kein geordneter Codec-Fehler:\n" + neu[-1500:])
        self.assertNotIn("precondition violation", neu,
                         "Zusicherungsverletzung statt Fehlerpruefung:\n"
                         + neu[-1500:])

        # Die Instanz muss den Fall ueberlebt haben.
        self.assertEqual(vergleichbar(INSTANZ.frage("set ::scidc::version")),
                         vergleichbar(version_aus_makefile()))

    def test_ein_zu_grosser_spielerverweis_im_index_wird_abgewiesen(self):
        """Die Spielernummern eines SCI-Indexsatzes (24 Bit) gingen bis
        26.12.09-b3 ungeprueft in m_lookup -- ein Griff hinter den Vektor.
        Jetzt ueber lookupAt (sci_codec.cpp, decodeIndex). Gesetzt wird das
        Wort u32[2] des ersten Satzes (weisser Spieler und die oberen Bits
        des schwarzen) auf lauter Einsen; das ist unabhaengig von der
        Bytefolge.
        """
        ziel = os.path.join(INSTANZ.heim, "kaputt_index.sci")
        self.anlegen(ziel)
        with open(ziel, "rb") as f:
            roh = bytearray(f.read())
        stelle = 128 + 8   # HeaderSize, dann u32[2] des ersten Satzes
        self.assertGreater(len(roh), stelle + 4, "kein Indexsatz in %s" % ziel)
        roh[stelle:stelle + 4] = b"\xff\xff\xff\xff"
        with open(ziel, "wb") as f:
            f.write(roh)

        vorher = len(INSTANZ.ausgabe())
        ok, text = INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)
        if ok:
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

        self.assertFalse(ok, "die praeparierte Datei wurde geoeffnet: " + text)
        self.assertIn("Corrupted", text, "nicht die Meldung des Codecs: " + text)
        neu = INSTANZ.ausgabe()[vorher:]
        self.assertIn("namebase file is broken", neu,
                      "die Diagnose von lookupAt fehlt:\n" + neu[-1500:])
        self.assertNotIn("precondition violation", neu,
                         "Zusicherungsverletzung statt Fehlerpruefung:\n" + neu[-1500:])
        self.assertEqual(vergleichbar(INSTANZ.frage("set ::scidc::version")),
                         vergleichbar(version_aus_makefile()))

    def satzkette(self, datei):
        """Sucht den ersten Satz der .scg und prueft die Kette.

        Ein Satz traegt seine Laenge als uint24 voran (grossendig), und
        die Saetze liegen hintereinander. Der Anfang haengt an der Groesse
        des Magic-Blocks, wird hier also nicht geraten: genommen wird der
        Versatz, von dem aus die Kette **genau** am Dateiende und bei
        **genau** zwei Saetzen aufgeht.
        """
        with open(datei, "rb") as f:
            roh = f.read()

        treffer = []

        for anfang in range(4, 32):
            stelle, saetze = anfang, 0
            while stelle + 3 <= len(roh):
                laenge = int.from_bytes(roh[stelle:stelle + 3], "big")
                if laenge < 4 or stelle + laenge > len(roh):
                    break
                stelle += laenge
                saetze += 1
            if stelle == len(roh) and saetze == 2:
                treffer.append(anfang)

        self.assertEqual(len(treffer), 1,
                         "die Satzkette von %s ist nicht eindeutig: %r"
                         % (datei, treffer))
        return treffer[0]

    def test_gesunde_saetze_bleiben_lesbar(self):
        """Gegenprobe zu den Faellen unten: nichts Gesundes wird abgewiesen.

        Die Pruefungen in `BlockFile::get` liegen im Lesepfad **jeder**
        Partie. Ein zu scharfer Wachter faellt hier auf, nicht erst beim
        Benutzer.
        """
        for endung, _, _ in FORMATE:
            ziel = os.path.join(INSTANZ.heim, "gesund." + endung)

            with self.subTest(format=endung):
                self.anlegen(ziel)
                ok, text = INSTANZ.roh(
                    "::scidc::db::load {%s} ::probeProgress {} -readonly 1"
                    % ziel)
                self.assertTrue(ok, text)

                try:
                    for nummer in (0, 1):
                        self.assertEqual(
                            INSTANZ.frage("::scidc::game::load %d {%s} Normal %d"
                                          % (nummer, ziel, nummer)),
                            "1", "Partie %d aus %s" % (nummer, endung))
                finally:
                    INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def test_ein_satzversatz_jenseits_der_datei_wird_abgewiesen(self):
        """Befund H3: die Grenze von `BlockFile::get` lief selbst ueber.

        Versatz und Laenge eines Partiesatzes kommen aus der Datei --
        bei SI3/4/5 aus dem Indexsatz. Geprueft wurde das nur mit
        `M_REQUIRE(offset + size <= this->size())`, und zwar doppelt
        unzuverlaessig: mit -DNREQ faellt die Zeile weg, und die Summe
        laeuft als `unsigned` ueber.

        Genau das wird hier vorgefuehrt. Versatz 0xffff0011 und Laenge
        0xffff ergeben als 32-Bit-Summe **16** -- weniger als die
        Dateigroesse, die Pruefung liess es durch. Gemessen am
        zurueckgebauten Stand: `assertion failed: blockNumber <
        m_sizeInfo.size()` aus `fetch`, also hielt erst die naechste
        Zusicherung tiefer im Code; ohne sie steht dort ein Lesezugriff
        hinter `m_sizeInfo` und dessen Ergebnis wird die Laenge eines
        `seek_and_read`.
        """
        ziel = os.path.join(INSTANZ.heim, "versatz.si4")
        self.anlegen(ziel)

        # Kopf 174 Bytes plus 8 Bytes Magic, dann der erste Indexsatz:
        # vier Bytes Versatz, zwei Bytes Satzlaenge.
        with open(ziel, "r+b") as f:
            f.seek(174 + 8)
            f.write(bytes((0xff, 0xff, 0x00, 0x11, 0xff, 0xff)))

        self.assertTrue(*INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)[::-1])

        vorher = len(INSTANZ.ausgabe())
        ok, text = INSTANZ.roh("::scidc::game::load 0 {%s} Normal 0" % ziel)
        INSTANZ.roh("::scidc::db::close {%s}" % ziel)

        self.assertFalse(ok, "der Satz wurde gelesen: " + text)
        self.assertIn("illegal offset", text, "nicht die Meldung des Codecs: " + text)

        neu = INSTANZ.ausgabe()[vorher:]
        self.assertNotIn("assertion failed", neu,
                         "Zusicherung statt Fehlerpruefung:\n" + neu[-1500:])
        self.assertNotIn("precondition violation", neu,
                         "Zusicherung statt Fehlerpruefung:\n" + neu[-1500:])

    def test_eine_unmoegliche_satzlaenge_wird_abgewiesen(self):
        """Dieselbe Grenze von der anderen Seite: SCI holt die Laenge aus
        dem Satz selbst (`BlockFile::ReadWriteLength`).

        Zwei Werte sind dabei toedlich und werden getrennt geprueft:
        eine Laenge **unter 3** liess `size - 3` unterlaufen -- aus 1
        wurde eine Streckenlaenge von 4 GB --, und eine Laenge jenseits
        des Dateiendes ergab einen Zeiger hinter dem Blockpuffer. Die
        drei Bytes gehoeren zum Satz, die Nutzdaten sind `size - 3`.
        """
        for wert in (1, 2, 0xffffff):
            ziel = os.path.join(INSTANZ.heim, "laenge%d.sci" % wert)
            scg = ziel[:-3] + "scg"

            with self.subTest(laenge=wert):
                self.anlegen(ziel)
                stelle = self.satzkette(scg)

                with open(scg, "r+b") as f:
                    f.seek(stelle)
                    f.write(wert.to_bytes(3, "big"))

                self.assertTrue(*INSTANZ.roh(
                    "::scidc::db::load {%s} ::probeProgress {} -readonly 1"
                    % ziel)[::-1])

                vorher = len(INSTANZ.ausgabe())
                ok, text = INSTANZ.roh(
                    "::scidc::game::load 0 {%s} Normal 0" % ziel)
                INSTANZ.roh("::scidc::db::close {%s}" % ziel)

                self.assertFalse(ok, "der Satz wurde gelesen: " + text)
                self.assertIn("illegal offset", text,
                              "nicht die Meldung des Codecs: " + text)

                neu = INSTANZ.ausgabe()[vorher:]
                self.assertNotIn("assertion failed", neu,
                                 "Zusicherung statt Fehlerpruefung:\n"
                                 + neu[-1500:])

    def verfaelsche_namensbyte(self, datei, versatz=3):
        """Setzt ein Byte *im* Namen auf 0xff -- ungueltiges UTF-8.

        Die Laenge bleibt gleich, also verschiebt sich nichts: nur die
        Folge ist keine gueltige UTF-8-Folge mehr.
        """
        with open(datei, "rb") as f:
            rohdaten = f.read()

        stelle = rohdaten.find(self.NAME)

        self.assertGreaterEqual(stelle, 0, "der Name steht nicht in %s" % datei)

        neu = (rohdaten[:stelle + versatz] + b"\xff"
               + rohdaten[stelle + versatz + 1:])

        self.assertEqual(len(neu), len(rohdaten))

        with open(datei, "wb") as f:
            f.write(neu)

    def test_ein_ungueltiger_name_in_der_sci_namensbasis_wird_abgewiesen(self):
        """Rest von H3: die Namen hingen an `M_REQUIRE(utf8::validate)`.

        SCI speichert Namen in UTF-8, der Leser gab sie aber ungeprueft
        an `Namebase::insertPlayer` weiter -- und dort stand als einzige
        Pruefung eine Zusicherung (`db_namebase.cpp:489`), die mit
        -DNREQ wegfaellt. Gemessen am zurueckgebauten Stand:
        `precondition violation: ::sys::utf8::validate(name)`.

        Repariert wird hier **nicht**: die Bytes liegen im
        Zwischenspeicher der Namensbasis und dienen dem naechsten
        Eintrag als Praefix, ein Umschreiben wuerde die Kette
        verschieben. Eine ungueltige Folge kann in SCI nur aus einer
        verfaelschten Datei kommen.
        """
        ziel = os.path.join(INSTANZ.heim, "name.sci")
        self.anlegen(ziel)
        self.verfaelsche_namensbyte(os.path.join(INSTANZ.heim, "name.scn"))

        vorher = len(INSTANZ.ausgabe())

        ok, text = INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)

        if ok:
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

        self.assertFalse(ok, "die praeparierte Datei wurde geoeffnet: " + text)
        self.assertIn("Namebase", text, "nicht die Meldung des Codecs: " + text)
        self.assertIn("Corrupted", text, "nicht die Meldung des Codecs: " + text)

        neu = INSTANZ.ausgabe()[vorher:]

        self.assertIn("namebase file is broken", neu,
                      "die Diagnose des Codecs fehlt:\n" + neu[-1500:])
        self.assertNotIn("precondition violation", neu,
                         "Zusicherungsverletzung statt Fehlerpruefung:\n"
                         + neu[-1500:])

    def test_ein_ungueltiger_name_in_der_si5_namensbasis_wird_verwandelt(self):
        """Dieselbe Zusicherung, aber die andere Antwort -- und das mit
        Grund.

        Der SI5-Leser liess die Umwandlung ganz aus, die der SI3/SI4-Leser
        seit je macht: die Bytes stehen in der **Kodierung der
        Datenbank**, nicht in UTF-8. Ein Latin-1-Name kam dadurch
        verstuemmelt an, und eine ungueltige Folge erreichte
        `insertPlayer`. Jetzt laeuft der Name wie dort ueber
        `toUtf8` und, wenn das nicht reicht, `forceValidUtf8`.

        Erwartet ist deshalb **kein** Fehler: die Datenbank oeffnet, und
        der Name ist ersetzt. Ohne den Fix ist es dieselbe
        Zusicherungsverletzung wie im SCI-Fall.
        """
        ziel = os.path.join(INSTANZ.heim, "name.si5")
        self.anlegen(ziel)
        self.verfaelsche_namensbyte(os.path.join(INSTANZ.heim, "name.sn5"))

        vorher = len(INSTANZ.ausgabe())

        ok, text = INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)

        try:
            self.assertTrue(ok, "die Datenbank oeffnet nicht: " + text)

            neu = INSTANZ.ausgabe()[vorher:]

            self.assertNotIn("precondition violation", neu,
                             "Zusicherungsverletzung:\n" + neu[-1500:])

            # Und die Partien sind lesbar -- der Name haengt an ihnen.
            self.assertEqual(
                INSTANZ.frage("::scidc::game::load 0 {%s} Normal 0" % ziel), "1")
        finally:
            if ok:
                INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def test_ein_umlaut_ueberlebt_den_umlauf_durch_si5(self):
        """Gegenprobe zum Fall oben -- und der Grund, *nicht* umzuwandeln.

        Der erste Anlauf schickte die SI5-Namen durch
        `m_codec->toUtf8`, so wie der SI3/SI4-Leser es tut. Das ist hier
        falsch: SI5 speichert UTF-8, und `writeNamebasesSi5` schreibt
        `entry->name()` unverwandelt zurueck. Mit Umwandlung beim Lesen
        waeren die eigenen Dateien beim naechsten Speichern **doppelt
        kodiert** worden -- aus "ü" (c3 bc) wird dann c3 83 c2 bc.

        Gemessen wird genau das: der Name geht hinein, die Datenbank
        wird geschlossen, wieder geoeffnet und nochmals beschrieben
        (das schreibt die Namensbasis neu), und danach muessen in der
        .sn5 dieselben Bytes stehen.

        Zur Ehrlichkeit: dieser Fall **faellt gegen die
        Umwandlungs-Fassung nicht durch** -- nachgemessen. Der Codec
        dieser Datenbank fuehrt UTF-8, `toUtf8` ist dort also ein
        Nullschritt; der Schaden entstuende erst mit einer von Hand
        gewaehlten Latin-1-Kodierung, und die erreicht der Fall nicht.
        Was er festhaelt, ist der Umlauf selbst.
        """
        ziel = os.path.join(INSTANZ.heim, "umlaut.si5")
        basis = os.path.join(INSTANZ.heim, "umlaut.sn5")
        name = "M\u00fcller, M"

        for nummer, gegner in enumerate(("Schwarz, S", "Weiss, W")):
            pgn = os.path.join(INSTANZ.heim, "umlaut%d.pgn" % nummer)

            with open(pgn, "w", encoding="utf-8") as f:
                f.write('[Event "Probe"]\n[Site "Nirgendwo"]\n'
                        '[Date "2026.11.15"]\n[Round "%d"]\n'
                        '[White "%s"]\n[Black "%s"]\n[Result "*"]\n\n'
                        '1. e4 e5 *\n' % (nummer + 1, name, gegner))

            if nummer == 0:
                INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
                INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            else:
                ok, text = INSTANZ.roh(
                    "::scidc::db::load {%s} ::probeProgress {} -readonly 0" % ziel)
                self.assertTrue(ok, "die Datenbank oeffnet nicht: " + text)

            try:
                ok, text = INSTANZ.roh(
                    "::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                    % (ziel, pgn))
                self.assertTrue(ok, "Import %d: %s" % (nummer, text))
            finally:
                INSTANZ.roh("::scidc::db::close {%s}" % ziel)

            with open(basis, "rb") as f:
                rohdaten = f.read()

            self.assertIn(name.encode("utf-8"), rohdaten,
                          "der Name steht nach Durchgang %d nicht als UTF-8 "
                          "in der .sn5" % nummer)
            self.assertNotIn(name.encode("utf-8").decode("latin-1").encode("utf-8"),
                             rohdaten,
                             "doppelt kodiert nach Durchgang %d" % nummer)

    def test_eine_dreifach_geschachtelte_variante_wird_angenommen(self):
        """Rest von H3: `startVariation` hing an `!variationIsEmpty()`.

        Eine Variante kann aufgehen, bevor in der umgebenden Linie ein
        Zug steht -- und das ist kein Dateischaden, sondern **gueltiges
        PGN**: `1. e4 ((( 1. d4 ))) *`. Der Leser faengt eine einfache
        Schachtelung selbst ab (`nestedVar`), bei der dritten Klammer
        kommt sie durch. Gemessen am zurueckgebauten Stand:
        `precondition violation: !variationIsEmpty()` aus
        `startVariation` -- der Import schlug fehl, und mit -DNREQ waere
        `undoMove` mit einem leeren Zug gelaufen.

        Jetzt laesst `startVariation` den Rueckzug aus, wenn es nichts
        zurueckzunehmen gibt. Der Stapel bleibt ausgeglichen, also
        pruefen wir beides: die Partie wird angenommen **und** sie laedt
        wieder.
        """
        pgn = os.path.join(INSTANZ.heim, "schachtel.pgn")

        with open(pgn, "w", encoding="utf-8") as f:
            f.write('[Event "Probe"]\n[Site "Nirgendwo"]\n[Date "2026.11.15"]\n'
                    '[Round "1"]\n[White "Weiss, W"]\n[Black "Schwarz, S"]\n'
                    '[Result "*"]\n\n1. e4 ((( 1. d4 ))) e5 *\n')

        ziel = os.path.join(INSTANZ.heim, "schachtel.sci")

        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))

        vorher = len(INSTANZ.ausgabe())

        try:
            ok, text = INSTANZ.roh(
                "::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                % (ziel, pgn))

            self.assertTrue(ok, "der Import schlug fehl: " + text)
            self.assertEqual(text.split(None, 2)[0], "1",
                             "angenommene Partien: " + text)

            neu = INSTANZ.ausgabe()[vorher:]

            self.assertNotIn("precondition violation", neu,
                             "Zusicherungsverletzung:\n" + neu[-1500:])

            self.assertEqual(
                INSTANZ.frage("::scidc::game::load 0 {%s} Normal 0" % ziel), "1")
        finally:
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def test_eine_zu_grosse_spieler_id_im_si4_index_wird_abgewiesen(self):
        """Derselbe Griff im SI3/SI4-Lesepfad -- dort ohne jedes Klemmen.

        `decodeIndex` liest die Spieler-ID als 20-Bit-Zahl aus der
        Indexdatei und gibt sie unverandert an `lookup()`. Die
        Namensliste ist aus den Kopfzahlen dimensioniert; eine ID
        jenseits davon las mit -DNREQ hinter den Vektor und folgte dann
        einem Zufallszeiger -- schlimmer als die Null in SI5.

        Verfaelscht wird **ein** Byte: der Kopf ist 174 Bytes plus 8
        Bytes Magic, der Satz 47 Bytes, und im Satz steht an Versatz 9
        das Byte mit den oberen vier Bits beider Spieler-IDs
        (`whiteId |= (whiteBlackHigh >> 4) << 16`). 0xf0 setzt sie alle.
        """
        ziel = os.path.join(INSTANZ.heim, "indexid.si4")
        self.anlegen(ziel)

        stelle = 174 + 8 + 9
        with open(ziel, "r+b") as f:
            f.seek(stelle)
            self.assertEqual(len(f.read(1)), 1, "der Index ist zu kurz")
            f.seek(stelle)
            f.write(b"\xf0")

        vorher = len(INSTANZ.ausgabe())

        ok, text = INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)

        if ok:
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

        self.assertFalse(ok, "die praeparierte Datei wurde geoeffnet: " + text)
        self.assertIn("Corrupted", text, "nicht die Meldung des Codecs: " + text)

        neu = INSTANZ.ausgabe()[vorher:]

        self.assertIn("name id is out of range", neu,
                      "die Diagnose des Codecs fehlt:\n" + neu[-1500:])
        self.assertNotIn("assertion failed", neu,
                         "Zusicherung statt Fehlerpruefung:\n" + neu[-1500:])

        self.assertEqual(vergleichbar(INSTANZ.frage("set ::scidc::version")),
                         vergleichbar(version_aus_makefile()))

    def test_eine_leere_si5_namensbasis_wird_abgewiesen(self):
        """Befund H2: `decodeIndexSi5` greift auf einen Null-Knoten zu.

        Der Lesepfad klemmt die aus der Datei gelesenen Namens-IDs nur
        nach **oben** (`if (whiteID > maxPlayerID) whiteID = 0`). Ist die
        Namensliste leer, ist `maxPlayerID` aber 0 und nicht "keine" --
        die Null geht durch, und `lookup(0)->entry` greift auf einen
        Null-Knoten zu. `::check()` kommt zu spaet: es prueft den
        Eintrag, dereferenziert ist der Knoten schon.

        Verfaelscht wird die **Namensdatei**, nicht der Index: eine
        .sn5, die nur noch ein Nullbyte enthaelt, laesst den Leser mit
        vier leeren Listen zuruecklaufen (`len == 0` wird
        uebersprungen), waehrend der Index weiter auf Spieler 0 zeigt.
        """
        ziel = os.path.join(INSTANZ.heim, "leer.si5")
        self.anlegen(ziel)

        with open(os.path.join(INSTANZ.heim, "leer.sn5"), "wb") as f:
            f.write(b"\x00")

        vorher = len(INSTANZ.ausgabe())

        ok, text = INSTANZ.roh(
            "::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)

        if ok:
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

        self.assertFalse(ok, "die praeparierte Datei wurde geoeffnet: " + text)
        self.assertIn("Index", text, "nicht die Meldung des Codecs: " + text)
        self.assertIn("Corrupted", text, "nicht die Meldung des Codecs: " + text)

        neu = INSTANZ.ausgabe()[vorher:]

        self.assertIn("name id is out of range", neu,
                      "die Diagnose des Codecs fehlt:\n" + neu[-1500:])
        self.assertIn("db::IOException", neu,
                      "kein geordneter Codec-Fehler:\n" + neu[-1500:])
        self.assertNotIn("assertion failed", neu,
                         "Zusicherung statt Fehlerpruefung:\n" + neu[-1500:])

        self.assertEqual(vergleichbar(INSTANZ.frage("set ::scidc::version")),
                         vergleichbar(version_aus_makefile()))


class TestNamensbasisUmbenennen(unittest.TestCase):
    """Spieler umbenennen in SI3/SI4: die Dateinummern bleiben fest.

    Bis 26.12.08-b6 gab NameList::update() die Nummer eines Namens mit
    Haeufigkeit 0 frei -- mit der Nummer der Namensbasis statt der
    Dateinummer. "Anna" aus Partie 0 entfernen, dann in Partie 1 statt
    "Cleo" eintragen: in der .sn4 trugen Anna und Dora dieselbe Nummer,
    nach dem Wiederoeffnen las Partie 1 "Dora Dora". Laengere Folgen
    endeten in Zusicherungen (adjustListSize, writeNamebase). SI5 geht
    einen eigenen Weg und war nie betroffen; es laeuft als Gegenprobe mit.
    """

    PARTIE = ('[Event "E"]\n[Site "?"]\n[Date "????.??.??"]\n[Round "?"]\n'
              '[White "%s"]\n[Black "%s"]\n[Result "*"]\n\n1. e4 *\n\n')

    SCHRITTE = [(0, "Emil", "Bert"), (1, "Anna", "Dora"),
                (0, "Emil", "Fritz"), (1, "Bert", "Anna")]

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PARTIE % ("Anna", "Bert") + self.PARTIE % ("Cleo", "Dora"))

    def spieler(self, ziel):
        return [INSTANZ.frage(
            "apply {{z g} { foreach p [::scidc::db::get tags $g $z Normal] "
            "{ lassign $p k v; set T($k) $v }; list $T(White) $T(Black) }} {%s} %d"
            % (ziel, g)) for g in (0, 1)]

    def test_namen_ueberstehen_das_wiederoeffnen(self):
        for endung in ("si3", "si4", "si5"):
            for folge in ((0, 1), (0, 1, 2, 3), (2, 3), (0, 2, 3)):
                with self.subTest(format=endung, folge=folge):
                    ziel = TestDatenbank.datei(
                        self, "umbenennen%s" % "".join(map(str, folge)), endung)
                    TestDatenbank.anlegen(self, ziel)
                    try:
                        TestDatenbank.importieren(self, ziel)
                        for g, weiss, schwarz in (self.SCHRITTE[k] for k in folge):
                            self.assertEqual(INSTANZ.frage(
                                "::scidc::db::update {%s} Normal %d {Event E Site ? "
                                "Date ????.??.?? Round ? White %s Black %s Result *}"
                                % (ziel, g, weiss, schwarz)), "1")
                        vorher = self.spieler(ziel)
                    finally:
                        INSTANZ.frage("::scidc::db::close {%s}" % ziel)
                    INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1"
                                  % ziel)
                    try:
                        self.assertEqual(self.spieler(ziel), vorher)
                    finally:
                        INSTANZ.frage("::scidc::db::close {%s}" % ziel)

    def test_namen_tauschen_bei_gleicher_anzahl(self):
        """SCI schreibt nur benutzte Namen in die .scn. Bis 26.12.09-b2
        hielt Namebase::update() die Namensbasis fuer unveraendert, solange
        Anzahl und Hoechstwerte gleich blieben: Hans wird wieder benutzt,
        Bert faellt heraus -- die .scn blieb stehen, und nach dem
        Wiederoeffnen las Partie 0 "Cleo Anna" statt "Cleo Hans"."""
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PARTIE % ("Anna", "Bert") + self.PARTIE % ("Cleo", "Dora")
                    + self.PARTIE % ("Emil", "Fritz") + self.PARTIE % ("Gina", "Hans"))
        for endung in ("sci", "si4", "si5"):
            with self.subTest(format=endung):
                ziel = TestDatenbank.datei(self, "tauschen", endung)
                TestDatenbank.anlegen(self, ziel)
                try:
                    TestDatenbank.importieren(self, ziel)
                    for g, weiss, schwarz in ((3, "Emil", "Anna"), (0, "Cleo", "Hans"),
                                              (2, "Fritz", "Anna")):
                        self.assertEqual(INSTANZ.frage(
                            "::scidc::db::update {%s} Normal %d {Event E Site ? "
                            "Date ????.??.?? Round ? White %s Black %s Result *}"
                            % (ziel, g, weiss, schwarz)), "1")
                finally:
                    INSTANZ.frage("::scidc::db::close {%s}" % ziel)
                INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)
                try:
                    self.assertEqual(
                        [INSTANZ.frage(
                            "apply {{z g} { foreach p [::scidc::db::get tags $g $z Normal] "
                            "{ lassign $p k v; set T($k) $v }; list $T(White) $T(Black) }} "
                            "{%s} %d" % (ziel, g)) for g in range(4)],
                        ["Cleo Hans", "Cleo Dora", "Fritz Anna", "Emil Anna"])
                finally:
                    INSTANZ.frage("::scidc::db::close {%s}" % ziel)


class TestVarianteEinfuegen(unittest.TestCase):
    """PGN-Text als Variante einfuegen (::scidc::game::import -variation).

    Bis 26.12.08-b6 setzte der PGN-Leser im Variantenmodus das Brett ueber
    startGame(tags, idn) auf die Grundstellung zurueck: nach 1. e4 war
    "1... c5" ein "illegal move". Und das statische isValidVariation reichte
    einer Untervariante deren ersten Zug statt des Anfangsknotens weiter --
    jede eingefuegte Variante mit eigener Untervariante scheiterte an
    M_ASSERT(node->atLineStart()).
    """

    def setUp(self):
        TestDatenbank.setUp(self)
        INSTANZ.frage("set ::__probeVarLog {}; "
                      "proc ::probeVarLog {args} { lappend ::__probeVarLog $args; return 0 }")

    def tearDown(self):
        INSTANZ.frage("unset -nocomplain ::__probeVarLog")

    def einfuegen(self, pos, text, probe):
        INSTANZ.frage("set ::__probeVarLog {}")
        return INSTANZ.frage(
            "::scidc::game::import %s {%s} ::probeVarLog {} -variant Normal "
            "-encoding utf-8 -variation 1 -varno -1 -trial %d" % (pos, text, probe))

    def test_variante_beginnt_an_der_aktuellen_stellung(self):
        ziel = TestDatenbank.datei(self, "variante", "sci")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
            pos = INSTANZ.frage("::scidc::game::current")
            INSTANZ.frage("::scidc::game::load %s {%s} Normal 0" % (pos, ziel))
            faelle = [
                ("m-0.1", "1... c5 2. Nf3", "1", "0"),
                ("m-0.1", "1... c5 (1... e6 2. d4) 2. Nf3", "1", "1"),
                ("m-0.0", "1. d4 d5", "1", "0"),
                # Untervariante an der Grundstellung -- der Leser war hier
                # schon richtig, gescheitert ist isValidVariation
                ("m-0.0", "1. c4 (1. Nf3 d5) e5", "1", "1"),
            ]
            for schluessel, text, probe, nummer in faelle:
                with self.subTest(text=text):
                    INSTANZ.frage("::scidc::game::go %s key %s" % (pos, schluessel))
                    self.assertEqual(self.einfuegen(pos, text, 1), probe,
                                     INSTANZ.frage("set ::__probeVarLog"))
                    self.assertEqual(self.einfuegen(pos, text, 0), nummer,
                                     INSTANZ.frage("set ::__probeVarLog"))
            # ein unmoeglicher Zug bleibt abgewiesen
            INSTANZ.frage("::scidc::game::go %s key m-0.1" % pos)
            self.assertEqual(self.einfuegen(pos, "1... c5 2. Kf3", 1), "-1")
            self.assertIn("InvalidMove", INSTANZ.frage("set ::__probeVarLog"))
        finally:
            INSTANZ.roh("::scidc::game::go [::scidc::game::current] start")
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)


class TestSchluesselSprung(unittest.TestCase):
    """Sprung ueber Edit-Schluessel (Key::findPosition/setPosition).

    Jeder Schluessel, den die Navigation selbst erzeugt, fuehrt auf dieselbe
    Stellung. Bis 26.12.08-b6 hielt isValidKey() auch Zugnummern unter dem
    Anfang einer Variante fuer gueltig (m-0.3.0.0, Anfang ist m-0.3.0.2);
    setPosition() fand sie nicht, und "go trykey" warf, statt stehenzubleiben.
    """

    PGN = ('[Event "K"]\n[Site "?"]\n[Date "????.??.??"]\n[Round "?"]\n'
           '[White "W"]\n[Black "S"]\n[Result "*"]\n\n'
           '1. e4 (1. d4 d5 (1... Nf6 2. c4) 2. c4) e5 2. Nf3 (2. Nc3 Nc6 (2... Nf6)) '
           'Nc6 3. Bb5 (3. Bc4 Bc5) (3. d4) *\n')

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)

    def test_schluessel(self):
        ziel = TestDatenbank.datei(self, "schluessel", "sci")
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
            pos = INSTANZ.frage("::scidc::game::current")
            INSTANZ.frage("::scidc::game::load %s {%s} Normal 0" % (pos, ziel))
            # Schluessel und Stellung aus der Navigation selbst
            weg = INSTANZ.frage("""apply {{pos} {
                set r {}
                ::scidc::game::go $pos start
                foreach s {1 1 v0 1 v0 1 s 1 1 1 1 v1 1 s v0 1 v0 1} {
                    switch -glob $s {
                        v* { ::scidc::game::go $pos variation [string range $s 1 end] }
                        s  { ::scidc::game::go $pos start }
                        default { ::scidc::game::go $pos $s }
                    }
                    lappend r [list [::scidc::game::position $pos key] [::scidc::game::fen $pos]]
                }
                return $r
            }} %s""" % pos)
            paare = INSTANZ.frage("llength {%s}" % weg)
            self.assertGreater(int(paare), 10)
            falsch = INSTANZ.frage("""apply {{pos weg} {
                set r {}
                foreach p $weg {
                    lassign $p k fen
                    ::scidc::game::go $pos start
                    ::scidc::game::go $pos key $k
                    if {[::scidc::game::fen $pos] ne $fen} { lappend r $k }
                }
                return $r
            }} %s {%s}""" % (pos, weg))
            self.assertEqual(falsch, "")
            self.assertIn("m-0.3.0.2", weg)   # Anfang der Variante 2. Nc3
            # unter dem Anfang: stehenbleiben statt werfen
            for schluessel in ("m-0.3.0.0", "m-0.3.0.1", "m-0.5.1.2", "m-0.1.0.2.0.0"):
                with self.subTest(schluessel=schluessel):
                    INSTANZ.frage("::scidc::game::go %s key m-0.2" % pos)
                    ok, text = INSTANZ.roh("::scidc::game::go %s trykey %s" % (pos, schluessel))
                    self.assertTrue(ok, text)
                    self.assertEqual(INSTANZ.frage("::scidc::game::position %s key" % pos),
                                     "m-0.2")
        finally:
            INSTANZ.roh("::scidc::game::go [::scidc::game::current] start")
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)


class TestFensterrahmen(unittest.TestCase):
    """Rahmenmasse kommen vom Fenstermanager, nicht aus einer Vorgabe.

    "winfo extents" (place.tcl) fragt ::scidc::tk::wm extents. Bis
    26.12.09-b5 lieferte das immer die Vorgabe 3 3 16 6: die Anfrage ging an
    das nie abgebildete ".", und der Handler verglich mit dem Atom der
    Anfrage. Unter GNOME ist der Rahmen 0 0 37 0. Verglichen wird mit
    _NET_FRAME_EXTENTS am Wrapper, gelesen mit xprop.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        if not shutil.which("xprop") or not shutil.which("xwininfo"):
            raise unittest.SkipTest("xprop/xwininfo fehlen")

    def test_rahmen_des_hauptfensters(self):
        kennung = INSTANZ.frage("winfo id .application")
        baum = subprocess.run(["xwininfo", "-id", kennung, "-tree"],
                              capture_output=True, text=True).stdout
        treffer = re.search(r"Parent window id: (0x[0-9a-f]+)", baum)
        self.assertIsNotNone(treffer, baum)
        aus = subprocess.run(["xprop", "-id", treffer.group(1), "_NET_FRAME_EXTENTS"],
                             capture_output=True, text=True).stdout
        werte = re.search(r"= (\d+), (\d+), (\d+), (\d+)", aus)
        if not werte:
            self.skipTest("Fenstermanager setzt _NET_FRAME_EXTENTS nicht: " + aus)
        self.assertEqual(INSTANZ.frage("winfo extents .application").split(),
                         list(werte.groups()))

    def test_dialog_ueber_dem_elternfenster(self):
        """util::place::geometry -position above: bis 26.12.09-b5 zog es
        vom oberen Rand des Elternfensters den rechten Rahmen ab (place.tcl)
        -- der Dialog ueberdeckte dessen Titelleiste."""
        INSTANZ.frage("toplevel .probeOben; pack [frame .probeOben.f -width 200 "
                      "-height 30]; wm withdraw .probeOben; update")
        try:
            pl, pr, pt, pb = map(int, INSTANZ.frage("winfo extents .application").split())
            if pt == 0:
                self.skipTest("Elternfenster ohne Titelleiste")
            oben = int(INSTANZ.frage("winfo rooty .application")) - pt
            x, y, w, h = INSTANZ.frage("::util::place::geometry .probeOben "
                                       "-parent .application -position above").split()
            if not y.startswith("+") or int(y) == 0:
                self.skipTest("kein Platz ueber dem Hauptfenster: " + y)
            el, er, et, eb = map(int, INSTANZ.frage("winfo extents .probeOben").split())
            self.assertLessEqual(int(y) + int(h) + et + eb, oben,
                                 "der Dialog reicht in die Titelleiste")
        finally:
            INSTANZ.roh("destroy .probeOben")


UCI_STUB = """import sys
art, ausgang = sys.argv[1], sys.argv[2]
for zeile in sys.stdin:
    cmd = zeile.strip()
    if cmd == "uci":
        print("id name StubEngine 1")
        print("id author Probe")
        print("%s checking" % art)
        print("%s %s" % (art, ausgang))
        print("uciok", flush=True)
    elif cmd == "isready":
        print("readyok", flush=True)
    elif cmd == "quit":
        break
"""


class TestUciRegistrierung(unittest.TestCase):
    """Registrierungs- und Kopierschutzpruefung einer UCI-Engine.

    Auf "registration checking" folgt "registration ok" oder "... error".
    Bis 26.12.09-b5 schaltete app_uci_engine.cpp schon bei "checking" ab --
    auch eine registrierte Engine galt als unbrauchbar. Gemessen mit einer
    Stub-Engine ueber ::scidc::engine::probe.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        self.skript = os.path.join(INSTANZ.heim, "uci_stub.py")
        with open(self.skript, "w", encoding="utf-8") as f:
            f.write(UCI_STUB)

    def probe(self, art, ausgang):
        return INSTANZ.frage("::scidc::engine::probe [list {%s} {%s} %s %s] {%s} UCI 5000"
                             % (sys.executable, self.skript, art, ausgang, INSTANZ.heim))

    def test_ok_nach_checking_wird_angenommen(self):
        for art in ("registration", "copyprotection"):
            with self.subTest(art=art):
                antwort = self.probe(art, "ok")
                self.assertTrue(antwort.startswith("ok "), antwort[:120])
                self.assertIn("StubEngine", antwort)

    def test_error_wird_abgewiesen(self):
        for art in ("registration", "copyprotection"):
            with self.subTest(art=art):
                self.assertEqual(self.probe(art, "error"), art)


class TestFensterkopf(unittest.TestCase):
    """Hoehe der Rahmenkoepfe im Fenstermanager (twm.tcl, FrameHeaderSize).

    Die Hoehe geht in jede Umrechnung Rahmen <-> Inhalt ein, also auch ins
    gespeicherte Layout. Bis 26.12.09-b6 schaetzte FrameHeaderSize 26 px,
    der Kopf war 28 hoch -- das Layout speicherte jeden Inhalt 2 px zu gross.
    Dazu blieben die Koepfe nach einem Theme-Wechsel auf der alten Hoehe.
    """

    T = ".application.nb.board"

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        self.theme = INSTANZ.frage("::theme::currentTheme")
        self.reiter = INSTANZ.frage(".application.nb select")
        INSTANZ.frage(".application.nb select %s; update" % self.T)

    def tearDown(self):
        INSTANZ.roh("::theme::setTheme %s; update" % self.theme)
        INSTANZ.roh(".application.nb select %s; update" % self.reiter)

    def koepfe(self):
        return INSTANZ.frage("""set r {}
foreach n [%s leaves] {
  set w [%s leaf $n]
  if {[winfo exists $w.__header__] && [winfo ismapped $w.__header__]} {
    lappend r $n [::twm::FrameHeaderSize %s $w] [winfo height $w.__header__] [winfo height $w]
  }
}
set r""" % (self.T, self.T, self.T)).split()

    def test_berechnet_gleich_gemessen(self):
        for theme in ("clam", "default", "classic", "alt", "darkmode"):
            INSTANZ.frage("::theme::setTheme %s; update; update" % theme)
            werte = self.koepfe()
            self.assertTrue(werte, "kein sichtbarer Rahmenkopf")
            for k in range(0, len(werte), 4):
                name, rechnung, kopf = werte[k:k + 3]
                with self.subTest(theme=theme, rahmen=name):
                    self.assertEqual(rechnung, kopf)

    def test_layout_speichert_die_inhaltshoehe(self):
        werte = self.koepfe()
        layout = INSTANZ.frage("%s inspect" % self.T)
        for k in range(0, len(werte), 4):
            name, _, kopf, rahmen = werte[k:k + 4]
            treffer = re.search(r"frame %s \{-width \d+ -height (\d+)" % re.escape(name), layout)
            self.assertIsNotNone(treffer, name)
            with self.subTest(rahmen=name):
                self.assertEqual(int(treffer.group(1)), int(rahmen) - int(kopf))


class TestMonitore(unittest.TestCase):
    """Platzierung je Monitor (::scidc::tk::wm monitors, utils/place.tcl).

    Tk kennt nur "winfo screenwidth" -- unter X11 die ganze Flaeche ueber
    alle Monitore. Bis 26.12.09-b7 wurde darauf zentriert und begrenzt, und
    die Hauptflaeche fuer Layouts war so breit wie beide Monitore zusammen.
    Ausserdem lag ein auf das Elternfenster zentrierter Dialog um den
    Ursprung der Arbeitsflaeche versetzt.

    Die Faelle mit zwei Monitoren werden auf einem Monitor uebersprungen.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        ok, text = INSTANZ.roh("::scidc::tk::wm monitors")
        self.assertTrue(ok, "kein Unterbefehl monitors: " + text)
        self.monitore = [[int(v) for v in m.split()] for m in
                         re.findall(r"\{([^{}]*)\}", text)] or [[int(v) for v in text.split()]]
        INSTANZ.roh("destroy .probeMon")
        INSTANZ.frage("toplevel .probeMon; pack [frame .probeMon.f -width 400 -height 200]; "
                      "wm withdraw .probeMon; update")

    def tearDown(self):
        if INSTANZ is not None:
            INSTANZ.roh("destroy .probeMon")

    def platz(self, *args):
        x, y, w, h = INSTANZ.frage("::util::place::geometry .probeMon " + " ".join(args)).split()
        el, er, et, eb = (int(v) for v in INSTANZ.frage("winfo extents .probeMon").split())
        return int(x), int(y), int(w) + el + er, int(h) + et + eb

    def monitor_von(self, x):
        for m in self.monitore:
            if m[0] <= x < m[0] + m[2]:
                return m
        self.fail("kein Monitor bei x=%d: %s" % (x, self.monitore))

    def zwei_monitore(self):
        if len(self.monitore) < 2:
            self.skipTest("nur ein Monitor")

    def test_monitore_werden_gelesen(self):
        breite, hoehe = (int(v) for v in INSTANZ.frage(
            "list [winfo screenwidth .] [winfo screenheight .]").split())
        self.assertTrue(self.monitore)
        for x, y, w, h, primaer in self.monitore:
            self.assertTrue(0 <= x and x + w <= breite and 0 <= y and y + h <= hoehe,
                            (self.monitore, breite, hoehe))
            self.assertIn(primaer, (0, 1))

    def test_dialog_mittig_ueber_dem_elternfenster(self):
        x, y, w, h = self.platz("-position center -parent .application")
        px, py, pw, ph = (int(v) for v in INSTANZ.frage(
            "list [winfo rootx .application] [winfo rooty .application] "
            "[winfo width .application] [winfo height .application]").split())
        self.assertLessEqual(abs((x + w / 2) - (px + pw / 2)), 1, (x, w, px, pw))
        self.assertLessEqual(abs((y + h / 2) - (py + ph / 2)), 1, (y, h, py, ph))

    def test_dialog_ohne_eltern_liegt_auf_einem_monitor(self):
        self.zwei_monitore()
        for pos in ("center", "top-center"):
            x, y, w, h = self.platz("-position " + pos)
            m = self.monitor_von(x)
            self.assertLessEqual(x + w, m[0] + m[2], "%s ueber der Naht: x=%d w=%d %s" % (pos, x, w, m))

    def test_hauptflaeche_ist_ein_monitor(self):
        self.zwei_monitore()
        INSTANZ.frage(".application.nb select .application.nb.board; update")
        breite = int(INSTANZ.frage("::application::twm::workArea .application.nb.board").split()[0])
        cx = int(INSTANZ.frage("expr {[winfo rootx .application] + [winfo width .application]/2}"))
        self.assertLessEqual(breite, self.monitor_von(cx)[2])


class TestAbdockLage(unittest.TestCase):
    """Lage abgedockter Fenster (twm.tcl, Undock und DoDeiconify).

    Gemerkt wird die Lage des Inhalts, "wm geometry +x+y" setzt aber die
    Aussenkante samt Titelleiste. Bis 26.12.09-b8 erschien ein abgedocktes
    Fenster um die Titelleiste tiefer, und beim Wiederanzeigen (Laden eines
    Layouts) stand der feste KDE-Wert -4/-18.
    """

    T = ".application.nb.board"

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage(".application.nb select %s; update" % self.T)
        time.sleep(0.5)
        self.blatt = INSTANZ.frage("%s leaf tree" % self.T)
        self.schwebend = None

    def tearDown(self):
        if INSTANZ is not None and self.schwebend:
            INSTANZ.roh("wm deiconify %s; ::twm::Dock %s %s; update" % (self.schwebend, self.T, self.schwebend))

    def lage(self, w):
        return tuple(int(v) for v in INSTANZ.frage(
            "list [winfo rootx %s] [winfo rooty %s]" % (w, w)).split())

    def warte(self):
        time.sleep(1.5)
        INSTANZ.frage("update")

    def abdocken(self):
        vorher = self.lage(self.blatt)
        INSTANZ.frage("::twm::Undock %s %s; update" % (self.T, self.blatt))
        self.warte()
        self.schwebend = INSTANZ.frage("%s floats" % self.T).split()[0]
        return vorher

    def test_abdocken_laesst_den_inhalt_stehen(self):
        vorher = self.abdocken()
        self.assertEqual(self.lage(self.schwebend), vorher)

    def test_wiederanzeigen_aus_dem_layout(self):
        self.abdocken()
        INSTANZ.frage("wm geometry %s +300+300; update" % self.schwebend)
        self.warte()
        soll = self.lage(self.schwebend)
        x, y = re.findall(r"-x (-?\d+) -y (-?\d+)", INSTANZ.frage("%s inspect" % self.T))[-1]
        INSTANZ.frage("wm withdraw %s; update" % self.schwebend)
        time.sleep(0.8)
        INSTANZ.frage("::twm::DoDeiconify %s %s [winfo width %s] [winfo height %s] %s %s 1; update"
                      % (self.T, self.schwebend, self.schwebend, self.schwebend, x, y))
        self.warte()
        self.assertEqual(self.lage(self.schwebend), soll)


class TestCql(unittest.TestCase):
    """Die CQL-Suche ueber ::scidc::view::cql, seit 26.12.12-b1.

    Die Maschine in src/db/cql/ (rund 8800 Zeilen aus Scidb r1531) war nie
    erreichbar: kein Brueckenbefehl, keine Oberflaeche, und zwei ihrer Quellen
    wurden nicht einmal gebunden. Am alten Stand gibt es den Befehl nicht; mit
    Befehl, aber ungerichtetem Parser scheiterte *jede* Abfrage mit
    Keyword_Match_Expected an Stelle 0.

    Gesucht wird in den drei Partien aus PROBE_PGN und NARR_PGN: Spanisch
    (1-0), Damengambit (remis) und das Narrenmatt (0-1, Weiss "Narr, N").
    Jeder Fall nennt die erwartete Trefferzahl; eine 3 bei einer
    Stellungsangabe hiesse, dass der Filter nichts gefiltert hat -- genau so
    sah der fehlende Ruecksetzer verschachtelter Listen aus.
    """

    TREFFER = (
        # Spielinfo
        ("(match :result 0-1)", 1),
        ('(match :player "Narr, N")', 1),       # Muster: ganzer Name
        ('(match :player "Narr")', 0),
        ("(match :player NARR)", 1),            # Wort: Teilkette, ohne Gross/Klein
        ("(match :whiteplayer weiss)", 1),
        ("(match :blackplayer weiss)", 2),
        ("(match :startposition 518)", 3),      # Grundstellung = Chess 960 Nr. 518
        ("(match :positionnumber 518)", 3),
        # Stellungen
        ("(match (position :mate))", 1),
        ("(match (position :check))", 1),
        ("(match (position qh4))", 1),          # klein = schwarz
        ("(match (position Qh4))", 0),
        ("(match (position [Qq]h4))", 1),       # eine der beiden Damen genuegt
        ("(match (position Bb5 pa6))", 1),
        ("(match (position Nf3 pe5))", 1),
        ("(match (position K))", 3),
        ("(match (position .e2))", 1),
        ("(match (position :btm Pd4))", 1),
        ("(match (position Ka1) (position K))", 0),
        # verschachtelte Stellungslisten
        ("(match (position :and ((position :check) (position qh4))))", 1),
        ("(match (position :or ((position Bb5) (position Pd4))))", 2),
        ("(match (position :not (position K)))", 0),
        ("(match (position :sequence ((position Pe4) (position pe5))))", 1),
        ("(match (position :gappedsequence ((position Pe4) (position :mate))))", 0),
        # seit 26.12.12-b3. Ng1 und Nc6 stehen nie gleichzeitig auf dem Brett;
        # das "und" gilt je Stellung, nicht ueber die Partie.
        ("(match (position :and ((position Ng1) (position Nc6))))", 0),
        ("(match (position :or ((position Ng1) (position Nc6))))", 3),
        # Bereichsangaben nach CQL-Range-Specifiers (bis b3 nur "N M")
        ("(match (position :piececount P 8))", 3),
        ("(match (position :piececount P <8))", 0),
        ("(match (position :piececount P >=8))", 3),
        ("(match (position :piececount [Pp] 16))", 3),
        ("(match (position :piececount P *))", 3),
        ("(match (position :piececount P -))", 0),
        # "!" vor einem Schluesselwort
        ("(match (position !:check))", 3),
        ("(match (position !:mate :check))", 0),
        ("(match (position !:check qh4))", 0),   # qh4 nur in der Mattstellung
        ("(match !:result 1-0)", 2),
        ("(match !:player Narr)", 2),
        # Unterlisten der Partieangaben (":or" werte bis b3 verkehrt aus)
        ("(match :not (match :result 1-0))", 2),
        ("(match :or ((match :result 1-0) (match :result 0-1)))", 2),
        ("(match :and ((match :result 1-0) (match :result 0-1)))", 0),
        ("(match ; Kommentar\n; noch einer\n:result 1-0)", 1),
        # ECO-Listen (bis b3 wies der Leser jeden Code ab)
        ("(match :eco A00)", 1),
        ("(match :eco A00,D30-69)", 2),
        ("(match :eco B00-99,C00-99)", 1),
        ("(match :eco *)", 3),
        # Rochade: Rechte am Brett, Rochadezug (keine der Partien rochiert)
        ("(match (position :castling K))", 3),
        ("(match (position :castling [KQ]))", 3),
        ("(match (position :iscastling))", 0),
        ("(match (position :iscastling K))", 0),
        # :attackcount zaehlt Angriffe auf das zweite Feld, nicht vom ersten aus
        ("(match (position :attackcount q K 1))", 1),
        ("(match (position :attackcount B n 1))", 1),
        ("(match (position :attackcount A k 2))", 0),
        ('(match (position :fen "rnbqkbnr/pppppppp/8/8/4P3/8/PPPP1PPP/RNBQKBNR b KQkq - 0 1"))', 1),
        ("(match (position :checkcount 0))", 0),
        # bis b3: Absturz (kein Lexikoneintrag) bzw. Endlosschleife
        ("(match :birthyear >=1990)", 0),
        ("(match :deathyear 1800 1950)", 0),
        ("(match (position :ray (Qa? n k[?4-8])))", 0),
        ("(match (position :moveto [Qq] :matchcount >=4))", 0),
        # seit 26.12.12-b4: :pawncount (Attribute einzeln in Lage 2,
        # t_pawn_count.cpp), :halfmoveclock, :halfmovenumber, :ischeck
        ("(match (position :pawncount P 8))", 3),
        ("(match (position :pawncount P blocked! >0))", 2),    # e4/e5, d4/d5
        ("(match (position :pawncount P duo! >0))", 1),        # c4 d4
        ("(match (position :pawncount P blocked 100%))", 3),   # Grundstellung
        ("(match (position :pawncount p !blocked >0))", 0),
        ("(match (position :pawncount [Pp] passed >0))", 0),
        ("(match (position :pawncount trio-islands))", 3),     # ohne Bereich: >= 1
        ("(match (position :pawncount p bothsides 0))", 0),
        ("(match (position :halfmoveclock 3 9))", 1),          # nach 3.Bb5
        ("(match (position :halfmovenumber 0))", 3),
        ("(match (position :halfmovenumber end))", 3),
        ("(match (position :halfmovenumber end-3))", 3),     # seit b10
        ("(match (position :ischeck))", 1),                    # 2...Qh4#
        ("(match (position :ischeck 2))", 0),
        # seit 26.12.12-b5: Transformationen (Modul in Lage 2, t_transform.cpp);
        # die Narrenpartie endet mit der schwarzen Dame auf h4, Ke1
        ("(match (position Qh5))", 0),
        ("(match (position Qh5 :flipcolor))", 1),              # -> qh4
        ("(match (position qa4 :flipvertical))", 1),           # Linien gespiegelt
        ("(match (position qh5 :fliphorizontal))", 1),         # Reihen gespiegelt
        ("(match (position qe4 Kb1))", 0),
        ("(match (position qe4 Kb1 :shift))", 1),              # gleicher Abstand
        ("(match (position qe4 Kh1 :shift))", 0),
        ("(match (position qe4 Kh1 :shift :flip))", 1),
        ("(match (position :btm Qh5 :flipcolor))", 1),         # :btm wird :wtm
        ("(match (position :wtm Qh5 :flipcolor))", 0),
        ("(match (position :result 1-0 Qh5 :flipcolor))", 1),  # 1-0 wird 0-1
        ("(match (position :inside qd4 [h4] :shifthorizontal))", 1),
        ("(match (position :inside qd4 [h4]))", 0),
        # :sequence ab vier Listen stuerzte ab (mstl::ring::reserve)
        ("(match (position :shift :flip :flipcolor :sequence ( (position :movefrom Qa2)"
         " (position :check) (position :movefrom Qb2) (position :check))))", 0),
    )

    FEHLER = (
        ("(match :bogus 1)", "Invalid_Keyword"),
        ("(match", "Right_Parenthesis_Expected"),
        ("(match (position X))", "Invalid_Designator"),
        ('(match :player "")', "Pattern_Expected"),
        ("(match :startposition 5000)", "Invalid_IDN"),
        # :following war bis 26.12.20-b4 abgewiesen (Keyword_Not_Implemented)
        # und ist seither entfernt -- seine Bedeutung stand nirgends
        ("(match (position :following Ka1))", "Invalid_Keyword"),
        # :accumulate ist seit b14 umgesetzt, :reset seit 26.12.15-b6
        # (TestCqlAbschluss); ":preceding" ausserhalb einer :cut-Teilliste
        ("(match (position :preceding Ka1))", "Keyword_Not_Implemented"),
        # seit 26.12.15-b6 abgewiesen: ohne Engine lief :evaluation in eine
        # Zusicherung, die beiden anderen meldeten "Invalid_Keyword"
        ("(match (position :evaluation depth 5 mate))", "Keyword_Not_Implemented"),
        ("(match (position :moveevaluation depth 5 mate))", "Keyword_Not_Implemented"),
        ("(match (position :endgameevaluation win))", "Keyword_Not_Implemented"),
        # :forany ist seit 26.12.15-b2 umgesetzt, nur nicht in Unterlisten
        ("(match :not (match :forany x [Qq]))", "Keyword_Not_Implemented"),
        # seit 26.12.12-b3
        ("(match (position :castling R))", "Invalid_Designator"),
        ('(match (position :fen "x"))', "Invalid_Fen"),
        ('(match (position :fen "abc))', "Unterminated_String"),
        ("(match :eco F00)", "Invalid_Eco_Code"),
        ("(match (position :piececount P >))", "Positive_Integer_Expected"),
        # :comment: bis b3 haengend, bis 26.12.13-b1 Keyword_Not_Implemented
        # (die Bruecke wies jede Kommentarsuche ab), seither TestCqlPartie
        # seit 26.12.12-b4
        ("(match (position :pawncount P bogus 1))", "Invalid_Pawn_Attribute"),
        ("(match (position :pawncount N single 1))", "Invalid_Designator"),
        ("(match (position :pawncount P blocked 120%))", "Integer_Out_Of_Range"),
        ("(match (position :halfmovenumber end-x))", "Positive_Integer_Expected"),  # end-3 gilt seit b10
        # :fen unter :flip meldete von 26.12.12-b5 bis 26.12.15-b4
        # Keyword_Not_Implemented, seither TestCqlTransformRest
    )

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        cls.pgn = os.path.join(INSTANZ.heim, "cql.pgn")
        with open(cls.pgn, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN + "\n" + NARR_PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "cql.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, cls.pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def suche(self, abfrage):
        return INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (self.ziel, abfrage))

    def test_drei_partien(self):
        self.assertEqual(INSTANZ.frage(
            "::scidc::db::count games {%s} Normal" % self.ziel), "3")

    def test_treffer(self):
        for abfrage, soll in self.TREFFER:
            with self.subTest(abfrage=abfrage):
                gut, text = self.suche(abfrage)
                self.assertTrue(gut, text)
                self.assertEqual(text, str(soll))
                # die Zahl ist die des Filters, nicht nur eine Rueckmeldung
                self.assertEqual(INSTANZ.frage(
                    "::scidc::view::count games {%s} Normal 0" % self.ziel), str(soll))

    def test_fehler(self):
        for abfrage, name in self.FEHLER:
            with self.subTest(abfrage=abfrage):
                gut, text = self.suche(abfrage)
                self.assertFalse(gut, text)
                self.assertIn("CQL %s at " % name, text)

    def test_programm_lebt(self):
        """Nach allen Abfragen antwortet die Instanz noch -- :and/:or/:sequence
        dereferenzierten bis 26.12.12 einen Nullzeiger, :forany beendete sie."""
        self.suche("(match :forany x [Qq] (position $x[h4]))")
        self.suche("(match (position :and ((position :check) (position qh4))))")
        self.assertEqual(INSTANZ.frage("expr {1 + 1}"), "2")


def cql_hilfebeispiele(wurzel=pfad("tcl", "help", "en")):
    """Die Abfragen aus den Beispielbloecken der englischen CQL-Hilfe.

    Bildet nach, was make_html.tcl aus dem Markup macht: <cql>abschnitt:wort</cql>
    wird zu ":wort" (ein vorangestelltes "!" bleibt stehen), &K; zu K.
    Bruchstuecke werden eingebettet -- Schluesselwoerter der Match-Liste in
    "(match ...)", die der Relationsliste in ":relation (...)", alle anderen
    in eine Stellungsliste. Die schliessende Klammer steht auf einer eigenen
    Zeile, weil viele Beispiele mit einem ";"-Kommentar enden.
    """
    import glob
    import html
    beispiele = []
    for datei in sorted(glob.glob(os.path.join(wurzel, "CQL-*.txt"))):
        seite = os.path.basename(datei)[:-4]
        with open(datei, "rb") as f:
            text = f.read().decode("latin-1")
        text = re.sub(r"<!--.*?-->", "", text, flags=re.S)
        for _, blk in re.findall(r"<(verbatim|verb)>(.*?)</\1>", text, re.S):
            blk = re.sub(r"<(cql|keyword)>\s*(!?)[a-z]+:([^<]*?)\s*</\1>", r"\2:\3", blk)
            blk = re.sub(r"<(cql|keyword)>\s*([^<]*?)\s*</\1>", r"\2", blk)
            blk = re.sub(r"&([A-Za-z]);", r"\1", blk)
            blk = html.unescape(re.sub(r"<[^>]+>", "", blk)).strip()
            if blk.startswith("(match"):
                abfrage = blk
            elif blk.startswith("(position"):
                abfrage = "(match %s)" % blk
            elif blk.startswith((":", "!:")):
                if seite == "CQL-Match-List":
                    abfrage = "(match %s\n)" % blk
                elif seite == "CQL-Relation-List":
                    abfrage = "(match (position :relation (%s\n)))" % blk
                else:
                    abfrage = "(match (position %s\n))" % blk
            else:
                continue                # Fliesstext, Syntaxschablonen
            beispiele.append((seite, abfrage))
    return beispiele


class TestCqlSpielinfo(unittest.TestCase):
    """Die Match-Liste (Spielinfos) an drei Partien mit bekannten Angaben,
    seit 26.12.12-b8.

    Bis b7 lieferten viele dieser Abfragen eine Absage oder eine falsche
    Zahl: Datumsbereiche ("..", Operatoren, "*", "-", Jahr), Laenderlisten
    und ISO-Codes (jeder gefundene Code galt als unbekannt), :country (las das
    Land des Turniers), :timemode/:termination/:variant/:eventmode mit
    Komma-Listen und den Namen der Hilfe, :eventmode/:eventtype werteten mit
    "|" (immer wahr), :round nur als Einzelwert, :title (jede Partie ohne
    Titel passte), :hasmarker (passte nie). Neu sind :subround,
    :averagerating(*), :ratingdifference, :annotator "", :hascomments mit
    Sprachliste und "unlimited" als obere Grenze.
    """

    PGN = """[Event "A"]
[Site "Oslo NOR"]
[Date "2010.10.05"]
[EventDate "1932.??.??"]
[Round "3.2"]
[White "W1"]
[Black "B1"]
[Result "1-0"]
[WhiteElo "2600"]
[WhiteTitle "GM"]
[BlackElo "2400"]
[WhiteCountry "GER"]
[BlackCountry "NOR"]
[EventCountry "NOR"]
[TimeMode "blitz"]
[Mode "EM"]
[Termination "time forfeit"]
[Annotator "Anna"]

1. e4 {Hello} e5 1-0

[Event "B"]
[Site "?"]
[Date "2010.11.01"]
[Round "?"]
[White "W2"]
[Black "B2"]
[Result "0-1"]
[WhiteElo "2000"]
[TimeMode "normal"]
[Mode "OTB"]
[Termination "normal"]

1. d4 d5 0-1

[Event "C"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "W3"]
[Black "B3"]
[Result "*"]

1. c4 *
"""

    # Abfrage -> Trefferzahl (A: 2010-10-05, Runde 3.2, Elo 2600/2400, GM,
    # GER/NOR, Turnier NOR 1932, Blitz, E-Mail, Zeitueberschreitung,
    # Kommentator, Kommentar; B: 2010-11-01, ohne Runde, nur Weiss 2000,
    # normal, OTB, normal beendet; C: ohne Datum, Runde 1, ohne Wertung)
    FAELLE = [
        ("(match :date 2010-10-05)", "1"),
        ("(match :date >=2010-10-01)", "2"),
        ("(match :date >2010-10-05)", "1"),
        ("(match :date <2010-11-01)", "1"),
        ("(match :date <=2010-11-01)", "2"),
        ("(match :date 2010-10-01 .. 2010-11-01)", "1"),
        ("(match :date 2010-10-01 .. 2010-10-01+1m)", "1"),
        ("(match :date 2010-11-01 2010-10-01)", "2"),
        ("(match :date 2010-10-27 .. 2010-10-27-43d)", "1"),
        ("(match :date 2010-10-06 .. 2010-10-06+1m)", "1"),
        ("(match :date *)", "2"),
        ("(match :date \u2013)", "1"),
        ("(match :date 2010)", "2"),
        ("(match :eventdate 1930 1935)", "1"),
        ("(match :eventdate 1933)", "0"),
        ("(match :round 0)", "1"),
        ("(match :round 0 1)", "2"),
        ("(match :round 3)", "1"),
        ("(match :round 3.2)", "1"),
        ("(match :subround 0)", "1"),
        ("(match :subround 2)", "1"),
        ("(match :averagerating ELO \u2013)", "1"),
        ("(match :averagerating ELO >=2400)", "1"),
        ("(match :averagerating ELO 2000)", "1"),
        ("(match :averagerating* ELO 2000)", "0"),
        ("(match :ratingdifference ELO <=500)", "1"),
        ("(match :ratingdifference ELO <200)", "0"),
        ("(match :elo \u2013)", "2"),
        ("(match :country GER)", "1"),
        ("(match :country de)", "1"),
        ("(match :whitecountry NOR)", "0"),
        ("(match :eventcountry dk,fi,no,se)", "1"),
        ("(match :eventcountry de , nor)", "1"),
        ("(match :eventcountry xx)", "2"),
        ("(match :timemode blitz,bullet)", "1"),
        ("(match :timemode normal, corr)", "1"),
        ("(match :timemode unknown)", "1"),
        ("(match :eventmode corr,email)", "1"),
        ("(match :eventmode otb)", "1"),
        ("(match :eventmode unknown)", "1"),
        ("(match :eventtype tourn)", "0"),
        ("(match :termination unknown,normal)", "2"),
        ("(match :termination timeforfeit)", "1"),
        ("(match :variant suicide,giveaway,losers)", "0"),
        ("(match :variant normal)", "3"),
        ("(match :annotator \"\")", "2"),
        ("(match :annotator Anna)", "1"),
        ("(match :hascomments)", "1"),
        ("(match :hascomments xx)", "1"),
        ("(match :hascomments en)", "0"),
        ("(match :language xx)", "1"),
        ("(match :language en)", "0"),
        ("(match :title IM,GM,WIM,WGM,CIM,CGM)", "1"),
        ("(match :title IM)", "0"),
        ("(match :blacktitle GM)", "0"),
        ("(match :plycount 2 unlimited)", "2"),
        ("(match :country GER :eventcountry NOR)", "1"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        cls.pgn = os.path.join(INSTANZ.heim, "cqlinfo.pgn")
        with open(cls.pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "cqlinfo.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, cls.pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def cql(self, abfrage):
        return INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (self.ziel, abfrage))

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql(abfrage), (True, erwartet))

    def test_spielmarken(self):
        # Marken setzt die Partienliste ueber die Ansicht; die muss alle
        # Partien zeigen
        self.assertEqual(self.cql("(match :gamenumber *)"), (True, "3"))
        try:
            INSTANZ.frage("::scidc::db::set flag 0 0 {%s} Normal w 1" % self.ziel)
            INSTANZ.frage("::scidc::db::set flag 1 0 {%s} Normal b 1" % self.ziel)
            for abfrage, erwartet in (("(match :hasmarker)", "2"),
                                      ("(match :hasmarker w,b)", "2"),
                                      ("(match :hasmarker b, w)", "2"),
                                      ("(match :hasmarker w)", "1")):
                with self.subTest(abfrage=abfrage):
                    self.assertEqual(self.cql(abfrage), (True, erwartet))
        finally:
            self.cql("(match :gamenumber *)")
            INSTANZ.roh("::scidc::db::set flag 0 0 {%s} Normal w 0" % self.ziel)
            INSTANZ.roh("::scidc::db::set flag 1 0 {%s} Normal b 0" % self.ziel)

    def test_absagen(self):
        for abfrage, art in (("(match :hascomments d)", "Invalid_Language_Code"),
                             ("(match :hasmarker d)", "Invalid_Game_Flag"),
                             ("(match :date 2010-10-01 .. 2010-10-01)", "Empty_Date_Range"),
                             ("(match :eventcountry abcd)", "Invalid_Country_Code"),
                             ("(match :variant chess)", "Invalid_Variant")):
            with self.subTest(abfrage=abfrage):
                gut, text = self.cql(abfrage)
                self.assertFalse(gut)
                self.assertIn("CQL %s at" % art, text)


class TestCqlLogik(unittest.TestCase):
    """Logik der Match-Liste und :tag, seit 26.12.12-b9.

    Bis b8 meldeten :xor, :cond, :eithercolor und :tag Invalid_Keyword, die
    Gruppe "( :schluessel ... )" Keyword_Position_Expected, und
    ":result 1-0, 0-1" scheiterte am Leerzeichen nach dem Komma. :tag wird an
    einer Scidb- und einer Scid-4-Datenbank geprueft: welche Tags der Index
    fuehrt und welche die Partiedaten, legt der Codec fest. Beim Laden
    ergaenzte Tags (Opening aus der ECO-Einordnung, StartPosition aus der
    Positionsnummer) zaehlen nicht.
    """

    PGN = """[Event "A"]
[Site "?"]
[Date "2010.10.05"]
[Round "3"]
[White "W1"]
[Black "B1"]
[Result "1-0"]
[WhiteElo "2600"]
[BlackElo "2400"]
[WhiteCountry "GER"]
[Source "Archiv"]
[WhiteTeamCountry "USA"]

1. e4 e5 1-0

[Event "B"]
[Site "?"]
[Date "2010.11.01"]
[Round "?"]
[White "W2"]
[Black "B2"]
[Result "0-1"]
[WhiteElo "2000"]
[BlackTeamCountry "USA"]

1. d4 d5 0-1

[Event "C"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "W3"]
[Black "B3"]
[Result "*"]

1. c4 *
"""

    # A: 1-0, W1 2600 gegen B1 2400, GER, Runde 3, Tags Source und
    # WhiteTeamCountry; B: 0-1, W2 2000 gegen B2, Tag BlackTeamCountry;
    # C: offen, Runde 1, keine zusaetzlichen Tags
    FAELLE = [
        ("(match :xor ((match :result 1-0) (match :country GER)))", "0"),
        ("(match :xor ((match :result 1-0) (match :result 0-1)))", "2"),
        ("(match :xor ((match :result 1-0) (match :date *)))", "1"),
        ("(match :cond ((match :result 1-0) (match :whiteplayer W1)"
         " (match :result 0-1) (match :blackplayer B2)))", "2"),
        ("(match :cond ((match :result 1-0) (match :whiteplayer W9)"
         " (match :result 0-1) (match :blackplayer B2)))", "1"),
        ("(match :cond (match :result 1-0) (match :whiteplayer W1)"
         " (match) (match :round 1))", "2"),
        ("(match :cond (match :result 1-0) (match :whiteplayer W1)"
         " (match :round 1))", "2"),
        ("(match :cond (match :result 1-0))", "1"),
        ("(match :eithercolor :result 1-0 :whiteplayer W1)", "1"),
        ("(match :eithercolor :result 1-0 :whiteplayer B2)", "1"),
        ("(match :eithercolor :result 0-1 :whiteplayer W1)", "0"),
        ("(match :result 1-0 :whiteplayer B2)", "0"),
        ("(match :result 0-1 :blackelo >=2500 :whiteelo <=2400)", "0"),
        ("(match :result 0-1 :blackelo >=2500 :whiteelo <=2400"
         " :eithercolor)", "1"),
        ("(match ( :result 0-1 :blackelo >=2500 :whiteelo <=2400"
         " :eithercolor))", "1"),
        ("(match :round 3 ( :result 0-1 :eithercolor))", "1"),
        ("(match :round 1 ( :result 0-1 :eithercolor))", "0"),
        ("(match ( :round 3 ) ( :country GER ))", "1"),
        ("(match :result 1-0, 0-1)", "2"),
        ("(match :tag Source)", "1"),
        ("(match :tag WhiteTeamCountry USA)", "1"),
        ("(match :tag WhiteTeamCountry usa)", "1"),
        ("(match :tag WhiteTeamCountry \"usa\")", "0"),
        ("(match :tag * USA)", "2"),
        ("(match :tag *)", "2"),
        ("(match :tag * :not)", "1"),
        ("(match !:tag *)", "1"),
        ("(match :tag Event)", "0"),
        ("(match :tag Opening)", "0"),
        ("(match :tag StartPosition)", "0"),
        ("(match :tag Source :tag BlackTeamCountry)", "0"),
        ("(match :or ((match :tag Source) (match :tag BlackTeamCountry)))", "2"),
    ]

    ABSAGEN = [
        ("(match :xor ((match :result 1-0) (position :check)))", "Keyword_Match_Expected"),
        ("(match :eithercolor (position :check))", "Keyword_Not_Implemented"),
        ("(match :cond)", "Left_Parenthesis_Expected"),
        ("(match :tag 1x)", "Invalid_Tag_Name"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        cls.pgn = os.path.join(INSTANZ.heim, "cqllogik.pgn")
        with open(cls.pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        cls.ziele = []
        for endung in ("sci", "si4"):
            ziel = os.path.join(INSTANZ.heim, "cqllogik." + endung)
            INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, cls.pgn))
            cls.ziele.append(ziel)

    @classmethod
    def tearDownClass(cls):
        for ziel in cls.ziele:
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def cql(self, ziel, abfrage):
        return INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (ziel, abfrage))

    def test_abfragen(self):
        for ziel in self.ziele:
            for abfrage, erwartet in self.FAELLE:
                with self.subTest(ziel=os.path.basename(ziel), abfrage=abfrage):
                    self.assertEqual(self.cql(ziel, abfrage), (True, erwartet))

    def test_absagen(self):
        ziel = self.ziele[0]
        for abfrage, fehler in self.ABSAGEN:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql(ziel, abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)


class TestCqlStellung(unittest.TestCase):
    """Stellungsliste: neue Schluessel und Leserluecken, seit 26.12.12-b10.

    Bis b9 meldeten :ismate, :isstalemate, :isdoublecheck, :iscontactcheck,
    :isnull, :isillegal, :isinvalid, :forced, :captureforced,
    :takeslastpiece, :mustcapture, :insidevariation, :threefoldrepetition,
    :fivefoldrepetition und :opposition Invalid_Keyword; "L"/"D" als Linie
    oder Reihe, ":promote [RBN]" ohne Feld, ":promote []" und "end-N" bei
    :movenumber/:halfmovenumber wurden abgewiesen.

    Dazu vorhandene Fehler, die erst damit sichtbar wurden: :movenumber
    wirkte nur zusammen mit einer Zugbedingung (":movenumber 1000" traf
    jede Partie), eine verneinte Zugbedingung ("!:ischeck") traf nie,
    :initial schraenkte nichts ein, und :repetition zaehlte nicht, sobald
    eine fruehere Bedingung der Liste scheiterte.

    Seit b11 gelten Zugbedingungen dem naechsten Zug, wie in der Hilfe; bis
    b10 dem Zug, der zur Stellung fuehrte. Schlagschach wird an einer
    eigenen Datenbank geprueft.

    Seit b12 :line/:line*, :xor, :cond, :matchconsecutive,
    :repetitioncount, :pretransformmatchcount, :pawncountdifference und
    :goodbishop (dritte Datenbank "zugfolge"). Dabei fiel auf: ein
    Designator fuer den schwarzen Koenig las den weissen ("ke8" traf nie),
    und ":matchcount 0" traf jede Partie schon in der Ausgangsstellung.
    """

    PGN = """[Event "Matt"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "1-0"]

1. e4 e5 2. Bc4 Nc6 3. Qh5 Nf6 4. Qxf7# 1-0

[Event "Patt"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "1/2-1/2"]

1. e3 a5 2. Qh5 Ra6 3. Qxa5 h5 4. h4 Rah6 5. Qxc7 f6 6. Qxd7+ Kf7 7. Qxb7 Qd3
8. Qxb8 Qh7 9. Qxc8 Kg6 10. Qe6 1/2-1/2

[Event "Legal"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "1-0"]

1. e4 e5 2. Nf3 d6 3. Bc4 Bg4 4. Nc3 g6 5. Nxe5 Bxd1 6. Bxf7+ Ke7 7. Nd5# 1-0

[Event "Doppel"]
[Site "?"]
[Date "????.??.??"]
[Round "4"]
[White "A"]
[Black "B"]
[Result "1-0"]

1. e4 c6 2. d4 d5 3. Nc3 dxe4 4. Nxe4 Nd7 5. Qe2 Ngf6 6. Nd6# 1-0

[Event "Doppelschach"]
[Site "?"]
[Date "????.??.??"]
[Round "11"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/4B3/8/8/4RK2 w - - 0 1"]

1. Bc6+ Kf7 *

[Event "Wiederholung"]
[Site "?"]
[Date "????.??.??"]
[Round "5"]
[White "A"]
[Black "B"]
[Result "1/2-1/2"]

1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8 5. Nf3 Nf6 6. Ng1 Ng8 7. Nf3 Nf6
8. Ng1 Ng8 1/2-1/2

[Event "Null"]
[Site "?"]
[Date "????.??.??"]
[Round "6"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 -- 2. d4 *

[Event "Springer"]
[Site "?"]
[Date "????.??.??"]
[Round "7"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/P6k/8/8/8/8/8/K7 w - - 0 1"]

1. a8=N *

[Event "Dame"]
[Site "?"]
[Date "????.??.??"]
[Round "8"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/P6k/8/8/8/8/8/K7 w - - 0 1"]

1. a8=Q *

[Event "Laeufer"]
[Site "?"]
[Date "????.??.??"]
[Round "9"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/8/2B1K3 w - - 0 1"]

1. Bd2 Ke7 *

[Event "Opposition"]
[Site "?"]
[Date "????.??.??"]
[Round "10"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/4K3/8/8/8/8/8 w - - 0 1"]

1. Kd6 Kd8 *
"""

    SCHLAG = """[Event "Schlag"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]
[Variant "suicide"]

1. e3 b5 2. Bxb5 *

[Event "Letzte"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]
[Variant "suicide"]
[SetUp "1"]
[FEN "8/8/8/8/8/8/8/RkK5 w - - 0 1"]

1. Rxb1 *

[Event "NichtLetzte"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "*"]
[Variant "suicide"]
[SetUp "1"]
[FEN "7k/8/8/8/8/8/8/Rn5K w - - 0 1"]

1. Rxb1 *
"""

    ZUGFOLGE = """[Event "Franz"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 e6 2. d4 d5 *

[Event "FranzUmgestellt"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]

1. d4 d5 2. e4 e6 *

[Event "Treppe"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "7k/8/8/8/8/8/Q7/K7 w - - 0 1"]

1. Qb2+ Kg8 2. Qb3+ Kh8 3. Qc3+ Kg8 *

[Event "Schlagfolge"]
[Site "?"]
[Date "????.??.??"]
[Round "4"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 d5 2. exd5 Qxd5 3. Nc3 Qxg2 4. Bxg2 *

[Event "Laeuferpaar"]
[Site "?"]
[Date "????.??.??"]
[Round "5"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/1p1p1p2/8/8/8/8/P1P1P3/2B1K3 w - - 0 1"]

1. Kd1 Kd8 *

[Event "EnPassant"]
[Site "?"]
[Date "????.??.??"]
[Round "6"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 a6 2. e5 d5 3. exd6 *
"""

    RELATION = """[Event "Wiederholung"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]

1. Nf3 Nf6 2. Ng1 Ng8 *

[Event "Null"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 -- 2. d4 *

[Event "Verlust"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/r7/R3K3 w - - 0 1"]

1. Rxa2 Kd8 2. Ra1 Ke8 *

[Event "Schieber"]
[Site "?"]
[Date "????.??.??"]
[Round "4"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/8/8/3k4/8/8/3K4/8 w - - 0 1"]

1. Kc2 Kc5 *

[Event "Spiegel"]
[Site "?"]
[Date "????.??.??"]
[Round "5"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/8/3K4 w - - 0 1"]

1. Ke1 Kd8 *
"""

    FIGUREN = """[Event "Umwandlung"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "1r5k/P7/8/8/8/8/8/K7 w - - 0 1"]

1. a8=Q Rxa8 *

[Event "Springer"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/P6k/8/8/8/8/8/K7 w - - 0 1"]

1. a8=N *

[Event "Freibauern"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/6pp/8/PP1P4/8/8/8/4K3 w - - 0 1"]

1. Kd2 Kd8 *

[Event "EnPassant"]
[Site "?"]
[Date "????.??.??"]
[Round "4"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 a6 2. e5 d5 3. exd6 *
"""

    RESERVE = """[Event "Einsetzen"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]
[Variant "crazyhouse"]

1. e4 d5 2. exd5 Qxd5 3. Nc3 Qa5 4. P@d4 Nf6 *

[Event "Dame"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]
[Variant "crazyhouse"]

1. e4 e5 2. Qh5 Qg5 3. Qxg5 Nf6 4. Q@d5 *
"""

    # Matt (4.Dxf7#), Patt (Loyd, 10.De6), Legal (6...Ke7 erzwungen, 7.Sd5#),
    # Doppel (6.Sd6#, kein Doppelschach: e7 ist gefesselt), Wiederholung
    # (Ausgangsstellung bei Halbzug 0, 4, 8, 12, 16), Null (1...--),
    # Springer/Dame (Umwandlung), Laeufer (nur dunkelfeldriger Laeufer),
    # Opposition (Ke6/Ke8, Weiss am Zug), Doppelschach (1.Lc6+)
    FAELLE = [
        ("(match (position :ismate))", "3"),
        ("(match (position !:ismate))", "11"),
        ("(match (position :isstalemate))", "1"),
        ("(match (position :isdoublecheck))", "1"),
        ("(match (position :iscontactcheck))", "4"),
        ("(match (position :ischeck))", "5"),
        ("(match (position !:ischeck))", "11"),
        ("(match (position :ischeck !:iscontactcheck))", "1"),
        ("(match (position :isnull))", "1"),
        ("(match (position !:isnull))", "11"),
        ("(match (position :isillegal))", "0"),
        ("(match (position :isinvalid))", "0"),
        ("(match (position :forced))", "1"),
        ("(match (position :forced :ismate))", "0"),
        ("(match (position :repetition))", "1"),
        ("(match (position :threefoldrepetition))", "1"),
        ("(match (position :fivefoldrepetition))", "1"),
        ("(match (position :halfmovenumber 8 :threefoldrepetition))", "1"),
        ("(match (position :halfmovenumber 8 :fivefoldrepetition))", "0"),
        ("(match (position :halfmovenumber 16 :fivefoldrepetition))", "1"),
        ("(match (position :promote [RBN]))", "1"),
        ("(match (position :promote [BN]a8))", "1"),
        ("(match (position :promote Q))", "1"),
        ("(match (position :promote []))", "9"),
        ("(match (position BL?))", "7"),
        ("(match (position BD?))", "7"),
        ("(match (position [Bb]L?))", "7"),
        ("(match (position B[L?]))", "7"),
        ("(match (position BcL))", "3"),
        ("(match (position :initial))", "11"),
        ("(match (position :initial :opposition))", "7"),
        ("(match (position :initial :opposition K))", "7"),
        ("(match (position :initial :opposition k))", "1"),
        ("(match (position :movenumber 1000))", "0"),
        ("(match (position :movenumber 8 10))", "2"),
        ("(match (position :movenumber end :ismate))", "3"),
        # seit b11 gilt eine Zugbedingung dem naechsten Zug: das Matt steht
        # an der vorletzten Stellung, die Endstellung hat keinen Zug mehr
        ("(match (position :halfmovenumber end-1 :ismate))", "3"),
        ("(match (position :halfmovenumber end :ismate))", "0"),
        ("(match (position :terminal :ismate))", "0"),
        ("(match (position :terminal !:ischeck))", "11"),
        ("(match (position :halfmovenumber end-2 :ischeck))", "1"),
        ("(match (position :movenumber end-3))", "5"),
        ("(match (position :movenumber end-4 end-3 :check))", "1"),
        # seit b11: Brett und Zug an derselben Stellung (Hilfe: "Re8 :movefrom
        # Qf3 :moveto .g2"), bis b10 0 bzw. Abbruch
        ("(match (position Qh5 :moveto pf7))", "1"),
        ("(match (position Qd1 :movefrom Qd1))", "3"),
        ("(match (position :initial :movefrom Pe2))", "5"),
        ("(match (position :halfmovenumber 0 :movefrom Pe2))", "5"),
        ("(match (position :halfmovenumber 1 :movefrom Pe2))", "0"),
        ("(match (position Re1 :movefrom Be4 :isdoublecheck))", "1"),
        ("(match (position :isnull :halfmovenumber 1))", "1"),
        ("(match (position :moveto .a1))", "0"),     # Nullzug hat kein Zielfeld
        # Zugbedingungen unter :or/:and wurden bis b10 nicht geprueft
        ("(match (position :or ((position :ismate) (position :isstalemate))))", "4"),
        ("(match (position :and ((position :ismate) (position Qh5))))", "1"),
        # :cut beendet die Suche in der Partie: Matt und Legal ziehen vorher
        # Lc4, nur Doppel bleibt. Bis b10 wirkte :cut nur in der
        # Ausgangsstellung und galt danach fuer alle folgenden Partien.
        ("(match (position :cut (position Bc4) :ismate))", "1"),
        # die Teilliste von :cut ist keine Bedingung (bis b10: musste treffen),
        # und :cut gilt je Partie: Patt schneidet bei Halbzug 15, Legal und
        # Doppel matten vorher (bis b10 wurden sie danach gar nicht gesucht)
        ("(match (position :cut (position :halfmovenumber 30)))", "11"),
        ("(match (position :cut (position :halfmovenumber 15) :ismate))", "3"),
        # :sequence verlangt aufeinanderfolgende Stellungen; bis b10 wirkte
        # es wie :gappedsequence (9 statt 0), und Teillisten meldeten
        # "getroffen", sobald sie irgendwann vorher trafen
        ("(match (position :sequence ((position :halfmovenumber 0) (position :halfmovenumber 2))))", "0"),
        ("(match (position :gappedsequence ((position :halfmovenumber 0) (position :halfmovenumber 2))))", "9"),
        ("(match (position :sequence ((position :movefrom Pe2) (position :movefrom pe7))))", "2"),
        ("(match (position :sequence ((position :movefrom Qh5) (position :check))))", "1"),
        # Hilfe: gleichwertig zu ":halfmovenumber end-1 :moveto U"
        ("(match (position :sequence ((position :moveto U) (position :terminal))))", "1"),
        ("(match (position :halfmovenumber end-1 :moveto U))", "1"),
        # :initial/:terminal sind Bedingungen der eigenen Liste; bis b10
        # schraenkten sie die ganze Abfrage ein, "!:terminal" verneinte nichts
        ("(match (position :sequence ((position :initial) (position :movefrom pe7))))", "2"),
        ("(match (position :halfmoveclock >=4 !:terminal))", "2"),
        ("(match (position !:terminal))", "11"),
        ("(match (position :insidevariation))", "0"),
        ("(match (position !:insidevariation))", "11"),
        ("(match (position :mustcapture))", "0"),
        ("(match (position :captureforced))", "0"),
        ("(match (position :takeslastpiece))", "0"),
        # seit b12: alle fuenf BK-Zweige des Designators lasen den weissen
        # Koenig (bis b11: 0 und 0)
        ("(match (position ke8))", "9"),
        ("(match (position kh7))", "2"),
    ]

    # Franz und FranzUmgestellt (dieselbe Stellung nach vier Halbzuegen),
    # Treppe (Da2-b2-b3-c3 mit Schach, Schwarz zieht dazwischen),
    # Schlagfolge (exd5 Dxd5, spaeter Dxg2 Lxg2: zwei Paare aufeinander
    # folgender Schlagzuege), Laeuferpaar (nur Lc1, eigene Bauern auf
    # hellen, gegnerische auf hellen Feldern), EnPassant (3.exd6 e.p.)
    FAELLE_ZUGFOLGE = [
        ("(match (position :line \"e2-e4 e7-e6 d2-d4 d7-d5\"))", "1"),
        ("(match (position :line \"d2-d4 d7-d5 e2-e4 e7-e6\"))", "1"),
        ("(match (position :line \"e2-e4 e7-e6 d2-d4 d7-d5 *\"))", "2"),
        ("(match (position :line* (Pe2-e4 Pe7-e6 Pd2-d4 Pd7-d5)))", "2"),
        ("(match (position :line \"1.e2-e4 e7-e6 2.d2-d4 d7-d5\"))", "1"),
        ("(match (position :line \"2.e2-e4 e7-e6\"))", "1"),
        # zwei weisse Zuege hintereinander: dazwischen ein beliebiger Gegenzug
        ("(match (position :line \"Qa2-b2+ Qb2-b3+ Qb3-c3+\"))", "1"),
        ("(match (position :line \"Qa2-b2 Qb2-c3\"))", "0"),
        ("(match (position :line \"qa7-b7 qb7-b6\" :flipcolor))", "1"),
        ("(match (position :line \"e4xd5 qd8xd5\"))", "1"),
        ("(match (position :line \"e4xd5 Qd8xd5\"))", "0"),
        ("(match (position :line \"qd5xg2 Bf1xg2\"))", "1"),
        ("(match (position :line \"Nb1-[ac]3\"))", "1"),
        ("(match (position :line \"e5xd6 e.p.\"))", "1"),
        ("(match (position :line \"e5xd6\"))", "0"),
        # :line*: die Farbe kommt aus der Halbzugstelle, die geschlagene
        # Figur muss stimmen
        ("(match (position :line* (Pe2-e4 Pd7-d5 Pe4xPd5)))", "1"),
        ("(match (position :line* (Pe2-e4 Pd7-d5 Pe4xNd5)))", "0"),
        ("(match (position :xor ((position BD?) (position BL?))))", "1"),
        ("(match (position :xor ((position K) (position k))))", "0"),
        ("(match (position :xor ((position Qa2) (position Qb2))))", "1"),
        ("(match (position :cond ((position Qa2) (position :ischeck))))", "1"),
        # die erste zutreffende Bedingung entscheidet, "sonst" nur ohne sie
        ("(match (position :cond ((position Qa2) (position Pe2) (position Qa2))))", "0"),
        ("(match (position :cond ((position Qa2) (position :isstalemate) (position Qb2))))", "1"),
        ("(match (position :matchconsecutive ((position :movefrom pd7) (position :movefrom Pe2))))", "2"),
        ("(match (position :sequence ((position :movefrom pd7) (position :movefrom Pe2))))", "1"),
        ("(match (position :moveto [Aa] :repetitioncount >=2))", "1"),
        ("(match (position :moveto [Aa] :repetitioncount >=3))", "0"),
        ("(match (position :moveto [Aa] :repetitioncount 0))", "4"),
        # bis b11 traf ":matchcount 0" jede Partie, ":matchcount 2" auch
        # Schlagfolge mit vier Schlagzuegen
        ("(match (position :moveto [Aa] :matchcount 0))", "4"),
        ("(match (position :moveto [Aa] :matchcount 2))", "0"),
        ("(match (position :moveto [Aa] :matchcount 4))", "1"),
        # je Verschiebung gezaehlt hoechstens zwei (d5, g2), zusammen vier
        ("(match (position :moveto [Aa]d5 :pretransformmatchcount >=2 :shift))", "1"),
        ("(match (position :moveto [Aa]d5 :pretransformmatchcount >=3 :shift))", "0"),
        ("(match (position :moveto [Aa]d5 :matchcount >=3 :shift))", "1"),
        # mit einem Designator: Weiss minus Schwarz *im Designator* (Hilfe),
        # "P" zaehlt also nur die weissen Bauern
        ("(match (position :pawncountdifference P >0))", "5"),
        ("(match (position :pawncountdifference [Pp] >0))", "2"),
        ("(match (position :pawncountdifference [Pp] <0))", "1"),   # 3...Dxg2
        ("(match (position :pawncountdifference P p 0))", "6"),
        ("(match (position :goodbishop B 0 : 3))", "1"),
        ("(match (position :goodbishop B 0% : 100%))", "1"),
        ("(match (position :goodbishop b 0 : 3))", "0"),
    ]

    # Wiederholung (Ausgangsstellung nach vier Halbzuegen), Null (gleiche
    # Stellung, andere Seite am Zug), Verlust (Txa2, Ta1: der schwarze Turm
    # fehlt, sonst gleich), Schieber (beide Koenige eine Linie nach links),
    # Spiegel (Kd1/Ke8 -> Ke1/Kd8). Bis b12 fand der Leser kein einziges
    # Schluesselwort (Invalid_Relation_Keyword), und "(:...)"-lose
    # Relationen trafen jede Partie, weil der Treiber die Stellungen nicht
    # durchlief.
    FAELLE_RELATION = [
        ("(match (position :relation ()))", "1"),
        ("(match (position :relation (:changesidetomove)))", "1"),
        ("(match (position :relation (:ignoresidetomove)))", "2"),
        ("(match (position :relation (:missingpiececount a 1)))", "1"),
        ("(match (position :relation (:missingpiececount A 1 unlimited)))", "0"),
        ("(match (position :relation (:shift)))", "2"),
        ("(match (position :relation (:flip)))", "2"),
        ("(match (position :relation (:flip :shift)))", "3"),
        ("(match (position :relation (:variationsonly)))", "0"),
        ("(match (position Ke1 Ra1 :relation ()))", "1"),
        # nur die Felder der Designatoren zaehlen
        ("(match (position Ke1 Ra1 :relation (:pattern)))", "3"),
        ("(match (position Ke1 Ra1 :relation (:pattern :originalsamecount 3)))", "0"),
    ]

    # Umwandlung (a8=D, Txa8 schlaegt die neue Dame), Springer (a8=S),
    # Freibauern (Weiss a5 b5 d5, Schwarz g7 h7), EnPassant (3.exd6).
    # Bis b13 wies der Leser "~" ab, :accumulate und :sumrange waren nicht
    # umgesetzt. Ein geschlagener Umwandlungsstein behielt in db::Board sein
    # Kennzeichen ("Q~" galt danach fuer den schwarzen Turm auf a8 weiter).
    FAELLE_FIGUREN = [
        ("(match (position N~))", "1"),
        ("(match (position Q~))", "1"),
        ("(match (position U~))", "2"),
        ("(match (position [Q~q~][a1,h1,a8,h8]))", "1"),
        ("(match (position Q~~))", "1"),
        ("(match (position :terminal U~))", "1"),
        ("(match (position :moveto U~))", "1"),
        ("(match (position :moveto U~~))", "1"),
        ("(match (position n~ :flipcolor))", "1"),
        # Hilfe "Using accumulators to count passed pawns"
        ("(match (position Pd2 :piececount [pP][d3-7] 0 :piececount p[c3-7,e3-7] 0 :shift :accumulate wpc :sumrange wpc 3 8))", "1"),
        ("(match (position pd7 :piececount [pP][d2-6] 0 :piececount P[c2-6,e2-6] 0 :shift :accumulate bpc :sumrange bpc 2 8))", "1"),
        ("(match (position :sumrange w 3 8 :sumrange b 2 8 :and ((position Pd2 :piececount [pP][d3-7] 0 :piececount p[c3-7,e3-7] 0 :shift :accumulate w) (position pd7 :piececount [pP][d2-6] 0 :piececount P[c2-6,e2-6] 0 :shift :accumulate b))))", "1"),
        # :accumulate* zaehlt die Farben getrennt, :accumulate mit
        # :flipcolor zusammen (3 + 2)
        ("(match (position :sumrange c 2 2 Pd2 :piececount [pP][d3-7] 0 :piececount p[c3-7,e3-7] 0 :shift :flipcolor :accumulate* c))", "1"),
        ("(match (position :sumrange c 5 5 Pd2 :piececount [pP][d3-7] 0 :piececount p[c3-7,e3-7] 0 :shift :flipcolor :accumulate* c))", "0"),
        ("(match (position :sumrange d 5 5 Pd2 :piececount [pP][d3-7] 0 :piececount p[c3-7,e3-7] 0 :shift :flipcolor :accumulate d))", "1"),
        ("(match (position :sumrange leer 0))", "4"),
        ("(match (position :sumrange leer 1))", "0"),
    ]

    # Einsetzen (2.exd5: Weiss haelt einen Bauern, 4.B@d4), Dame (3.Dxg5,
    # 4.D@d5). Bis b13 wurde "[+]" abgewiesen, und :moveto traf beim
    # Einsetzen nie.
    FAELLE_RESERVE = [
        ("(match (position P[+]))", "1"),
        ("(match (position Q[+]))", "1"),
        ("(match (position q[+]))", "0"),
        ("(match (position :piececount [Pp][+] 1))", "1"),
        ("(match (position :movefrom P[+]))", "1"),
        ("(match (position :movefrom Q[+] :moveto .d5))", "1"),
        ("(match (position :movefrom Q :moveto .d5))", "0"),     # ohne Reserve
        ("(match (position :movefrom Q[*] :moveto .d5))", "1"),
        ("(match (position P[+,a1]))", "1"),
    ]

    ABSAGEN_FIGUREN = [
        ("(match (position .~))", "Invalid_Designator"),
        ("(match (position Q~~~))", "Invalid_Designator"),
    ]

    ABSAGEN_RELATION = [
        ("(match (position :relation (:foo)))", "Invalid_Relation_Keyword"),
        ("(match (position :relation (:missingpiececount A 1 :missingpiececount A 2)))",
         "Invalid_Relation_Keyword"),
    ]

    ABSAGEN_ZUGFOLGE = [
        ("(match (position :line* (e2-e4 d7-d5)))", "Ambiguous_Line_Move"),
        ("(match (position :line* (Pe2-e4 Pd7-d5 Pe4xd5)))", "Ambiguous_Line_Move"),
        ("(match (position :line* (Pe2-e4 Pf7-f6 Qd1-h5+ Pg7-g6)))", "Ambiguous_Line_Move"),
        ("(match (position :line* (Pe2-e4 Pd7-d5) :flipcolor))", "Ambiguous_Line_Move"),
        ("(match (position :line \"e2-Ne4\"))", "Invalid_Line_Move"),
        ("(match (position :pawncountdifference N >0))", "Invalid_Designator"),
        ("(match (position :goodbishop Q 3 : 0))", "Invalid_Designator"),
    ]

    # Schlag (1.e3 b5 2.Lxb5: Schlagpflicht), Letzte (Txb1 schlaegt die
    # letzte Figur), NichtLetzte (Txb1, der Koenig bleibt). In allen dreien
    # gibt es Stellungen mit und ohne Schlagpflicht. Erzwungen ist der
    # schlagende Zug in Schlag und NichtLetzte; in Letzte kann auch der
    # Koenig nach b1 schlagen.
    FAELLE_SCHLAG = [
        ("(match (position :mustcapture))", "3"),
        ("(match (position !:mustcapture))", "3"),
        ("(match (position :captureforced))", "3"),
        ("(match (position :takeslastpiece))", "1"),
        ("(match (position :forced))", "2"),
        ("(match (position :takeslastpiece !:forced))", "1"),
        ("(match (position :halfmovenumber 0 :mustcapture))", "2"),
    ]

    ABSAGEN = [
        ("(match (position :promote Re5))", "Invalid_Promotion_Ranks"),
        ("(match (position BDD))", "Invalid_Rank_In_Square_Designator"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        cls.ziele = {}
        for name, text, art in (("stellung", cls.PGN, "Normal"),
                                ("schlag", cls.SCHLAG, "Antichess"),
                                ("zugfolge", cls.ZUGFOLGE, "Normal"),
                                ("relation", cls.RELATION, "Normal"),
                                ("figuren", cls.FIGUREN, "Normal"),
                                ("reserve", cls.RESERVE, "Crazyhouse")):
            pgn = os.path.join(INSTANZ.heim, name + ".pgn")
            with open(pgn, "w", encoding="utf-8") as f:
                f.write(text)
            ziel = os.path.join(INSTANZ.heim, name + ".sci")
            INSTANZ.frage("::scidc::db::new {%s} %s 0" % (ziel, art))
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, pgn))
            cls.ziele[name] = (ziel, art)

    @classmethod
    def tearDownClass(cls):
        for ziel, art in cls.ziele.values():
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def cql(self, name, abfrage):
        ziel, art = self.ziele[name]
        return INSTANZ.roh("::scidc::view::cql {%s} %s 0 {%s}" % (ziel, art, abfrage))

    def test_partienzahl(self):
        self.assertEqual(INSTANZ.roh("::scidc::db::count games {%s} Normal"
                                     % self.ziele["stellung"][0]), (True, "11"))

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("stellung", abfrage), (True, erwartet))

    def test_schlagschach(self):
        for abfrage, erwartet in self.FAELLE_SCHLAG:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("schlag", abfrage), (True, erwartet))

    def test_absagen(self):
        for abfrage, fehler in self.ABSAGEN:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql("stellung", abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)

    def test_zugfolge_partienzahl(self):
        self.assertEqual(INSTANZ.roh("::scidc::db::count games {%s} Normal"
                                     % self.ziele["zugfolge"][0]), (True, "6"))

    def test_zugfolge(self):
        for abfrage, erwartet in self.FAELLE_ZUGFOLGE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("zugfolge", abfrage), (True, erwartet))

    def test_relation(self):
        for abfrage, erwartet in self.FAELLE_RELATION:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("relation", abfrage), (True, erwartet))

    def test_figuren(self):
        for abfrage, erwartet in self.FAELLE_FIGUREN:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("figuren", abfrage), (True, erwartet))

    def test_figuren_absagen(self):
        for abfrage, fehler in self.ABSAGEN_FIGUREN:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql("figuren", abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)

    def test_reserve(self):
        self.assertEqual(INSTANZ.roh("::scidc::db::count games {%s} Crazyhouse"
                                     % self.ziele["reserve"][0]), (True, "2"))
        for abfrage, erwartet in self.FAELLE_RESERVE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("reserve", abfrage), (True, erwartet))

    def test_relation_absagen(self):
        for abfrage, fehler in self.ABSAGEN_RELATION:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql("relation", abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)

    def test_zugfolge_absagen(self):
        for abfrage, fehler in self.ABSAGEN_ZUGFOLGE:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql("zugfolge", abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)


class TestCqlPartie(unittest.TestCase):
    """Match-Liste, Rest (Paket 42), seit 26.12.15-b1.

    Bis dahin kannte der Leser :eventcategory und :goodgame nicht, wies
    ":startposition *" und ":hasspecialmarker invalidmove" ab, und die
    Bruecke lehnte jede Abfrage mit :comment ab ("comment search"). Neun
    Partien: Cat20 (Kategorie 20, GM, Kommentar "decisive game"), Cat10
    (Kategorie 10, Kommentar "kurz"), Ohne (keine Kategorie), dazu je eine,
    die an genau einer Bedingung von :goodgame scheitert (KurzRemis, Simultan,
    Schnell, Kurz) oder sie ueber eine Wertung erfuellt (Wertung), und
    Roemisch (Kategorie "XV").
    """

    PGN = """[Event "Cat20"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "Carlsen, M"]
[Black "Caruana, F"]
[Result "1-0"]
[EventCategory "20"]
[WhiteTitle "GM"]
[WhiteElo "2850"]
[BlackElo "2820"]
[TimeMode "normal"]
[EventType "tourn"]

1. e4 {Ein decisive game beginnt.} e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6 8. c3 O-O 9. h3 Na5 1-0

[Event "Cat10"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "1/2-1/2"]
[EventCategory "10"]

1. d4 d5 2. c4 e6 {kurz} 1/2-1/2

[Event "Ohne"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "C"]
[Black "D"]
[Result "0-1"]

1. f3 e5 2. g4 Qh4# 0-1

[Event "KurzRemis"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "W KurzRemis"]
[Black "B KurzRemis"]
[Result "1/2-1/2"]
[WhiteTitle "GM"]
[TimeMode "normal"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6 8. c3 O-O 9. h3 Na5 10. Bc2 c5 1/2-1/2

[Event "Simultan"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "W Simultan"]
[Black "B Simultan"]
[Result "1-0"]
[WhiteElo "2500"]
[TimeMode "normal"]
[EventType "simul"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6 8. c3 O-O 9. h3 Na5 10. Bc2 c5 1-0

[Event "Wertung"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "W Wertung"]
[Black "B Wertung"]
[Result "1-0"]
[BlackElo "2400"]
[TimeMode "corr"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6 8. c3 O-O 1-0

[Event "Schnell"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "W Schnell"]
[Black "B Schnell"]
[Result "1-0"]
[WhiteTitle "GM"]
[TimeMode "rapid"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6 8. c3 O-O 9. h3 Na5 10. Bc2 c5 1-0

[Event "Kurz"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "W Kurz"]
[Black "B Kurz"]
[Result "1-0"]
[WhiteTitle "GM"]
[TimeMode "normal"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 1-0

[Event "Roemisch"]
[Site "?"]
[Date "2020.01.01"]
[Round "1"]
[White "W Roemisch"]
[Black "B Roemisch"]
[Result "*"]
[EventCategory "XV"]

1. e4 *
"""

    FAELLE = [
        ("(match :eventcategory >=20)", "1"),
        ("(match :eventcategory >=XX)", "1"),
        ("(match :eventcategory XV)", "1"),         # Tag "XV"
        ("(match :eventcategory 15)", "1"),
        ("(match :eventcategory V XV)", "2"),       # 10 und 15
        ("(match :eventcategory 0)", "6"),          # ohne Angabe
        ("(match :eventcategory 0 :not)", "3"),
        ("(match :eventcategory >=20 :result 1-0)", "1"),
        ("(match :eventcategory 11 unlimited)", "2"),
        ("(match :goodgame)", "2"),                 # Cat20, Wertung
        ("(match !:goodgame)", "7"),
        ('(match :goodgame :event "Wertung")', "1"),
        ('(match :goodgame :event "Simultan")', "0"),
        ('(match :goodgame :event "KurzRemis")', "0"),
        ('(match :goodgame :event "Schnell")', "0"),
        ('(match :goodgame :event "Kurz")', "0"),
        ('(match :comment "decisive game")', "1"),
        ('(match :comment "nichtda")', "0"),
        ('(match :comment "*kurz*")', "1"),         # beendete das Programm
        ('(match :not (match :comment "decisive"))', "8"),
        ('(match :or ((match :comment "kurz") (match :comment "decisive")))', "2"),
        ('(match !:comment "kurz")', "8"),
        ("(match :startposition *)", "9"),
        ("(match :startposition * :not)", "0"),
        ("(match :startposition 518,*)", "9"),
        # ungueltige Zuege lassen sich ueber PGN nicht erzeugen (wie bei
        # :isinvalid); festgehalten ist, dass die Marke gelesen wird
        ("(match :hasspecialmarker invalidmove)", "0"),
        ("(match :not (match :hasspecialmarker invalidmove))", "9"),
    ]

    ABSAGEN = [
        ("(match :eventcategory QQ)", "Positive_Integer_Expected"),
        ("(match :eventcategory)", "Positive_Integer_Expected"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, "partie.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "partie.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def cql(self, abfrage):
        return INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (self.ziel, abfrage))

    def test_partienzahl(self):
        self.assertEqual(INSTANZ.frage("::scidc::db::count games {%s} Normal" % self.ziel), "9")

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql(abfrage), (True, erwartet))

    def test_absagen(self):
        for abfrage, fehler in self.ABSAGEN:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql(abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)

    def test_programm_lebt(self):
        self.cql('(match :comment "*")')
        self.cql('(match :comment "?")')
        self.assertEqual(INSTANZ.frage("expr {1 + 1}"), "2")


class TestCqlTagging(unittest.TestCase):
    """Tagging (:forany, "$name", :tagmatch), seit 26.12.15-b2.

    Bis dahin wies der Leser :forany und :tagmatch ab, "$name" galt als
    ungueltiger Designator. Ausserdem verlangte die Match-Liste, dass alle
    ihre Stellungslisten in *derselben* Stellung treffen; die Hilfe ("The
    match list") verlangt nur, dass jede irgendeine Stellung trifft. Ohne
    das traf keines der vier Tagging-Beispiele der Hilfe.

    Turm (ein Turm besucht alle vier Ecken), ZweiTuerme (zwei Tuerme teilen
    sie sich -- ohne Tags nicht zu unterscheiden), Springer (Matt mit dem
    ersten Springerzug), Spaeter (Matt mit dem zweiten), Excelsior (b2-b8=D).
    """

    PGN = """[Event "Turm"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/8/3k4/8/8/3K4/8/R7 w - - 0 1"]

1. Rh1 Kc5 2. Rh8 Kd6 3. Ra8 Ke6 *

[Event "ZweiTuerme"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/8/3k4/8/8/3K4/8/R6R w - - 0 1"]

1. Rh8 Kc5 2. Ra8 Kd6 *

[Event "Springer"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "6rk/6pp/8/6N1/8/8/8/K7 w - - 0 1"]

1. Nf7# *

[Event "Spaeter"]
[Site "?"]
[Date "????.??.??"]
[Round "4"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "6rk/6pp/8/8/p7/5N2/8/K7 w - - 0 1"]

1. Ng5 a3 2. Nf7# *

[Event "Excelsior"]
[Site "?"]
[Date "????.??.??"]
[Round "5"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "7k/8/8/8/8/8/1P6/K7 w - - 0 1"]

1. b4 Kg8 2. b5 Kf8 3. b6 Ke8 4. b7 Kd7 5. b8=Q *
"""

    ECKEN = "(position $rook[a1]) (position $rook[h1]) (position $rook[h8]) (position $rook[a8])"

    FAELLE = [
        ("(match :forany rook [rR] " + ECKEN + ")", "1"),
        ("(match (position Ra1) (position Rh1) (position Rh8) (position Ra8))", "2"),
        # Hilfe, viertes Beispiel; ohne Tag traefe auch Spaeter nicht
        ("(match :forany knight N (position :movefrom $knight :matchcount 1)"
         " (position :mate :attackcount $knight k 1))", "1"),
        ("(match :forany knight N (position :attackcount $knight k 1))", "2"),
        # die Umwandlung aendert die Marke nicht
        ("(match :forany p P (position :tagmatch p Q))", "1"),
        ("(match :forany pawn [Pp] (position :movefrom $pawn :promote U))", "1"),
        ("(match :forany pawn [Pp] (position :initial :tagmatch pawn [Pp]?[27]))", "3"),
        # zwei Tags nie an dieselbe Marke
        ("(match :forany a R :forany b R (position $a[a1] $b[h1]))", "1"),
        ("(match :forany a R :forany b R)", "1"),
        ("(match :forany a R)", "2"),
        ("(match :forany k K (position $k[d3]))", "2"),
        ("(match :forany k [Kk] (position :piececount $k 1))", "5"),
        ("(match :forany q Q (position $q))", "1"),   # Kandidat erst nach der Umwandlung
        ("(match :forany c A (position :btm :attackcount $c k 1 :matchcount >=1 :flipcolor))", "2"),
        # Transformationen verschieben die Felder der Angabe, nicht die Figur
        # (seit b4; vorher blieben sie stehen): c6 gespiegelt ist f3 (Spaeter)
        ("(match :forany n N (position $n[c6] :flip))", "1"),
        ("(match :forany n N (position $n[c6]))", "0"),
        ("(match :forany k k (position $k[d3] :flipcolor))", "2"),   # Kd6
        ("(match :forany k k (position $k[d3]))", "0"),
        # "?[27]": Reihenmenge, so im Tagging-Beispiel der Hilfe
        ("(match (position [Pp]?[27]))", "3"),
        ("(match (position Pb[27]))", "1"),
    ]

    ABSAGEN = [
        ("(match :forany x R :forany y R :forany z R)", "Invalid_Tag_Name"),
        ("(match :forany a R :forany a R)", "Invalid_Tag_Name"),
        ("(match :forany R)", "Invalid_Tag_Name"),
        ("(match (position $nichtda))", "Invalid_Designator"),
        ("(match :forany a $a)", "Invalid_Designator"),
        ("(match (position :tagmatch nichtda R))", "Invalid_Tag_Name"),
        ("(match :not (match :forany x R))", "Keyword_Not_Implemented"),
        ("(match (position P?[]))", "Missing_Rank_In_Square_Designator"),
        ("(match (position P?[29]))", "Invalid_Rank_In_Square_Designator"),
        # Hilfe: Tags nicht zusammen mit :relation (seit b4)
        ("(match :forany r R (position :relation ()))", "Tag_With_Relation"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, "tagging.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "tagging.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def cql(self, abfrage):
        return INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (self.ziel, abfrage))

    def test_partienzahl(self):
        self.assertEqual(INSTANZ.frage("::scidc::db::count games {%s} Normal" % self.ziel), "5")

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql(abfrage), (True, erwartet))

    def test_absagen(self):
        for abfrage, fehler in self.ABSAGEN:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql(abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)

    def test_ohne_tags_danach(self):
        # der Tag-Zustand der letzten Suche wirkt nicht nach
        self.cql("(match :forany k K (position $k[d3]))")
        self.assertEqual(self.cql("(match (position Kd3))"), (True, "2"))


class TestCqlFolgeVorwaerts(unittest.TestCase):
    """Folgen werten vorwaerts aus, seit 26.12.15-b3.

    Bis dahin schlossen :sequence, :gappedsequence, :matchconsecutive und
    :line an der aktuellen Stellung ab statt dort zu beginnen (Hilfe:
    "beginning with the current position"). Fuer sich allein aendert das am
    Treffer einer Partie nichts; mit weiteren Bedingungen derselben Liste
    (":initial", "Ra1") traf die Folge nie oder an der falschen Stellung --
    so das Excelsior-Beispiel der Hilfe. Partien wie in TestCqlTagging.
    """

    FAELLE = [
        ("(match (position :initial :gappedsequence ((position :promote U))))", "1"),
        ("(match (position :initial :sequence ((position) (position :movefrom k))))", "3"),
        # Hilfe, Tagging, zweites Beispiel (Excelsior)
        ("(match :forany pawn [Pp] (position :initial :tagmatch pawn [Pp]?[27]"
         " :gappedsequence ((position :movefrom $pawn :promote U))))", "1"),
        ("(match (position Ra1 :sequence ((position :movefrom Ra1) (position))))", "2"),
        ("(match (position Rh1 :sequence ((position :movefrom Ra1) (position))))", "0"),
        ("(match (position :sequence ((position :movefrom R) (position :movefrom k)"
         " (position :movefrom R) (position :movefrom k) (position :movefrom R))))", "1"),
        ("(match (position :gappedsequence ((position Rh8) (position Ra8))))", "2"),
        ("(match (position :gappedsequence ((position Ra8) (position Rh8))))", "1"),
        ("(match (position :initial :matchconsecutive ((position :movefrom k) (position :movefrom R))))", "2"),
        ("(match (position :initial :line \"Ra1-h1 kd6-c5\"))", "1"),
        ("(match (position :initial :line \"Rh1-h8\"))", "1"),   # ZweiTuerme
        ("(match (position :initial :line \"Rh8-a8\"))", "0"),
        ("(match (position :line \"Rh8-a8\"))", "1"),             # Turm, dritter Zug
        ("(match :forany r R (position $r[a1] :gappedsequence ((position $r[h8]))))", "1"),
        # die Folge passt nicht mehr hinter das Partieende
        ("(match (position :terminal :sequence ((position) (position))))", "0"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, "folge.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(TestCqlTagging.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "folge.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                             % (self.ziel, abfrage)), (True, erwartet))


class TestCqlTransformRest(unittest.TestCase):
    """Reste der Transformationen, seit 26.12.15-b5.

    :fen meldete unter einer Transformation "nicht umgesetzt"; jetzt wird
    die Stellung umgerechnet. Beim reinen Farbwechsel tauschen auch
    Zugrecht und Rochaderechte, nach Spiegelung oder Verschiebung zaehlen
    nur Figuren und Zugrecht. :iscastling tauschte beim Farbwechsel die
    Seiten nicht (anders als :castling). Die :pretransform...-Zaehler
    stimmten schon -- die Faelle sichern sie ab.

    Seit 26.12.19-b15: die Designatoren in :missingpiececount und
    :newpiececount einer Relation wirken untransformiert (Hilfe "Relation
    List"). Die Kopien lesen sie zwar mitgedreht ein, ausgewertet wird aber
    nur die Relation der urspruenglichen Liste (Position::match) -- die
    Faelle halten das fest; am alten Stand ebenso gruen.
    """

    PGN = """[Event "Fen"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/4P3/R3K3 w Q - 0 1"]

1. Ra2 Kd7 *

[Event "Rochade"]
[White "C"]
[Black "D"]
[Result "*"]

1. e3 e5 2. Qe2 Nf6 3. Qd1 Be7 4. Qe2 O-O *

[Event "Turmverlust"]
[White "E"]
[Black "F"]
[Result "*"]
[SetUp "1"]
[FEN "r3k3/8/8/8/8/8/8/R3K3 w - - 0 1"]

1. Rxa8+ Ke7 2. Ra1 Ke8 *
"""

    FAELLE = [
        # :fen unter Farbwechsel: Figuren, Zugrecht und Rochaderecht getauscht
        ("(match (position :fen \"r3k3/4p3/8/8/8/8/8/4K3 b q - 0 1\" :flipcolor))", "1"),
        ("(match (position :fen \"r3k3/4p3/8/8/8/8/8/4K3 b q - 0 1\"))", "0"),
        ("(match (position :fen \"r3k3/4p3/8/8/8/8/8/4K3 b - - 0 1\" :flipcolor))", "0"),
        # nach Verschiebung und Spiegelung nur Figuren und Zugrecht
        ("(match (position :fen \"5k2/8/8/8/8/8/5P2/1R3K2 w - - 0 1\" :shifthorizontal))", "1"),
        ("(match (position :fen \"5k2/8/8/8/8/8/5P2/1R3K2 w - - 0 1\"))", "0"),
        ("(match (position :fen \"3k4/8/8/8/8/8/3P4/3K3R w - - 0 1\" :flipvertical))", "1"),
        ("(match (position :fen \"4k3/8/8/8/8/8/4P3/R3K3 b Q - 0 1\" :flipdihedral))", "0"),
        # :iscastling: Schwarz rochiert kurz, Weiss nie
        ("(match (position :iscastling K))", "0"),
        ("(match (position :iscastling K :flipcolor))", "1"),
        # :pretransformmatchcount zaehlt je Kopie: die Kopie "Qd1" zieht
        # zweimal, ueber alle Kopien zieht die Dame dreimal
        ("(match (position :movefrom Qe2 :pretransformmatchcount 2 :shift))", "1"),
        ("(match (position :movefrom Qe2 :matchcount 2 :shift))", "0"),
        ("(match (position :movefrom Qe2 :matchcount 3 :shift))", "1"),
        ("(match (position Qd1 :pretransformrepetitioncount 3 :shift))", "1"),
        ("(match (position Qd1 :repetitioncount 3 :shift))", "0"),
        # Relation: der schwarze Turm a8 fehlt am Ende, sonst gleich
        ("(match (position :relation (:missingpiececount r 1)))", "1"),
        ("(match (position :relation (:missingpiececount R 1)))", "0"),
        ("(match (position :flipcolor :relation (:missingpiececount R 1)))", "0"),
        ("(match (position :shifthorizontal :relation (:missingpiececount rb8 1)))", "0"),
        ("(match (position :shifthorizontal :relation (:missingpiececount ra8 1)))", "1"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, "trest.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "trest.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                             % (self.ziel, abfrage)), (True, erwartet))


class TestPgnUngueltigesUtf8(unittest.TestCase):
    """Ungueltige UTF-8-Folgen in den Namen einer PGN-Datei (seit 26.12.19-b15).

    Rest von H3 des Audits vom 08.11.2026: die Namensbasis prueft
    "::sys::utf8::validate(name)" nur mit M_REQUIRE. Gemessen: der PGN-Leser
    repariert vorher, in allen drei Schreibformaten kommen beide Partien an,
    und die Datei laesst sich wieder oeffnen.
    """

    PGN = (b'[Event "E\xff\xfe"]\n[Site "S\xc3"]\n[Date "2026.01.01"]\n[Round "1"]\n'
           b'[White "W\xe9\x80"]\n[Black "B\xf0\x9f"]\n[Result "*"]\n\n1. e4 *\n\n'
           b'[Event "E2"]\n[White "Gr\xfc\xdf"]\n[Black "X"]\n[Result "*"]\n\n1. d4 *\n')

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

    def test_import_und_wiederoeffnen(self):
        pgn = os.path.join(INSTANZ.heim, "utf8kaputt.pgn")
        with open(pgn, "wb") as f:
            f.write(self.PGN)
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        for ext in ("sci", "si4", "si5"):
            with self.subTest(format=ext):
                z = os.path.join(INSTANZ.heim, "utf8kaputt." + ext)
                INSTANZ.frage("::scidc::db::new {%s} Normal 0" % z)
                INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (z, z))
                try:
                    INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog utf-8 ::probeProgress {}"
                                  % (z, pgn))
                    self.assertEqual(INSTANZ.frage("::scidc::db::count games {%s} Normal" % z), "2")
                finally:
                    INSTANZ.roh("::scidc::db::close {%s}" % z)
                self.assertEqual(INSTANZ.roh(
                    "::scidc::db::load {%s} ::probeProgress {} -readonly 1; "
                    "set x [::scidc::db::count games {%s} Normal]; "
                    "::scidc::db::close {%s}; set x" % (z, z, z)), (True, "2"))


class TestCqlAbschluss(unittest.TestCase):
    """Abschluss der CQL, seit 26.12.15-b6.

    :exclude, :preceding und :reset waren "nicht umgesetzt", :cut ohne
    Teilliste setzte nur den Rueckruf. "~" galt nicht in Angriffen und
    :power. Strahlen trafen praktisch nie (Folgeangaben ab Index 2, letzte
    Ausgangsfigur uebergangen, Diagonale aus den falschen Feldern). Glieder
    einer Folge wurden je Startstellung erneut ausgewertet, Zaehler darin
    liefen mehrfach. In db::Board blieb das Kennzeichen einer geschlagenen umgewandelten
    Figur stehen (dazu Lage 2: Board.captured_promoted_piece_leaves_no_mark).
    """

    PGN = """[Event "Fen"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/4P3/R3K3 w Q - 0 1"]

1. Ra2 Kd7 *

[Event "Rochade"]
[White "C"]
[Black "D"]
[Result "*"]

1. e3 e5 2. Qe2 Nf6 3. Qd1 Be7 4. Qe2 O-O *

[Event "Doppelangriff"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "r6k/2P5/8/8/8/8/Q7/4K3 w - - 0 1"]

1. c8=Q+ Kh7 *

[Event "Kennzeichen"]
[White "C"]
[Black "D"]
[Result "*"]
[SetUp "1"]
[FEN "1r2k3/P7/8/8/8/8/8/R3K3 w - - 0 1"]

1. a8=Q Rxa8 2. Rxa8+ Ke7 *

[Event "Diagonale"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "7k/8/8/8/8/2n5/8/B3K3 w - - 0 1"]

1. Kd1 Kg8 *

[Event "Turm"]
[Site "?"]
[Date "????.??.??"]
[Round "1"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/8/3k4/8/8/3K4/8/R7 w - - 0 1"]

1. Rh1 Kc5 2. Rh8 Kd6 3. Ra8 Ke6 *

[Event "ZweiTuerme"]
[Site "?"]
[Date "????.??.??"]
[Round "2"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/8/3k4/8/8/3K4/8/R6R w - - 0 1"]

1. Rh8 Kc5 2. Ra8 Kd6 *

[Event "Springer"]
[Site "?"]
[Date "????.??.??"]
[Round "3"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "6rk/6pp/8/6N1/8/8/8/K7 w - - 0 1"]

1. Nf7# *

[Event "Spaeter"]
[Site "?"]
[Date "????.??.??"]
[Round "4"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "6rk/6pp/8/8/p7/5N2/8/K7 w - - 0 1"]

1. Ng5 a3 2. Nf7# *

[Event "Excelsior"]
[Site "?"]
[Date "????.??.??"]
[Round "5"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "7k/8/8/8/8/8/1P6/K7 w - - 0 1"]

1. b4 Kg8 2. b5 Kf8 3. b6 Ke8 4. b7 Kd7 5. b8=Q *

[Event "ZweiLaeufer"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "8/8/3k4/8/8/3K4/7R/R7 w - - 0 1"]

1. Rh8 Kc5 2. R1a8 Kd6 *

"""

    FAELLE = [
        # :exclude: ein spaeterer Treffer schliesst die Partie aus
        ('(match (position :movefrom Qd1 :exclude (position :iscastling k)))', "0"),
        ('(match (position :movefrom Qd1 :exclude (position :iscastling K)))', "1"),
        ('(match (position :movefrom Qe2 :exclude))', "0"),
        # :cut ohne Teilliste beendet die Suche nach dem Treffer der Liste
        ('(match (position :movefrom Qd1 :cut) (position :iscastling k))', "0"),
        ('(match (position :movefrom Qd1) (position :iscastling k))', "1"),
        # :preceding: die :cut-Teilliste geht allen Bedingungen vor
        ('(match (position :movefrom Qe2 :cut (position :preceding :movefrom Qe2)))', "0"),
        ('(match (position :movefrom Qe2 :cut (position :movefrom Qe2)))', "1"),
        # :reset leert den Zaehler vor der Liste (je Stellung ohnehin)
        ('(match (position :and ((position :accumulate a K) (position :accumulate a k :sumrange a 2))))', "11"),
        ('(match (position :and ((position :accumulate a K) (position :reset a :accumulate a k :sumrange a 2))))', "0"),
        # "~" in Angriffen: Doppelangriff von Q~ und Q~~ auf den Turm
        ('(match (position :attackcount Q~ r 1))', "2"),
        ('(match (position :attackcount Q r 2))', "1"),
        # "~" bei :power (am Anfang ist keine Dame umgewandelt)
        ('(match (position :initial :power Q~ 0))', "11"),
        # geschlagene umgewandelte Dame: der spaetere Turm auf a8 ist kein R~
        ('(match (position :terminal R~))', "0"),
        # Strahlen
        ('(match (position :ray (Q r)))', "2"),
        ('(match (position :ray (Q~~ r)))', "1"),
        ('(match (position :ray (Q . r)))', "1"),
        ('(match (position :raydiagonal (B n k)))', "1"),
        ('(match (position :raydiagonal (B . . n)))', "0"),
        ('(match (position :rayattack (B n)))', "1"),
        # Zaehler in Folgegliedern: jede Stellung einmal
        ('(match (position :gappedsequence ((position :movefrom Q :matchcount 3))))', "1"),
        # alt: der Zaehler lief bei jeder Startstellung weiter und kam auf 4
        ('(match (position :gappedsequence ((position :movefrom Q :matchcount 4 100))))', "0"),
        ('(match (position :matchconsecutive ((position :movefrom Q :matchcount 3) (position))))', "1"),
        # Tags mit den neuen Treibern: in "ZweiLaeufer" erreicht je ein
        # anderer Turm h8 und a8, das zaehlt nur ohne Tag
        ('(match :forany r R (position $r[h8]) (position $r[a8]))', "1"),
        ("(match (position R[h8]) (position R[a8]))", "3"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, cls.__name__.lower() + ".pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, cls.__name__.lower() + ".sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                             % (self.ziel, abfrage)), (True, erwartet))


class TestCqlWertung(TestCqlAbschluss):
    """Wertungen in der CQL-Suche genau nach Art, seit 26.12.16-b2.

    GameInfo::findRating faellt ohne Wertung der verlangten Art auf die Elo
    zurueck -- gewollt fuer Partienliste und Sortierung. In der Suche traf
    damit ":rating ECF 1500 1600" eine Partie, die nur Elo fuehrt, und
    ":goodgame" hielt Elo 1550 ueber "ECF >= 220" fuer stark.
    """

    PGN = """[Event "NurElo"]
[White "Erster, A"]
[Black "Zweiter, B"]
[Result "1-0"]
[TimeMode "normal"]
[WhiteElo "1550"]
[BlackElo "1500"]

1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. c3 Nf6 5. d4 exd4 6. cxd4 Bb4+ 7. Bd2 Bxd2+ 8. Nbxd2 d5 9. exd5 Nxd5 1-0

[Event "MitECF"]
[White "Dritter, C"]
[Black "Vierter, D"]
[Result "0-1"]
[TimeMode "normal"]
[WhiteECF "150"]
[BlackECF "140"]

1. d4 d5 2. c4 e6 3. Nc3 Nf6 4. Bg5 Be7 5. e3 O-O 6. Nf3 h6 7. Bh4 b6 8. cxd5 Nxd5 9. Bxe7 Qxe7 0-1

[Event "StarkeElo"]
[White "Fuenfter, E"]
[Black "Sechster, F"]
[Result "1-0"]
[TimeMode "normal"]
[WhiteElo "2400"]
[BlackElo "2380"]

1. c4 e5 2. Nc3 Nf6 3. Nf3 Nc6 4. g3 d5 5. cxd5 Nxd5 6. Bg2 Nb6 7. O-O Be7 8. d3 O-O 9. a3 Be6 1-0

"""

    FAELLE = [
        ("(match :rating ECF 1500 1600)", "0"),
        ("(match :rating ECF 100 200)", "1"),
        ("(match :rating Elo 1500 1600)", "1"),
        ("(match :rating DWZ 1 3000)", "0"),
        ("(match :goodgame)", "1"),
        ("(match :averagerating ECF 145 145)", "1"),
        ("(match :averagerating Elo 1525 1525)", "1"),
        ("(match :ratingdifference ECF 10 10)", "1"),
        ("(match :ratingdifference ECF 50 50)", "0"),
    ]


class TestCqlReset(TestCqlAbschluss):
    """:reset mit Transformationen, seit 26.12.19-b1.

    Bis dahin leerte ":reset" den Zaehler nur einmal je Stellung, und
    ":sumrange" sah erst die Summe ueber alle Transformationen. Das
    Tripelbauern-Beispiel der Hilfe zaehlte damit alle Bauern einer Farbe
    und traf auch eine Partie mit Doppelbauer und einem dritten Bauern. Jetzt
    zaehlt jeder Schritt der zuletzt genannten Transformation fuer sich.
    """

    PGN = """[Event "TripelWeiss"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/4P3/4P3/8/4P3/4K3 w - - 0 1"]

1. Kf1 Kf8 *

[Event "DoppelWeiss"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/4P3/8/3PP3/4K3 w - - 0 1"]

1. Kf1 Kf8 *

[Event "TripelSchwarz"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/2p5/2p5/2p5/8/8/8/4K3 w - - 0 1"]

1. Kf1 Kf8 *

[Event "Verteilt"]
[White "A"]
[Black "B"]
[Result "*"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/PPP5/4K3 w - - 0 1"]

1. Kf1 Kf8 *

"""

    FAELLE = [
        # Hilfebeispiel: Tripelbauern je Farbe
        ('(match (position :reset acc P[e2] :flipcolor :accumulate* acc :sumrange acc 3 :shiftvertical :shifthorizontal))', "2"),
        # Doppelbauern nach demselben Muster
        ('(match (position :reset acc P[e2] :flipcolor :accumulate* acc :sumrange acc 2 :shiftvertical :shifthorizontal))', "1"),
        # die empfohlene Fassung der Hilfe trifft dieselben Partien
        ("(match (position :piececount P[d2-7] 3 6 :shifthorizontal :flipcolor))", "2"),
        ("(match (position :pawncount triple >0))", "2"),
        # ohne :reset: alle Bauern einer Farbe, ueber alle Linien
        ('(match (position P[e2] :flipcolor :accumulate* acc :sumrange acc 3 :shiftvertical :shifthorizontal))', "4"),
        # :reset ohne Transformation: ein Treffer je Liste, kein Zaehlen von Figuren
        # (die Partie mit schwarzen Tripelbauern hat keinen weissen Bauern)
        ("(match (position :reset acc :accumulate acc P :sumrange acc 1))", "3"),
        ("(match (position :reset acc :accumulate acc P :sumrange acc 2))", "0"),
    ]


class TestAbmeldung(unittest.TestCase):
    """Abmeldung ueber den Sitzungsverwalter, seit 26.12.19-b2.

    SmInteractRequest hatte einen Zweig fuer das Schreiben im Hintergrund,
    das es nicht gibt; er benutzte $parent, ohne es zu setzen. Die Bruecke
    nahm "-background" an und gab dieselbe Antwort wie ohne. Beides ist
    entfallen; ohne laufendes Schreiben stimmt die Anwendung der Abmeldung zu.
    """

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")

    def test_ohne_schreiben(self):
        self.assertEqual(INSTANZ.roh("::scidc::app::writing"), (True, ""))
        self.assertEqual(INSTANZ.roh("::application::SmInteractRequest 0"), (True, "1"))

    def test_keine_hintergrund_option(self):
        ok, antwort = INSTANZ.roh("::scidc::app::writing -background yes")
        self.assertFalse(ok, antwort)
        ok, rumpf = INSTANZ.roh("info body ::application::SmInteractRequest")
        self.assertTrue(ok)
        self.assertNotIn("-background", rumpf)


class TestCqlSchnellerPfad(unittest.TestCase):
    """Schneller Lesepfad der CQL-Suche, seit 26.12.19-b3.

    Braucht eine Abfrage nur Stellungen und Zuege der Hauptlinie, liest die
    Suche die Zuege als Zugnummern (Database::loadMainline) statt jede
    Partie als Game. Ein erster Anlauf nahm dafuer den asynchronen Leser der
    Zugliste: der liest von der Platte, sah die frisch importierten Partien
    nicht ("read error") und hinterliess den Blockspeicher so, dass die
    Datenbank sich nicht mehr schliessen liess. Die Gleichheit der Treffer
    pruefen die uebrigen CQL-Faelle, die fast alle hier durchlaufen.
    """

    PGN = """[Event "A"]
[Result "1-0"]

1. e4 e5 2. Qh5 Nc6 3. Bc4 Nf6 4. Qxf7# 1-0

[Event "B"]
[Result "*"]

1. d4 d5 2. c4 *

"""

    def test_suchen_schliessen_neu_anlegen(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, "schnell.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)
        ziel = os.path.join(INSTANZ.heim, "schnell.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (ziel, pgn))
        for abfrage, erwartet in (("(match (position :mate))", "1"),
                                  ("(match (position :movefrom P :moveto .c4))", "1"),
                                  ("(match (position :terminal :piececount [Pp] 16 16))", "1")):
            self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                         % (ziel, abfrage)), (True, erwartet), abfrage)
        self.assertEqual(INSTANZ.roh("::scidc::db::close {%s}" % ziel), (True, ""))
        # wirklich geschlossen: sonst meldet new "already exists"
        self.assertEqual(INSTANZ.roh("::scidc::db::new {%s} Normal 0" % ziel), (True, ""))
        INSTANZ.roh("::scidc::db::close {%s}" % ziel)


class TestCqlStufen(unittest.TestCase):
    """Schneller Lesepfad Zug fuer Zug, seit 26.12.19-b5/b6.

    b5 las zuerst acht Halbzuege und die Hauptlinie erst ganz, wenn die
    Abfrage dann nicht entschieden war; seit b6 liest ein fortsetzbarer
    Decoder (db::LineCursor) je vier Halbzuege nach. C hat acht Halbzuege
    (genau zwei Teile, das Ende kommt erst mit dem dritten, leeren Aufruf),
    D neun. Wird eine gekappte Zeile fuer die ganze gehalten, steht D mit
    dem Koenig auf e1 am Ende und hat nie rochiert -- alle Abfragen liefen
    dann falsch. Die beiden kurzen Partien vorweg enden mitten im ersten
    Teil.
    """


    PGN = """[Event "K1"]
[Result "*"]

1. e4 e5 *

[Event "K2"]
[Result "*"]

1. d4 d5 *

[Event "C"]
[Result "*"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 *

[Event "D"]
[Result "*"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O *

"""

    ERWARTET = (("(match (position :terminal Ke1))", "3"),
                ("(match (position :movefrom K))", "1"),
                ("(match (position :terminal Kg1))", "1"),
                ("(match (position :initial Ke1) (position :terminal Kg1))", "1"))

    def test_grenze_der_ersten_stufe(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "stufen.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)
        for endung in ("sci", "si4"):
            ziel = os.path.join(INSTANZ.heim, "stufen." + endung)
            INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            try:
                INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                              % (ziel, pgn))
                for abfrage, erwartet in self.ERWARTET:
                    with self.subTest(endung=endung, abfrage=abfrage):
                        self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                                     % (ziel, abfrage)), (True, erwartet))
            finally:
                INSTANZ.roh("::scidc::db::close {%s}" % ziel)


class TestCqlSpielerangabenScid(unittest.TestCase):
    """Titel und Wertungen ausser Elo in Scid-Formaten, seit 26.12.19-b8.

    Der Index von si3/si4/si5 fuehrt Titel, Verband und Wertungen ausser Elo
    nicht; nach dem Wiederoeffnen stehen Titel und Wertungen nur noch in den
    Tags der Partie. ":title GM" oder ":rating DWZ" fanden dann nichts --
    direkt nach dem Import (Angaben noch im Speicher) und in SCI dagegen
    schon. Den Verband schrieb der si3-Encoder bis 26.12.19-b10 gar nicht
    (m_ignore, siehe TestScidTagUmlauf); seither trifft auch der letzte Fall. (":goodgame" liest Titel und Wertungen ebenso, verlangt aber den
    Zeitmodus, den der Scid-Index auch nicht fuehrt.)
    """

    PGN = """[Event "E"]
[Site "Berlin GER"]
[Date "2000.01.01"]
[White "Weiss, A"]
[Black "Schwarz, B"]
[Result "1-0"]
[WhiteElo "2500"]
[BlackElo "2300"]
[WhiteTitle "GM"]
[BlackTitle "IM"]
[WhiteCountry "GER"]
[WhiteDWZ "2400"]
[BlackDWZ "2200"]

1. e4 e5 2. Nf3 Nc6 3. Bb5 a6 4. Ba4 Nf6 5. O-O Be7 6. Re1 b5 7. Bb3 d6
8. c3 O-O 1-0

[Event "F"]
[Result "*"]

1. d4 d5 *

"""

    ERWARTET = (("(match :whitetitle GM)", "1"),
                ("(match :blacktitle GM)", "0"),
                ("(match :title IM)", "1"),
                ("(match :whiterating DWZ 2300 2500)", "1"),
                ("(match :rating DWZ 2100 2300)", "1"),
                ("(match :averagerating DWZ 2250 2350)", "1"),
                ("(match :elo 2400 2600)", "1"),
                ("(match :whitecountry GER)", "1"),
                ("(match :blackcountry GER)", "0"))

    def test_nach_dem_wiederoeffnen(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "spieler.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)
        for endung in ("si4", "si5"):
            ziel = os.path.join(INSTANZ.heim, "spieler." + endung)
            INSTANZ.frage("::scidc::db::new {%s} Normal 0" % ziel)
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, pgn))
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
            INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)
            try:
                for abfrage, erwartet in self.ERWARTET:
                    with self.subTest(endung=endung, abfrage=abfrage):
                        self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                                     % (ziel, abfrage)), (True, erwartet))
            finally:
                INSTANZ.roh("::scidc::db::close {%s}" % ziel)


class TestScidTagUmlauf(unittest.TestCase):
    """Annotator, Spielerland und ferne EventDate in si4/si5, seit 26.12.19-b10.

    Der si3-Encoder fuehrte WhiteCountry, BlackCountry, Annotator und
    EventDate in seiner Ausschlussliste; die Schluessel 241-243/245, die er
    (wie Scid) dafuer hat, waren unerreichbar. Ein Umlauf PGN -> si4 -> PGN
    verlor die vier Tags, in SCI blieben sie. Die ferne EventDate (mehr als
    drei Jahre vom Datum) braucht den Schluessel 245; eine nahe steht im
    Index und lief schon vorher. Der zweite Teil prueft, dass die Tag-Auswahl
    des Exports fuer diese Schluessel gilt wie bei SCI.
    """

    PGN = """[Event "E"]
[Site "Berlin GER"]
[Date "2000.01.01"]
[White "Weiss, A"]
[Black "Schwarz, B"]
[Result "1-0"]
[WhiteCountry "GER"]
[BlackCountry "FRA"]
[Annotator "Kommentator, K"]
[EventDate "1990.05.05"]

1. e4 e5 1-0

[Event "F"]
[Date "2000.01.01"]
[White "C"]
[Black "D"]
[Result "*"]
[EventDate "1999.12.30"]

1. d4 d5 *

"""

    ERWARTET = ('[WhiteCountry "GER"]', '[BlackCountry "FRA"]',
                '[Annotator "Kommentator, K"]', '[EventDate "1990.05.05"]',
                '[EventDate "1999.12.30"]')

    def exportiere(self, quelle, ziel, tags="{}"):
        INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1" % quelle)
        try:
            self.assertEqual(INSTANZ.roh("::scidc::view::export {%s} Normal 0 {%s} 0 0 utf-8 0 %s {}"
                                         " ::probeProgress {} ::probeLog {}" % (quelle, ziel, tags)),
                             (True, "2 0"))
        finally:
            INSTANZ.roh("::scidc::db::close {%s}" % quelle)

    def test_umlauf(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "umlauf.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)
        for endung in ("si4", "si5"):
            db = os.path.join(INSTANZ.heim, "umlauf." + endung)
            INSTANZ.frage("::scidc::db::new {%s} Normal 0" % db)
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (db, db))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}" % (db, pgn))
            INSTANZ.frage("::scidc::db::close {%s}" % db)
            aus = os.path.join(INSTANZ.heim, "umlauf-%s.pgn" % endung)
            self.exportiere(db, aus)
            with open(aus, encoding="utf-8") as f:
                text = f.read()
            for zeile in self.ERWARTET:
                with self.subTest(endung=endung, zeile=zeile):
                    self.assertIn(zeile, text)

            # Auswahl: nur die Laender, Annotator bleibt weg
            teil = os.path.join(INSTANZ.heim, "teil." + endung)
            self.exportiere(db, teil, "{WhiteCountry BlackCountry}")
            aus2 = os.path.join(INSTANZ.heim, "teil-%s.pgn" % endung)
            self.exportiere(teil, aus2)
            with open(aus2, encoding="utf-8") as f:
                text = f.read()
            with self.subTest(endung=endung, auswahl=True):
                self.assertIn('[WhiteCountry "GER"]', text)
                self.assertNotIn("Annotator", text)


class TestDreischachNachScid(unittest.TestCase):
    """Dreischach in Scid-Datenbanken, seit 26.12.19-b4.

    Scid fuehrt Dreischach als "Normal" mit dem Tag "Variant". Der Export
    einer Dreischach-Datenbank nach SI4, den der Dialog anbietet, endete in
    einer Zusicherung (Database::exportGames fragte das Format der Quelle
    statt des Ziels). Seit b4 geht auch die CQL-Suche in Scid-Formaten den
    schnellen Lesepfad; der si3-Decoder meldet dafuer das Tag mit, sonst
    zaehlte das Brett die Schachs nicht (":ischeck 2 2" ergab dann 0).
    """

    PGN = """[Event "Drei"]
[Variant "Three-check"]
[Result "*"]

1. e4 f5 2. Qh5+ g6 3. Qxg6+ hxg6 *

"""

    def test_export_und_suche(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "drei.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(self.PGN)
        quelle = os.path.join(INSTANZ.heim, "drei.sci")
        INSTANZ.frage("::scidc::db::new {%s} ThreeCheck 0" % quelle)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (quelle, quelle))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (quelle, pgn))
        INSTANZ.frage("::scidc::db::close {%s}" % quelle)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % quelle)
        try:
            for endung in ("si4", "si5"):
                with self.subTest(endung=endung):
                    ziel = os.path.join(INSTANZ.heim, "drei." + endung)
                    self.assertEqual(INSTANZ.roh(
                        "::scidc::view::export {%s} ThreeCheck 0 {%s} 0 0 utf-8 0 {} {} "
                        "::probeProgress {} ::probeLog {}" % (quelle, ziel)), (True, "1 0"))
                    INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 1" % ziel)
                    try:
                        for abfrage, erwartet in (("(match (position :ischeck 2 2))", "1"),
                                                  ("(match (position :ischeck 3 3))", "0"),
                                                  ("(match (position :movefrom Q :ischeck 1 1))", "1")):
                            self.assertEqual(INSTANZ.roh(
                                "::scidc::view::cql {%s} Normal 0 {%s}" % (ziel, abfrage)),
                                (True, erwartet), abfrage)
                    finally:
                        INSTANZ.roh("::scidc::db::close {%s}" % ziel)
        finally:
            INSTANZ.roh("::application::database::closeBase .application {%s}" % quelle)


class TestCqlHilfe(unittest.TestCase):
    """Jedes Beispiel der CQL-Hilfe endet geordnet, seit 26.12.12-b3.

    Geordnet heisst: eine Trefferzahl oder eine benannte Absage
    "CQL <Name> at <Stelle>". Viele Beispiele nennen Schluesselwoerter, die
    die Maschine nicht kennt (Invalid_Keyword, Keyword_Not_Implemented), oder
    sind Schablonen wie "<Expression>" -- das ist erlaubt. Nicht erlaubt ist
    ein Absturz, ein Haenger (die Instanz antwortet nicht mehr) oder eine
    Meldung ohne Namen, hinter der eine Zusicherungsverletzung steckt.

    Am Stand vor b3 lieferten mit diesem Sammler 65 von 329 Beispielen eine
    Zahl (jetzt 143); drei hingen (:ray, :rayattack, :comment), eines beendete
    das Programm (:birthyear), drei endeten in einer Zusicherungsverletzung
    ohne Namen (:castling, :moveto).
    """

    # Untergrenzen: weniger Beispiele hiesse, der Sammler greift nicht mehr;
    # weniger Treffer, dass ein Leserzweig wieder bricht.
    MINDESTENS_BEISPIELE = 320
    MINDESTENS_ZAHLEN = 303     # b3: 143, b4 (:pawncount & Co.): 171,
                                # b5 (Transformationen): 196,
                                # b8 (Match-Liste): 220, b9 (Logik): 228,
                                # Hilfe nach b9 (Klammern, Wertungsarten): 234,
                                # b10 (Stellungsliste): 261
                                # b12 (:line, :xor, :cond & Co.): 280,
                                # b13 (:relation): 283,
                                # b14 (~, [+], :accumulate): 285,
                                # 26.12.15-b1 (Paket 42): 294,
                                # 26.12.15-b2 (Tagging): 298
                                # 26.12.15-b6 (Abschluss): 299
                                # 26.12.16-b3 (Tippfehler der Hilfe): 304
                                # 26.12.16-b4 (doppeltes :xor-Beispiel entfernt): 303

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        cls.pgn = os.path.join(INSTANZ.heim, "cqlhilfe.pgn")
        with open(cls.pgn, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN + "\n" + NARR_PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "cqlhilfe.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, cls.pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_sammler(self):
        beispiele = cql_hilfebeispiele()
        self.assertGreaterEqual(len(beispiele), self.MINDESTENS_BEISPIELE)
        seiten = {seite for seite, _ in beispiele}
        for seite in ("CQL-Match-List", "CQL-Position-List", "CQL-Relation-List"):
            self.assertIn(seite, seiten)

    def test_jedes_beispiel_endet_geordnet(self):
        zahlen = 0
        for seite, abfrage in cql_hilfebeispiele():
            with self.subTest(seite=seite, abfrage=abfrage):
                gut, text = INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                        % (self.ziel, abfrage))
                if gut:
                    self.assertRegex(text, r"^\d+$")
                    zahlen += 1
                else:
                    self.assertNotIn("died", text)
                    self.assertRegex(text, r"CQL [A-Z][A-Za-z_]+ at \d+")
        self.assertGreaterEqual(zahlen, self.MINDESTENS_ZAHLEN)
        self.assertEqual(INSTANZ.frage("expr {1 + 1}"), "2")


class TestCqlDialog(unittest.TestCase):
    """Der CQL-Suchdialog der Partienliste, seit 26.12.12-b2.

    Geht den Weg der Oberflaeche: Datenbank ueber openBase, Dialog ueber
    CqlDialog (der Knopf neben der Lupe), Abfrage ins Textfeld, CqlRun. Die
    Treffer landen wie beim Stellungsfilter in einer eigenen Ansicht --
    Ansicht 0 bleibt unberuehrt. Ein Fehler laesst die Liste stehen, nennt
    die Stelle (gezaehlt ab 1) und markiert sie im Textfeld; "Zuruecksetzen"
    zeigt wieder alle Partien. Am alten Stand gibt es CqlDialog nicht.
    """

    TABELLE = ".application.nb.database.contents.games.twm.games.table"

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write(PROBE_PGN + "\n" + NARR_PGN)
        self.ziel = TestDatenbank.datei(self, "cqldialog", "sci")
        TestDatenbank.anlegen(self, self.ziel)
        try:
            TestDatenbank.importieren(self, self.ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % self.ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % self.ziel)
        self.ns = "::application::database::games"
        INSTANZ.frage("::mc::setLang en")

    def tearDown(self):
        INSTANZ.roh("%s::CqlClose %s" % (self.ns, self.TABELLE))
        INSTANZ.roh("::application::database::closeBase .application {%s}" % self.ziel)

    def ansicht(self):
        return INSTANZ.frage("%s::View %s {%s} Normal" % (self.ns, self.TABELLE, self.ziel))

    def zeilen(self):
        return INSTANZ.frage("::scidc::view::count games {%s} Normal %s"
                             % (self.ziel, self.ansicht()))

    def suche(self, abfrage):
        t = self.TABELLE + ".cql.top.text"
        INSTANZ.frage("%s delete 1.0 end; %s insert end {%s}; %s::CqlRun %s"
                      % (t, t, abfrage, self.ns, self.TABELLE))
        return INSTANZ.frage("set %s::%s::Vars(cql:status)" % (self.ns, self.TABELLE))

    def test_suchen_fehler_zuruecksetzen(self):
        INSTANZ.frage("%s::CqlDialog %s" % (self.ns, self.TABELLE))
        dlg = self.TABELLE + ".cql"
        self.assertEqual(INSTANZ.frage("winfo exists %s" % dlg), "1")
        self.assertEqual(INSTANZ.frage("wm state %s" % dlg), "normal")
        self.assertEqual(self.ansicht(), "0")

        self.assertEqual(self.suche("(match :result 0-1)"), "One game found.")
        self.assertNotEqual(self.ansicht(), "0", "Ansicht 0 traegt nie einen Filter")
        self.assertEqual(self.zeilen(), "1")
        self.assertEqual(INSTANZ.frage("::scidc::view::count games {%s} Normal 0" % self.ziel), "3")

        self.assertEqual(self.suche("(match (position :or ((position Bb5) (position Pd4))))"),
                         "2 games found.")
        self.assertEqual(self.zeilen(), "2")

        # Fehler: Liste bleibt, Stelle genannt und markiert
        status = self.suche("(match :bogus 1)")
        self.assertEqual(status, "Error at position 8: unknown keyword")
        self.assertEqual(self.zeilen(), "2")
        self.assertEqual(INSTANZ.frage("%s.top.text tag ranges error" % dlg), "1.7 1.13")  # ":bogus"

        # Beispiel fuer "nicht umgesetzt" seit 26.12.20-b5 :preceding (vorher
        # :following, entfernt)
        self.assertEqual(self.suche("(match (position :preceding Ka1))"),
                         "Error at position 29: this keyword is not implemented yet")
        self.assertEqual(self.suche("   "),
                         "Please enter a query, for example: (match :player Carlsen)")

        INSTANZ.frage("%s::CqlResetDialog %s" % (self.ns, self.TABELLE))
        self.assertEqual(self.ansicht(), "0")
        self.assertEqual(self.zeilen(), "3")

        # die Abfrage ueberdauert das Schliessen, auch ungesucht
        INSTANZ.frage("%s.top.text delete 1.0 end; %s.top.text insert end {(match :player narr)}"
                      % (dlg, dlg))
        INSTANZ.frage("%s::CqlClose %s" % (self.ns, self.TABELLE))
        self.assertEqual(INSTANZ.frage("winfo exists %s" % dlg), "0")
        INSTANZ.frage("%s::CqlDialog %s" % (self.ns, self.TABELLE))
        self.assertEqual(INSTANZ.frage("%s.top.text get 1.0 end-1c" % dlg),
                         "(match :player narr)")

    def test_lupe_loest_die_cql_suche_ab(self):
        INSTANZ.frage("%s::CqlDialog %s" % (self.ns, self.TABELLE))
        self.suche("(match :result 0-1)")
        INSTANZ.frage("set %s::%s::Vars(posfilter:on) 0; %s::TogglePositionFilter %s"
                      % (self.ns, self.TABELLE, self.ns, self.TABELLE))
        self.assertEqual(self.ansicht(), "0")
        self.assertEqual(INSTANZ.frage("set %s::%s::Vars(cql:status)" % (self.ns, self.TABELLE)), "")

    def test_deutsche_meldung(self):
        INSTANZ.frage("::mc::setLang de")
        try:
            INSTANZ.frage("%s::CqlDialog %s" % (self.ns, self.TABELLE))
            self.assertEqual(self.suche("(match :bogus 1)"),
                             "Fehler an Stelle 8: unbekanntes Schl\u00fcsselwort")
        finally:
            INSTANZ.frage("::mc::setLang en")


class TestVollbild(unittest.TestCase):
    """Vollbild ein und aus ueber das Menue (menu.tcl, CheckFullscreen).

    Bis 26.12.09-b6 verglich CheckFullscreen die Fenstergroesse mit
    "winfo screenwidth" -- unter X11 die ganze Flaeche ueber alle Monitore.
    Auf einem von zwei Monitoren galt das Vollbild sofort als aus, und der
    erste Klick zum Verlassen setzte nur den Merker zurueck.

    Nur mit SCIDC_PRUEFE_VOLLBILD=1: das Fenster der Pruefinstanz geht
    dabei kurz ins Vollbild und verdeckt einen Monitor.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        if os.environ.get("SCIDC_PRUEFE_VOLLBILD") != "1":
            raise unittest.SkipTest("nur mit SCIDC_PRUEFE_VOLLBILD=1")

    def zustand(self):
        time.sleep(1.5)
        INSTANZ.frage("update")
        return INSTANZ.frage("list [::menu::fullscreen?] [wm attributes .application -fullscreen]")

    def test_ein_und_aus(self):
        try:
            INSTANZ.frage("::menu::viewFullscreen 1")
            self.assertEqual(self.zustand(), "1 1")
            INSTANZ.frage("::menu::viewFullscreen 1")
            self.assertEqual(self.zustand(), "0 0", "ein Klick verlaesst das Vollbild nicht")
        finally:
            INSTANZ.roh("wm attributes .application -fullscreen 0; update")


class TestThemeWechselFenster(unittest.TestCase):
    """Ein Theme-Wechsel veraendert das Hauptfenster nicht.

    application::twm::geometry schaetzte den Rand zwischen Hauptfenster und
    Reiterseite aus dem Theme; fuer clam und alt lag die Schaetzung 1-2 px
    unter dem echten Rand. Bis 26.12.09-b4 schrumpfte das Fenster deshalb
    mit jedem Wechsel (721 -> 713 px nach acht Wechseln). Jetzt wird der
    Rand gemessen.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        self.theme = INSTANZ.frage("::theme::currentTheme")
        self.reiter = INSTANZ.frage(".application.nb select")
        INSTANZ.frage(".application.nb select .application.nb.board; update")

    def tearDown(self):
        INSTANZ.roh("::theme::setTheme %s; update" % self.theme)
        INSTANZ.roh(".application.nb select %s; update" % self.reiter)

    def test_fenster_bleibt_ueber_mehrere_wechsel(self):
        hoehe = INSTANZ.frage("winfo height .application")
        breite = INSTANZ.frage("winfo width .application")
        for theme in ("alt", "clam", "alt", "clam", "default", "darkmode", "clam"):
            INSTANZ.frage("::theme::setTheme %s; update; update" % theme)
            with self.subTest(theme=theme):
                self.assertEqual(INSTANZ.frage("winfo height .application"), hoehe)
                self.assertEqual(INSTANZ.frage("winfo width .application"), breite)


class TestListenMindestbreite(unittest.TestCase):
    """Mindestbreite der Partienliste nach einem Theme-Wechsel.

    Im Layout "rechts" rechnet scrolledtable::TableMinSize die Breite der
    Bildlaufleiste hinzu, und die ist je Theme verschieden (13/15/16 px).
    Bis 26.12.09-b1 nahm es die tatsaechliche Breite (winfo width); das
    Ereignis kommt aber, bevor der Geometriemanager die neue gesetzt hat --
    die Mindestbreite hing einen Theme-Wechsel hinterher.
    """

    TABELLE = ".application.nb.database.contents.games.twm.games.table"

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        self.ns = "::application::database::games::" + self.TABELLE
        self.theme = INSTANZ.frage("::theme::currentTheme")
        self.layout = INSTANZ.frage("set ::application::database::games::Options(layout)")
        INSTANZ.frage("::application::database::games::ChangeLayout %s right; update"
                      % self.TABELLE)

    def tearDown(self):
        INSTANZ.roh("::theme::setTheme %s; update" % self.theme)
        INSTANZ.roh("::application::database::games::ChangeLayout %s %s; update"
                    % (self.TABELLE, self.layout))

    def test_bildlaufleiste_des_neuen_themes(self):
        grund = None
        for theme in ("darkmode", "alt", "clam", "alt"):
            with self.subTest(theme=theme):
                INSTANZ.frage("::theme::setTheme %s; update; update" % theme)
                breite, leiste = INSTANZ.frage(
                    "list [lindex [set %s::Vars(minsize)] 0] "
                    "[winfo reqwidth %s.top.scrollbar]"
                    % (self.ns, self.TABELLE)).split()
                if grund is None:
                    grund = int(breite) - int(leiste)
                self.assertEqual(int(breite), grund + int(leiste),
                                 "Leiste %s px, Mindestbreite %s" % (leiste, breite))


class TestZugbaumGestellt(unittest.TestCase):
    """Zugbaum fuer eine Partie aus einer gestellten Stellung (db_tree.cpp,
    buildTree0).

    Game::currentLine liefert ohne Grundstellung hpSig 0, und
    HomePawns::isReachable(0, ...) laesst nur Partien durch, in denen alle
    16 Bauern gezogen haben. Bis 26.12.09-b2 blieb der Baum deshalb leer,
    obwohl Partien aus der Grundstellung dieselbe Stellung erreichen.
    """

    FEN = "rnbqkbnr/pppp1ppp/8/4p3/4P3/5N2/PPPP1PPP/RNBQKB1R b KQkq - 1 2"
    PARTIE = '[Event "E"]\n[White "W"]\n[Black "B"]\n[Result "*"]\n%s\n%s *\n\n'

    def setUp(self):
        TestDatenbank.setUp(self)
        self.ref = TestDatenbank.datei(self, "baum_ref", "sci")
        self.meine = TestDatenbank.datei(self, "baum_gestellt", "sci")
        for ziel, text in (
            (self.ref, self.PARTIE % ("", "1. e4 e5 2. Nf3 Nc6 3. Bb5 a6")
                       + self.PARTIE % ("", "1. e4 e5 2. Nf3 d6 3. d4 exd4")
                       + self.PARTIE % ("", "1. d4 d5 2. c4 e6")),
            (self.meine, self.PARTIE % ('[SetUp "1"]\n[FEN "%s"]\n' % self.FEN, "2... Nc6")),
        ):
            with open(self.pgn, "w", encoding="utf-8") as f:
                f.write(text)
            TestDatenbank.anlegen(self, ziel)
            try:
                TestDatenbank.importieren(self, ziel)
            finally:
                INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        for ziel in (self.ref, self.meine):
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)

    def tearDown(self):
        INSTANZ.roh("::scidc::tree::set {}")
        INSTANZ.roh("::scidc::game::go [::scidc::game::current] start")
        for ziel in (self.meine, self.ref):
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)

    def test_partien_aus_der_grundstellung_erscheinen(self):
        INSTANZ.frage("::scidc::tree::set {%s}" % self.ref)
        INSTANZ.frage("::game::load .application [::scidc::game::current] {%s} -number 0"
                      % self.meine)
        INSTANZ.frage("::scidc::game::go [::scidc::game::current] start; update")
        self.assertEqual(INSTANZ.frage("::scidc::pos::fen"), self.FEN)
        self.assertEqual(INSTANZ.frage("::scidc::game::query idn"), "0")
        INSTANZ.roh("::scidc::tree::update Elo exact 0")
        ende = time.time() + 10
        while time.time() < ende:
            INSTANZ.roh("::scidc::tree::finish Elo exact 0")
            zeilen = INSTANZ.roh("::scidc::tree::fetch")
            if zeilen[0] and zeilen[1]:
                break
            time.sleep(0.1)
        # zwei Zuege (Sc6, d6) und die Summenzeile mit zwei Partien
        self.assertEqual(INSTANZ.frage(
            "set d [::scidc::tree::fetch]; list [llength $d] [lindex $d end 2]"), "3 2")


class TestEcoAbfrage(unittest.TestCase):
    """::scidc::db::get eco <index> <base> ?<variant>? (tcl_database.cpp).

    Bis 26.12.09-b2 wurde die Datenbank nur ohne Variante gelesen
    (objc == 4). save-replace.tcl uebergibt die Variante, und die Abfrage
    scheiterte ohne Meldung -- im Dialog "Partie ersetzen" fuer eine Partie
    ohne ECO-Tag. Gemessen wird an einer Datenbank, die nicht die aktuelle ist.
    """

    def setUp(self):
        TestDatenbank.setUp(self)
        self.basen = []
        for name, zuege in (("eco_a", "1. e4 c5"), ("eco_b", "1. d4 d5 2. c4")):
            ziel = TestDatenbank.datei(self, name, "sci")
            with open(self.pgn, "w", encoding="utf-8") as f:
                f.write('[Event "E"]\n[White "A"]\n[Black "B"]\n[Result "*"]\n\n%s *\n\n'
                        % zuege)
            TestDatenbank.anlegen(self, ziel)
            try:
                TestDatenbank.importieren(self, ziel)
            finally:
                INSTANZ.frage("::scidc::db::close {%s}" % ziel)
            INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
            self.basen.append(ziel)

    def tearDown(self):
        for ziel in reversed(self.basen):
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)

    def test_mit_und_ohne_variante(self):
        a, b = self.basen
        self.assertEqual(INSTANZ.frage("::scidc::db::get name"), b)
        for zusatz in ("", " Normal"):
            with self.subTest(variante=zusatz or "ohne"):
                self.assertEqual(INSTANZ.roh("::scidc::db::get eco 0 {%s}%s" % (a, zusatz)),
                                 (True, "B20"))


class TestListenAusrichtung(unittest.TestCase):
    """Die Partienliste rastet auf ganze Zeilen ein (app-database.tcl,
    AlignList/InitList).

    Bis 26.12.09-b2 rechnete AlignList mit der geschaetzten Reiterleiste
    plus 1 px als Rand des Notizbuchs. Das stimmte nur fuer "default"; in
    darkmode, clam und alt ist der Rand 2 bis 4 px, und unter der letzten
    Zeile blieben 16 bis 18 px leer (gemessen 18/16/17).
    """

    TABELLE = ".application.nb.database.contents.games.twm.games.table.top.table.t"

    def setUp(self):
        TestDatenbank.setUp(self)
        with open(self.pgn, "w", encoding="utf-8") as f:
            f.write("".join('[Event "E"]\n[White "A%d"]\n[Black "B"]\n[Result "*"]\n\n1. e4 *\n\n'
                            % k for k in range(80)))
        self.ziel = TestDatenbank.datei(self, "ausrichtung", "sci")
        TestDatenbank.anlegen(self, self.ziel)
        try:
            TestDatenbank.importieren(self, self.ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % self.ziel)
        self.theme = INSTANZ.frage("::theme::currentTheme")
        self.reiter = INSTANZ.frage(".application.nb select")
        INSTANZ.frage("::application::database::openBase .application {%s} no" % self.ziel)
        INSTANZ.frage(".application.nb select .application.nb.database; update; update")

    def tearDown(self):
        INSTANZ.roh("::theme::setTheme %s; update" % self.theme)
        INSTANZ.roh(".application.nb select %s; update" % self.reiter)
        INSTANZ.roh("::application::database::closeBase .application {%s}" % self.ziel)

    def test_keine_halbe_zeile_frei(self):
        t = self.TABELLE
        for theme in ("default", "darkmode", "clam", "alt"):
            with self.subTest(theme=theme):
                INSTANZ.frage("::theme::setTheme %s; update; update; after 300; update" % theme)
                frei, zeile = INSTANZ.frage(
                    "set y [expr {[winfo height %s] - 2}]; "
                    "set id [%s item id \"nearest 5 $y\"]; "
                    "list [expr {[winfo height %s] - [lindex [%s item bbox $id] 3]}] "
                    "[::table::linespace [winfo parent %s]]" % (t, t, t, t, t)).split()
                self.assertLessEqual(int(frei), 2,
                                     "%s px frei bei %s px Zeilenhoehe" % (frei, zeile))


class TestCqlNachgetragen(unittest.TestCase):
    """Die Schluesselwoerter, die bis 26.12.16-b5 keinen Hilfeabschnitt
    hatten, seit 26.12.16-b6 -- gemessen, bevor sie beschrieben wurden.

    Dabei fielen vier Fehler auf, die hier mit festgehalten sind:
    - Eine Stellungsliste nur aus Woertern, die Match::Section_Positions
      nicht setzten (:contactcheck, die aus der Suchliste uebernommenen
      :whiterating/:blackrating/:result u.a.), wurde nie ausgewertet und
      traf jede Partie (5 statt 1).
    - :matingmaterial war vertauscht: es traf die Stellungen, in denen
      KEINER Mattmaterial hat, :nomatingmaterial die uebrigen.
    - :gameisover verlangte Matt, Patt, Verlust, drei Schach und fehlendes
      Mattmaterial zugleich und traf nie (0 statt 2).
    - :piecedrop las die eingesetzte Figur aus dem Schlagfeld des Zugs, das
      bei einem Einsetzen leer ist, und traf nie.
    """

    PGN = """[Event "Matt"]
[White "A"]
[Black "B"]
[Result "1-0"]
[WhiteElo "2400"]
[BlackElo "2200"]

1. e4 e5 2. Bc4 Nc6 3. Qh5 Nf6 4. Qxf7# 1-0

[Event "Rochade"]
[White "C"]
[Black "D"]
[Result "*"]
[WhiteElo "2000"]

1. e4 e5 2. Nf3 Nc6 3. Bc4 Bc5 4. O-O Nf6 *

[Event "Wiederholung"]
[White "E"]
[Black "F"]
[Result "1/2-1/2"]

1. Nf3 Nf6 2. Ng1 Ng8 3. Nf3 Nf6 4. Ng1 Ng8 5. Nf3 Nf6 1/2-1/2

[Event "KK"]
[White "G"]
[Black "H"]
[Result "1/2-1/2"]
[SetUp "1"]
[FEN "8/8/8/4k3/8/8/3r4/4K3 w - - 98 80"]

80. Kxd2 Ke4 1/2-1/2

[Event "Fuenfzig"]
[White "I"]
[Black "J"]
[Result "1/2-1/2"]
[SetUp "1"]
[FEN "4k3/8/8/8/8/8/8/R3K3 w - - 98 80"]

80. Ra2 Kd8 81. Ra3 Ke8 1/2-1/2
"""

    RESERVE = """[Event "ZH"]
[White "K"]
[Black "L"]
[Result "*"]
[Variant "crazyhouse"]

1. e4 d5 2. exd5 Qxd5 3. Nc3 Qa5 4. P@d5 P@e4 5. Nf3 *
"""

    FAELLE = [
        # Stellungslisten werden immer ausgewertet
        ("(match (position :contactcheck))", "1"),
        ("(match (position :whiterating Elo 2300 2500))", "1"),
        ("(match (position :blackrating Elo 2100 2300))", "1"),
        ("(match (position :result 1-0))", "1"),
        ("(match :whiterating Elo 2300 2500)", "1"),
        # Mattmaterial, Spielende
        ("(match (position :matingmaterial))", "5"),
        ("(match (position !:matingmaterial))", "1"),
        ("(match (position :nomatingmaterial))", "1"),
        ("(match (position :gameisover))", "2"),
        ("(match (position :gameisover :check))", "1"),
        # die Verneinungen
        ("(match (position :terminal :nomate))", "4"),
        ("(match (position :terminal !:mate))", "4"),
        ("(match (position :terminal :nostalemate))", "5"),
        ("(match (position :check :nocontactcheck))", "0"),
        ("(match (position :check :nodoublecheck))", "1"),
        ("(match (position :terminal :noendgame))", "3"),
        ("(match (position :terminal :endgame))", "2"),
        ("(match (position :nocastling :movefrom K))", "1"),
        ("(match (position :iscastling))", "1"),
        # Zaehler und Wiederholung
        ("(match (position :fiftymoverule))", "1"),
        ("(match (position :halfmoveclock >=100))", "1"),
        ("(match (position :halfmoveclocklimit 2 :terminal))", "2"),
        ("(match (position :repetition))", "1"),
        ("(match (position :threefoldrepetition))", "1"),
        # Suchliste: gleichbedeutende Namen, Durchschnitt beider Wertungen
        ("(match :averagerating Elo 1900 2100)", "1"),
        ("(match :averagerating* Elo 1900 2100)", "0"),
        ("(match :hasmarkers)", "0"),
        # ohne Liste: jede Sondermarke -- seit 26.12.20-b1 zaehlt "added" mit, und
        # die Partien sind in dieser Sitzung angefuegt
        ("(match :hasspecialmarkers)", "5"),
        ("(match :hasspecialmarkers deleted,changed)", "0"),
        ("(match :positionnumber 518)", "3"),
        ("(match :startposition 518)", "3"),
        ("(match :positionnumber 0)", "2"),
        # Transformation an der Gegendiagonale: Lc4 -> e6
        ("(match (position Be6 :flipoffdiagonal))", "2"),
        ("(match (position Be6))", "0"),
        # :preceding: die :cut-Teilliste zuerst
        ("(match (position :terminal :cut (position :check)))", "5"),
        ("(match (position :terminal :cut (position :preceding :check)))", "4"),
        ("(match (position :terminal :exclude (position :check)))", "4"),
        ("(match (position :iscastling :cut (position :preceding :movefrom K)))", "0"),
        ("(match (position :iscastling :cut (position :movefrom K)))", "1"),
    ]

    FAELLE_RESERVE = [
        ("(match (position :piecedrop P))", "1"),
        ("(match (position :piecedrop p))", "1"),
        ("(match (position :piecedrop Pd5))", "1"),
        ("(match (position :piecedrop Pe5))", "0"),
        ("(match (position :piecedrop pe4))", "1"),
        ("(match (position :piecedrop N))", "0"),
        ("(match (position :piecedrop U))", "1"),
    ]

    ABSAGEN = [
        ("(match (position :halfmoveclocklimit 0))", "Integer_Out_Of_Range"),
        ("(match (position :preceding :check))", "Keyword_Not_Implemented"),
        # :language und :endmost seit 26.12.20-b2 umgesetzt
        ("(match :language)", "Invalid_Language_Code"),
        ("(match (position :following))", "Invalid_Keyword"),
        # :variations/:variationsonly: bis b13 still uebergangen, bis b17
        # abgewiesen, seit b18 umgesetzt (TestCqlVarianten); abgewiesen wird
        # nur noch die Verbindung mit einer Folge
        ("(match (position :variations :sequence ((position :check))))", "Keyword_Not_Implemented"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        cls.ziele = {}
        for name, text, art in (("nachgetragen", cls.PGN, "Normal"),
                                ("einsetzen", cls.RESERVE, "Crazyhouse")):
            pgn = os.path.join(INSTANZ.heim, name + ".pgn")
            with open(pgn, "w", encoding="utf-8") as f:
                f.write(text)
            ziel = os.path.join(INSTANZ.heim, name + ".sci")
            INSTANZ.frage("::scidc::db::new {%s} %s 0" % (ziel, art))
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, pgn))
            cls.ziele[name] = (ziel, art)

    @classmethod
    def tearDownClass(cls):
        for ziel, art in cls.ziele.values():
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def cql(self, name, abfrage):
        ziel, art = self.ziele[name]
        return INSTANZ.roh("::scidc::view::cql {%s} %s 0 {%s}" % (ziel, art, abfrage))

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("nachgetragen", abfrage), (True, erwartet))

    def test_einsetzen(self):
        for abfrage, erwartet in self.FAELLE_RESERVE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("einsetzen", abfrage), (True, erwartet))

    def test_absagen(self):
        for abfrage, fehler in self.ABSAGEN:
            with self.subTest(abfrage=abfrage):
                ok, text = self.cql("nachgetragen", abfrage)
                self.assertFalse(ok, text)
                self.assertIn("CQL " + fehler, text)


class TestEinfuegenAuswahl(unittest.TestCase):
    """Der Dialog "Partie einfuegen" liest beim Oeffnen die Auswahl des
    Desktops (PRIMARY, sonst CLIPBOARD) und wandelt sie in
    ::import::ConvertPastedText um. Tk liefert sie aber schon als Unicode;
    unter Tcl 9 brach "encoding convertfrom" an jedem Umlaut mit
    "unexpected byte sequence" ab -- bis 26.12.16-b5. Weil die Auswahl dem
    Benutzer gehoert, schlug TestDialoge nur zeitweise fehl (je nachdem, was
    gerade markiert war: '\\xE4', '\\xFC'). Hier wird die Umwandlung direkt
    gefragt, ohne die Zwischenablage des Benutzers anzufassen.
    """

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeFig {args} { return $::encoding::mc::AutoDetect }; "
                      "set ::import::Priv(probe:figurines) ::probeFig")

    def tearDown(self):
        INSTANZ.roh("array unset ::import::Priv probe:*")

    def umwandeln(self, text):
        return INSTANZ.roh("set ::import::Priv(probe:encoding) $::encoding::autoEncoding; "
                           "::import::ConvertPastedText probe {} \"%s\"" % text)

    def test_unicode_bleibt(self):
        self.assertEqual(self.umwandeln("1. e4 {M\\u00fcller}"), (True, "1. e4 {Müller}"))
        self.assertEqual(self.umwandeln("1. e4 {\\u20ac \\u2654}"), (True, "1. e4 {€ ♔}"))

    def test_bytes_werden_umgewandelt(self):
        # UTF-8 als Latin-1 gelesen ("MÃ¼ller"): wird weiterhin repariert
        self.assertEqual(self.umwandeln("1. e4 {M\\u00c3\\u00bcller}"), (True, "1. e4 {Müller}"))


class TestPartietextScrollen(unittest.TestCase):
    """Seit 26.12.19-b17 folgt der Partietext dem aktuellen Zug in
    Anzeigezeilen (::application::pgn::See). Vorher zaehlte die Vorausschau
    logische Zeilen und Zeichen; weil der Text wortweise umbricht, ist ein
    kommentierter Absatz eine einzige Zeile, und die Vorausschau griff kaum:
    der Zug lief beim Vorwaertsschalten bis in die letzte sichtbare Zeile
    (y = 439 bei 458 px), gescrollt wurde mal um eine, mal um acht Zeilen.
    Jetzt bleibt der Zug auf einer festen Hoehe stehen, mit Luft nach unten
    bzw. oben. Am alten Stand nahm er im gemessenen Abschnitt 29 verschiedene
    Hoehen ein (bis y = 441 bei 458 px, dazu Pixelversatz aus der Rundung in
    adjustLinePosition)."""

    ZUEGE = ("e4 e5 Nf3 Nc6 Bb5 a6 Ba4 Nf6 O-O Be7 Re1 b5 Bb3 d6 c3 O-O h3 Nb8 d4 "
             "Nbd7 c4 c6 cxb5 axb5 Nc3 Bb7 Bg5 b4 Nb1 h6 Bh4 c5 dxe5 Nxe4 Bxe7 Qxe7 "
             "exd6 Qf6 Nbd2 Nxd6 Nc4 Nxc4 Bxc4 Nb6 Ne5 Rae8 Bxf7+ Rxf7 Nxf7 Rxe1+ Qxe1 "
             "Kxf7 Qe3 Qg5 Qxg5 hxg5 b3 Ke6 a3 Kd6 axb4 cxb4 Ra5 Nd5 f3 Bc8 Kf2 Bf5 "
             "Ra7 g6 Ra6+ Kc5 Ke1 Nf4 g3 Nxh3 Kd2 Kb5 Rd6 Kc5 Ra6 Nf2 g4 Bd3 Re6").split()

    def setUp(self):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        teile = []
        for i, zug in enumerate(self.ZUEGE):
            if i % 2 == 0:
                teile.append("%d." % (i // 2 + 1))
            teile.append(zug)
            if i % 3 == 1:
                # Kommentare wechselnder Laenge: Absaetze ueber mehrere Anzeigezeilen
                teile.append("{" + " ".join(["Kommentar zur Stellung"] * (2 + (i * 7) % 11)) + "}")
            if i % 7 == 3 and i > 4:
                teile.append("( {Variante} %d.%s %s )" % (i // 2 + 1, "" if i % 2 == 0 else "..", zug))
        self.pgn = os.path.join(INSTANZ.heim, "scrollen.pgn")
        with open(self.pgn, "w") as f:
            f.write('[Event "Probe"]\n[Site "?"]\n[Date "2026.12.19"]\n[Round "1"]\n'
                    '[White "A"]\n[Black "B"]\n[Result "*"]\n\n' + " ".join(teile) + " *\n")
        self.geometrie = INSTANZ.frage("wm geometry .application")
        INSTANZ.frage("::application::database::openBase .application {%s} no" % self.pgn)
        self.partie = INSTANZ.frage("::game::new .application -base {%s} -number 0"
                                    " -variant Normal" % self.pgn)
        INSTANZ.frage("wm geometry .application 1200x800; "
                      ".application.nb select .application.nb.board; update; after 300; update")
        self.w = INSTANZ.frage("set ::application::pgn::Vars(pgn:%s)" % self.partie)

    def tearDown(self):
        INSTANZ.roh("::application::pgn::release %s; update" % self.partie)
        INSTANZ.roh("::application::database::closeBase .application {%s}" % self.pgn)
        INSTANZ.roh("wm geometry .application %s; update" % self.geometrie)

    def hoehen(self, anfang, schritt, anzahl):
        INSTANZ.frage("::scidc::game::go %s %s; update" % (self.partie, anfang))
        ys = []
        for _ in range(anzahl):
            ys.append(int(INSTANZ.frage(
                "::scidc::game::go %(p)s %(s)s; update; "
                "lindex [%(w)s bbox [lindex [%(w)s index $::application::pgn::Vars(current:%(p)s)] 0]] 1"
                % {"p": self.partie, "s": schritt, "w": self.w})))
        return ys

    def test_zug_bleibt_stehen_mit_luft(self):
        hoehe = int(INSTANZ.frage("winfo height %s" % self.w))
        zeile = int(INSTANZ.frage("font metrics [%s cget -font] -linespace" % self.w))
        self.assertGreater(hoehe, 12 * zeile, "Partietext zu klein fuer die Messung")

        vor = self.hoehen("start", "+1", len(self.ZUEGE))
        stetig = vor[30:-4]
        self.assertEqual(len(set(stetig)), 1, "vorwaerts wandert der Zug: %s" % vor)
        self.assertLessEqual(stetig[0] + 4 * zeile, hoehe,
                             "keine drei Zeilen Vorausschau: y=%d, Hoehe %d" % (stetig[0], hoehe))

        rueck = self.hoehen("end", "-1", len(self.ZUEGE) - 1)
        stetig = rueck[30:-4]
        self.assertEqual(len(set(stetig)), 1, "rueckwaerts wandert der Zug: %s" % rueck)
        self.assertGreaterEqual(stetig[0], 3 * zeile, "keine drei Zeilen Rueckschau: %s" % rueck)


class TestCqlVarianten(unittest.TestCase):
    """":variations" und ":variationsonly" (seit 26.12.19-b18).

    Bis b13 setzten beide Schluessel ein Feld, das niemand las, bis b17
    wurden sie abgewiesen; der Treiber suchte nur in der Hauptlinie. Jetzt
    laeuft er durch alle Varianten (Tiefe zuerst), und jede aeussere
    Stellungsliste entscheidet selbst: ohne Schluessel sieht sie keine
    Variantenstellung, mit ":variationsonly" keine der Hauptlinie. Die
    Ausgangsstellung einer Variante zaehlt mit deren erstem Zug zur Variante,
    damit Zugbedingungen auch den ersten Variantenzug sehen. Folgen gehen
    diesen Weg nicht und werden mit Varianten abgewiesen.
    """

    PGN = """[Event "Var"]
[White "A"]
[Black "B"]
[Result "*"]

1. e4 e5 (1... c5 2. Nf3 d6) 2. Nf3 Nc6 (2... Nf6 3. Nxe5 (3. Nc3 Nc6)) 3. Bb5 *

[Event "Haupt"]
[White "C"]
[Black "D"]
[Result "*"]

1. d4 d5 2. c4 c6 *

[Event "Tiefe"]
[White "E"]
[Black "F"]
[Result "*"]

1. e4 (1. d4 d5 (1... Nf6 2. c4 g6 (2... e6 3. Nf3 b6))) 1... e5 *
"""

    FAELLE = [
        # ohne Schluessel: nur die Hauptlinie (wie bisher)
        ("(match (position pc5))", "0"),
        ("(match (position pb6))", "0"),
        ("(match (position pc6))", "1"),
        # mit :variations: Hauptlinie und alle Ebenen
        ("(match (position pc5 :variations))", "1"),
        ("(match (position pb6 :variations))", "1"),
        ("(match (position Nc3 :variations))", "1"),
        ("(match (position pc6 :variations))", "1"),
        # :variationsonly: c6 steht nur in einer Hauptlinie
        ("(match (position pc5 :variationsonly))", "1"),
        ("(match (position pc6 :variationsonly))", "0"),
        ("(match (position :initial :variationsonly))", "0"),
        ("(match (position :terminal :variationsonly))", "0"),
        # :insidevariation war ohne Variantensuche nie erreichbar
        ("(match (position :insidevariation))", "0"),
        ("(match (position :insidevariation :variations))", "2"),
        # Zugbedingungen in Varianten, auch der erste Variantenzug
        ("(match (position :movefrom Nf3 :variationsonly))", "1"),
        ("(match (position :movefrom pc7 :variationsonly))", "1"),
        ("(match (position :movefrom pc7))", "1"),
        ("(match (position :movefrom pg7 :variationsonly))", "1"),
        ("(match (position :movefrom pg7))", "0"),
        # jede Liste fuer sich: c6-Bauer in der Hauptlinie, b6 in einer Variante
        ("(match (position pc6) (position pb6 :variationsonly))", "0"),
        ("(match (position pe5) (position pb6 :variationsonly))", "1"),
        # die Liste ohne Schluessel sieht die Variante nicht, auch wenn eine
        # andere Liste der Abfrage die Variantensuche einschaltet
        ("(match (position pc5) (position Nc3 :variations))", "0"),
        ("(match (position pc5 :variations) (position Nc3 :variations))", "1"),
        # Tagging folgt den Figuren auch in die Varianten: der Springer g1
        # steht nur in einer Variante auf c3 (Marken je Linie kopiert)
        ("(match :forany x N (position $x[c3] :variations))", "1"),
        ("(match :forany x N (position $x[c3]))", "0"),
        # :endmost (seit 26.12.20-b2): Ende der Partie und jeder Variante
        ("(match (position :endmost))", "3"),
        ("(match (position :endmost :variationsonly))", "2"),
        ("(match (position :endmost pd6 :variationsonly))", "1"),
        ("(match (position :endmost Nc3 :variations))", "1"),
        ("(match (position :endmost Nc3))", "0"),
        ("(match (position :terminal :variationsonly))", "0"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        pgn = os.path.join(INSTANZ.heim, "varianten.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "varianten.sci")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_abfragen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                             % (self.ziel, abfrage)), (True, erwartet))

    def test_folge_mit_varianten_wird_abgewiesen(self):
        gut, text = INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (
            self.ziel, "(match (position :variations :sequence ((position Pe4) (position pe5))))"))
        self.assertFalse(gut, text)


class TestCqlReserveUndAngefuegt(unittest.TestCase):
    """Zwei CQL-Grenzen aus der TODO-Liste (seit 26.12.20-b1).

    :attackcount sah weder leere Felder der zweiten Angabe noch Figuren in
    der Reserve ("[+]"): die Hilfebeispiele "[Kk] . 0" und "[Nn][+] . 0"
    trafen in jeder Partie. Eine Figur in der Reserve greift jedes leere
    Feld an, auf das sie eingesetzt werden darf (Bauern nicht auf die erste
    und achte Reihe).

    ":hasspecialmarker added" traf nie -- die Partieangaben wissen nicht,
    ob eine Partie in dieser Sitzung angefuegt wurde.
    """

    SPRINGER = """[Event "ZH"]
[Result "*"]
[Variant "crazyhouse"]

1. e4 d5 2. exd5 Nf6 3. Nc3 Nxd5 4. Nxd5 Qxd5 5. N@c3 *
"""
    BAUERN = """[Event "ZH2"]
[Result "*"]
[Variant "crazyhouse"]

1. e4 d5 2. exd5 Qxd5 3. Nc3 Qa5 4. P@d5 P@e4 5. Nf3 *
"""
    NORMAL = """[Event "N"]
[Result "*"]

1. e4 *
"""

    # Strahlen und Angriffe sehen "~" (befoerderte Figur): nachgemessen
    # 26.12.20-b4, der Eintrag in der TODO-Liste war veraltet
    BEFOERDERT = """[Event "P"]
[Result "*"]
[FEN "4k3/1P6/8/8/8/8/8/Q3K3 w - - 0 1"]
[SetUp "1"]

1. b8=Q+ *
"""
    BEFOERDERT_FAELLE = [
        ("(match (position :ray (Q~ k)))", "1"),
        ("(match (position :ray (Q~~ k)))", "0"),
        ("(match (position :rayattack (Q~ k)))", "1"),
        ("(match (position :attackcount Q~ k 1))", "1"),
        ("(match (position :attackcount Q~~ k 1))", "0"),
    ]

    RESERVE = [
        # Springer in der Reserve nur in der ersten Partie
        ("(match (position :attackcount N[+] . 1 100))", "1"),
        ("(match (position :attackcount n[+] . 1 100))", "1"),
        ("(match (position :attackcount [Nn][+] . 0))", "2"),
        # nach 4. Nxd5: 29 Figuren, also 35 leere Felder
        ("(match (position :attackcount N[+] . 35))", "1"),
        # Bauern nie auf die erste und achte Reihe: hoechstens 33
        ("(match (position :attackcount P[+] . 33))", "2"),
        ("(match (position :attackcount P[+] . 34 100))", "0"),
        ("(match (position :attackcount P[+] . 1 100))", "2"),
    ]
    LEER = [
        # nach 1. e4 greift die Dame e2, f3, g4 und h5 an
        ("(match (position :attackcount Q . 4))", "1"),
        ("(match (position :attackcount Q . 5 100))", "0"),
        ("(match (position :attackcount Q . 1 100))", "1"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        cls.ziele = {}
        for name, text, art in (("reserve", cls.SPRINGER + "\n" + cls.BAUERN, "Crazyhouse"),
                                ("leer", cls.NORMAL, "Normal"),
                                ("befoerdert", cls.BEFOERDERT, "Normal")):
            pgn = os.path.join(INSTANZ.heim, "ra-" + name + ".pgn")
            with open(pgn, "w", encoding="utf-8") as f:
                f.write(text)
            ziel = os.path.join(INSTANZ.heim, "ra-" + name + ".sci")
            INSTANZ.frage("::scidc::db::new {%s} %s 0" % (ziel, art))
            INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (ziel, ziel))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                          % (ziel, pgn))
            cls.ziele[name] = (ziel, art)

    @classmethod
    def tearDownClass(cls):
        for ziel, art in cls.ziele.values():
            INSTANZ.roh("::scidc::db::close {%s}" % ziel)

    def cql(self, name, abfrage):
        ziel, art = self.ziele[name]
        return INSTANZ.roh("::scidc::view::cql {%s} %s 0 {%s}" % (ziel, art, abfrage))

    def test_reserve(self):
        for abfrage, erwartet in self.RESERVE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("reserve", abfrage), (True, erwartet))

    def test_leere_felder(self):
        for abfrage, erwartet in self.LEER:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("leer", abfrage), (True, erwartet))

    def test_befoerdert(self):
        for abfrage, erwartet in self.BEFOERDERT_FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(self.cql("befoerdert", abfrage), (True, erwartet))

    def test_angefuegt(self):
        # angelegt und gefuellt: alle Partien sind in dieser Sitzung neu;
        # wieder geoeffnet keine, nach einem weiteren Import genau eine
        q = "(match :hasspecialmarker added)"
        pgn1 = os.path.join(INSTANZ.heim, "ad-1.pgn")
        pgn2 = os.path.join(INSTANZ.heim, "ad-2.pgn")
        with open(pgn1, "w", encoding="utf-8") as f:
            f.write('[Event "A"]\n[Result "*"]\n\n1. e4 *\n\n[Event "B"]\n[Result "*"]\n\n1. d4 *\n')
        with open(pgn2, "w", encoding="utf-8") as f:
            f.write('[Event "C"]\n[Result "*"]\n\n1. c4 *\n')
        z = os.path.join(INSTANZ.heim, "angefuegt.sci")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % z)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (z, z))
        try:
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}" % (z, pgn1))
            cql = lambda a: INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (z, a))
            self.assertEqual(cql(q), (True, "2"))
            INSTANZ.frage("::scidc::db::close {%s}" % z)
            INSTANZ.frage("::scidc::db::load {%s} ::probeProgress {} -readonly 0" % z)
            self.assertEqual(cql(q), (True, "0"))
            INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}" % (z, pgn2))
            self.assertEqual(cql(q), (True, "1"))
            self.assertEqual(cql("(match :not (match :hasspecialmarker added))"), (True, "2"))
        finally:
            INSTANZ.roh("::scidc::db::close {%s}" % z)


class TestCqlSprache(unittest.TestCase):
    """":language" (seit 26.12.20-b2, vorher abgewiesen): Partien mit
    Kommentaren in einer der Sprachen. Sprachen kommen im PGN in der
    ChessBase-Schreibweise " <de> " herein; der Index unterscheidet nur
    Englisch und "andere", "de" trifft also jede andere Sprache."""

    PGN = """[Event "De"]
[Result "*"]

1. e4 { <de> Hallo} *

[Event "EnDe"]
[Result "*"]

1. d4 { <en> Hi <de> Hallo} *

[Event "En"]
[Result "*"]

1. c4 { <en> Hi} *

[Event "Ohne"]
[Result "*"]

1. Nf3 {Hello} *

[Event "Leer"]
[Result "*"]

1. g3 *
"""

    FAELLE = [
        ("(match :language de)", "2"),
        ("(match :language fr)", "2"),
        ("(match :language en)", "2"),
        ("(match :language en,de)", "3"),
        ("(match :language xx)", "4"),
        ("(match :hascomments)", "4"),
        ("(match :language)", "Invalid_Language_Code"),
        ("(match :language d)", "Invalid_Language_Code"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "sprache.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "sprache.sci")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_sprachen(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                ok, antwort = INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}" % (self.ziel, abfrage))
                if ok:
                    self.assertEqual(antwort, erwartet)
                else:
                    self.assertIn(erwartet, antwort)


class TestCqlSumRangeReihenfolge(unittest.TestCase):
    """":sumrange" in einer anderen Liste als ":accumulate" (seit
    26.12.20-b3). Akkumulatoren werden je Stellung geleert; stand die Liste
    mit ":sumrange" vor der fuellenden, sah sie den Akkumulator immer leer --
    auf oberster Ebene wie unter :and/:or/:xor. Jetzt werden Listen mit
    ":sumrange" nach ihren Geschwistern ausgewertet."""

    PGN = '[Event "A"]\n[Result "*"]\n\n1. e4 d5 2. exd5 *\n'

    # "Pd2 :shift" zaehlt die weissen Bauern: in jeder Stellung acht
    FAELLE = [
        ("(match (position Pd2 :shift :accumulate a) (position :sumrange a 8))", "1"),
        ("(match (position :sumrange a 8) (position Pd2 :shift :accumulate a))", "1"),
        ("(match (position :sumrange a 7) (position Pd2 :shift :accumulate a))", "0"),
        ("(match (position :sumrange a 0) (position Pd2 :shift :accumulate a))", "0"),
        ("(match (position :and ((position :sumrange a 8) (position Pd2 :shift :accumulate a))))", "1"),
        ("(match (position :and ((position :sumrange a 7) (position Pd2 :shift :accumulate a))))", "0"),
        ("(match (position :or ((position :sumrange a 8 :check) (position Pd2 :shift :accumulate a :check))))", "0"),
        # beide treffen, also nicht genau eine (vorher traf nur die zweite)
        ("(match (position :xor ((position :sumrange a 8) (position Pd2 :shift :accumulate a))))", "0"),
        # das Muster der Hilfe (Elternliste mit :sumrange) bleibt
        ("(match (position :sumrange a 8 :and ((position Pd2 :shift :accumulate a))))", "1"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "sumrange.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "sumrange.sci")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_reihenfolge(self):
        for abfrage, erwartet in self.FAELLE:
            with self.subTest(abfrage=abfrage):
                self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                             % (self.ziel, abfrage)), (True, erwartet))


class TestCqlFolgeSchnellerPfad(unittest.TestCase):
    """Folgen ohne Tagging gehen seit 26.12.20-b4 ueber den schnellen Leser
    der Hauptlinie (vorher den vollen Pfad ueber das Game-Objekt, gut
    fuenfmal langsamer: 4000 Partien 2,70 s gegen 0,62 s). Ein Zusatz-Tag in
    der Abfrage zwingt den vollen Pfad -- beide muessen gleich antworten."""

    PGN = """[Event "Schaefer"]
[Result "1-0"]
[Source "x"]

1. e4 e5 2. Qh5 Nc6 3. Bc4 Nf6 4. Qxf7# 1-0
"""

    FOLGEN = [
        ("(position :sequence ((position Qh5) (position nc6)))", "1"),
        ("(position :sequence ((position Qh5) (position Bc4)))", "1"),
        ("(position :sequence ((position Qf7) (position Qh5)))", "0"),
        ("(position :sequence ((position :movefrom Qd1) (position Qh5)))", "1"),
        ("(position :sequence ((position :movefrom Qh5) (position :mate)))", "1"),
        ("(position :gappedsequence ((position Qh5) (position Bc4) (position :mate)))", "1"),
        ("(position :gappedsequence ((position :mate) (position Qh5)))", "0"),
        ("(position :sequence ((position :initial) (position Pe4)))", "1"),
        ("(position :sequence ((position :terminal)))", "1"),
        # Zustand in Gliedern: je Stellung einmal und in Partiereihenfolge
        # gezaehlt (seit 26.12.15). Die Dame steht in vier Stellungen auf h5.
        ("(position :gappedsequence ((position Qh5 :matchcount >=4) (position :mate)))", "1"),
        ("(position :gappedsequence ((position Qh5 :matchcount >=5) (position :mate)))", "0"),
    ]

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        INSTANZ.frage("proc ::probeLog {args} { return 0 }")
        INSTANZ.frage("proc ::probeProgress {args} { return 0 }")
        pgn = os.path.join(INSTANZ.heim, "folge.pgn")
        with open(pgn, "w", encoding="utf-8") as f:
            f.write(cls.PGN)
        cls.ziel = os.path.join(INSTANZ.heim, "folge.sci")
        INSTANZ.frage("::scidc::db::new {%s} Normal 0" % cls.ziel)
        INSTANZ.frage("::scidc::db::attach {%s} {%s}" % (cls.ziel, cls.ziel))
        INSTANZ.frage("::scidc::db::import {%s} {%s} ::probeLog {} ::probeProgress {}"
                      % (cls.ziel, pgn))

    @classmethod
    def tearDownClass(cls):
        INSTANZ.roh("::scidc::db::close {%s}" % cls.ziel)

    def test_beide_pfade(self):
        for liste, erwartet in self.FOLGEN:
            for vorsatz in ("", ":tag Source "):
                abfrage = "(match %s%s)" % (vorsatz, liste)
                with self.subTest(abfrage=abfrage):
                    self.assertEqual(INSTANZ.roh("::scidc::view::cql {%s} Normal 0 {%s}"
                                                 % (self.ziel, abfrage)), (True, erwartet))


class TestPngBilder(unittest.TestCase):
    """Seit 26.12.20-b8 liest Tk 9 die PNG-Bilder selbst. Bis dahin meldete
    Scidc mit tk_png.cpp (TkPNG von 2006) ein eigenes Format "png" an, das
    den Leser von Tk verdeckte -- gemessen: alle 641 lesbaren Bilder Pixel
    fuer Pixel samt Alpha gleich, Tks Leser 0,31 s statt 0,49 s. Zwei
    Hilfebilder waren GIF mit der Endung .png (ohne Formatangabe erkannt
    Tk sie am Inhalt) und sind umgewandelt. Jetzt muss sich jedes
    mitgelieferte PNG ausdruecklich als PNG laden lassen."""

    def test_jedes_mitgelieferte_png(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        wurzel = pfad("AppDir", "usr", "share", "scidc-beta")
        dateien = sorted(os.path.join(d, n) for d, _, ns in os.walk(wurzel)
                         for n in ns if n.endswith(".png"))
        self.assertGreater(len(dateien), 600)
        INSTANZ.frage("set ::pngFehler {}")
        for i in range(0, len(dateien), 100):
            liste = " ".join("{%s}" % f for f in dateien[i:i + 100])
            INSTANZ.frage("foreach f [list %s] { if {[catch {image create photo -file $f -format png} p]} "
                          "{ lappend ::pngFehler $f } else { image delete $p } }" % liste)
        self.assertEqual(INSTANZ.frage("set ::pngFehler"), "")

    def test_kein_eigenes_png_paket(self):
        if INSTANZ is None:
            self.skipTest(GRUND or "keine Instanz")
        # tkpng ist weg; die Tcl-Seite fragte "package require tkpng" und fiel
        # sonst auf das nicht vorhandene Img zurueck
        self.assertEqual(INSTANZ.frage("catch {package present tkpng}"), "1")


class TestUriListe(unittest.TestCase):
    """Hineinziehen aus dem Dateimanager (text/uri-list). Die Pfade kommen
    prozentkodiert; bis 26.12.20-b8 dekodierte sie weder tkdnd noch
    ::fsbox::parseUriList, und jede Datei mit Leerzeichen oder Umlaut im
    Namen galt als nicht vorhanden. Kommentarzeilen (RFC 2483: '#' am
    Anfang) wurden als Dateiname uebernommen."""

    @classmethod
    def setUpClass(cls):
        if INSTANZ is None:
            raise unittest.SkipTest(GRUND or "keine Instanz")
        ordner = os.path.join(INSTANZ.heim, "Meine Partien")
        os.makedirs(ordner, exist_ok=True)
        cls.datei = os.path.join(ordner, "Größte Siege.pgn")
        with open(cls.datei, "w", encoding="utf-8") as f:
            f.write("*\n")
        cls.kodiert = cls.datei.replace(" ", "%20").replace("ö", "%C3%B6").replace("ß", "%C3%9F")

    def aufgeloest(self, uri):
        return INSTANZ.frage("set r {}; foreach {u f} [::fsbox::parseUriList [list {%s}]] "
                             "{ lappend r [file exists $f] $f }; set r" % uri)

    def test_kodierte_pfade(self):
        for uri in ("file://" + self.kodiert, "file://localhost" + self.kodiert,
                    "file://" + self.datei):
            with self.subTest(uri=uri):
                self.assertEqual(self.aufgeloest(uri), "1 {%s}" % self.datei)

    def test_kommentarzeile(self):
        self.assertEqual(INSTANZ.frage("::fsbox::parseUriList [list {# Kommentar} {}]"), "")


class TestBaumLeistung(unittest.TestCase):
    """Leistungszahl im Zugbaum (TreeInfo::performance). Bis 26.12.20-b9
    lieferte sie fuer ECF, Schnellschach und "Rating" -1 ("don't know how
    to calculate"), und USCF kam als Elo-Zahl neben einer USCF-Durchschnitts-
    wertung heraus. Jetzt Elo-Formel fuer alle Elo-artigen Skalen, USCF und
    ECF in ihre eigene Skala zurueckgerechnet; IPS bleibt ohne Zahl.
    Gegner je Art gleich stark, Weiss holt 75 % (sechs Siege, sechs Remis)."""

    PARTIE = ('[Event "E"]\n[White "W%d"]\n[Black "B%d"]\n[Result "%s"]\n'
              '[White%s "%d"]\n[Black%s "%d"]\n\n1. e4 e5 %s\n\n')
    DURCHSCHNITT, PERFORMANCE = 6, 7		# attribute::tree::AverageRating/Performance

    def setUp(self):
        TestDatenbank.setUp(self)

    def zeile(self, art, wert):
        ziel = TestDatenbank.datei(self, "leistung_" + art, "sci")
        with open(self.pgn, "w", encoding="utf-8") as f:
            for i in range(12):
                r = "1-0" if i < 6 else "1/2-1/2"
                f.write(self.PARTIE % (i, i, r, art, wert, art, wert, r))
        TestDatenbank.anlegen(self, ziel)
        try:
            TestDatenbank.importieren(self, ziel)
        finally:
            INSTANZ.frage("::scidc::db::close {%s}" % ziel)
        INSTANZ.frage("::application::database::openBase .application {%s} no" % ziel)
        try:
            INSTANZ.frage("::scidc::tree::set {%s}" % ziel)
            INSTANZ.roh("::scidc::tree::update %s exact 0" % art)
            ende = time.time() + 10
            # ohne -sort antwortet finish mit einem Fehler, und fetch liefert
            # den Baum, den die Anwendung selbst nach ihrer Wertungsart rechnet
            z = ""
            while time.time() < ende:
                if INSTANZ.roh("::scidc::tree::finish %s exact 0 -sort 2" % art) == (True, "changed"):
                    ok, z = INSTANZ.roh("lindex [::scidc::tree::fetch] 0")
                    # erst fertig, wenn die Zeile 1.e4 alle zwoelf Partien zaehlt
                    if ok and INSTANZ.frage("lindex {%s} 2" % z) == "12":
                        break
                time.sleep(0.1)
            return (INSTANZ.frage("lindex {%s} 2" % z), INSTANZ.frage("lindex {%s} %d" % (z, self.DURCHSCHNITT)),
                    INSTANZ.frage("lindex {%s} %d" % (z, self.PERFORMANCE)))
        finally:
            INSTANZ.roh("::scidc::tree::set {}")
            INSTANZ.roh("::application::database::closeBase .application {%s}" % ziel)

    def test_leistung_je_wertungsart(self):
        # 75 % gegen 2000 Elo sind 2193; USCF und ECF ueber Elo und zurueck
        for art, wert, leistung in (("Elo", 2000, "2193"), ("Rapid", 2000, "2193"),
                                    ("Rating", 2000, "2193"), ("DWZ", 2000, "2193"),
                                    ("USCF", 2000, "2224"), ("ECF", 180, "218"),
                                    ("IPS", 2000, "-1")):
            with self.subTest(art=art):
                self.assertEqual(self.zeile(art, wert), ("12", str(wert), leistung))
