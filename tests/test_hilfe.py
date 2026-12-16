# ======================================================================
# Das Hilfesystem tcl/help/.
#
# Zwei Dinge sind hier leicht zu verwechseln:
#
#  * Quelle (.txt) und Erzeugnis (.html) haben **verschiedene**
#    Kodierungen. Alle 58 deutschen .txt sind Latin-1, sieben weitere
#    ebenfalls; jedes .html und jede Contents.dat ist UTF-8.
#  * Eine Seite, die es in ihrer Sprache nicht gibt, ist kein Fehler:
#    help.tcl faellt auf en, dann de zurueck. Geprueft wird darum, dass
#    jeder Eintrag **nach dem Rueckfall** auf eine Datei trifft.
# ======================================================================

import os
import re
import unittest

from html import unescape

from . import ist_utf8, lies_bytes, pfad

SPRACHEN = ("de", "en")   # es/it/hu/sv entfernt in 26.12.05-b9

#: Rueckfallkette aus tcl/dialogs/help.tcl (~Zeile 367).
RUECKFALL = ("en", "de")

#: Die .txt, die trotz anderer Sprache Latin-1 sind -- und darum nicht
#: mit dem Edit-Werkzeug angefasst werden duerfen.
LATIN1_AUSNAHMEN = {
    "en/CQL-Examples.txt",
    "en/CQL-File-Format.txt",
    "en/ECO-Code.txt",
    "en/Tip-of-the-Day.txt",
}


#: Seiten, deren .txt keine END-Direktive fuehrt: make_html.tcl weist sie
#: mit "Missing mandatory END" ab. Es sind die 18 Seiten, die in diesem
#: Projekt neu geschrieben wurden -- je in de und en, ihr .html wurde
#: von Hand dazu geschrieben. Eine neue Seite gehoert nicht in diese
#: Liste, sondern bekommt END (und das Erzeugnis aus dem Generator).
OHNE_END = {
    "Annotator-List-Window",
    "Board-Window",
    "Crosstable-Window",
    "Database-Export-Dialog",
    "Database-Merge",
    "Engine-Management",
    "Event-List-Window",
    "Game-History-Window",
    "Game-List-Window",
    "Game-Text-Window",
    "PGN-Export-Settings",
    "PGN-Import-Dialog",
    "Player-Card",
    "Player-Dictionary",
    "Player-List-Window",
    "Site-List-Window",
    "Tree-Games-Window",
    "Tree-Window",
}

KOMMENTAR = re.compile(r"(?s)<!--.*?-->")
AUSSCHLUSS = re.compile(r"(?ms)^EXCLUDE\b.*?^EXCLUDE-END\b.*?$")
HREF = re.compile(r"""href\s*=\s*["']([^"'#]*)""")
UEBERSCHRIFT = re.compile(r"(?is)<h([1-6])[^>]*>(.*?)</h\1>")
MARKUP = re.compile(r"(?s)<[^>]*>")
ASCII_WORT = re.compile(r"[0-9a-z]+")


def hilfetext(name):
    """Eine Hilfedatei als Text -- die Kodierung steht nicht fest.

    Fuer den Vergleich unten ist sie gleichgueltig: verglichen werden
    nur die ASCII-Anteile, und ein Latin-1-Umlaut faellt in beiden
    Dateien gleich heraus.
    """
    rohdaten = lies_bytes(os.path.join("tcl/help", name))
    try:
        return rohdaten.decode("utf-8")
    except UnicodeDecodeError:
        return rohdaten.decode("latin-1")


def struktur(text, ist_quelle):
    """Verweise und Abschnittsueberschriften einer Hilfeseite.

    Drei Dinge muessen dabei heraus, sonst meldet der Vergleich
    Unterschiede, die keine sind:

      * Kommentarbloecke -- in den Quellen steht dort der Lizenzkopf
        und manch stillgelegter Absatz;
      * EXCLUDE ... EXCLUDE-END -- diese Abschnitte nimmt make_html.tcl
        ausdruecklich **nicht** ins Erzeugnis auf (in
        CQL-Position-List.txt liegt ein ganzer Block darin);
      * Ueberschriften mit %...% -- das sind Platzhalter, die im
        Erzeugnis durch den uebersetzten Text ersetzt sind.
    """
    text = KOMMENTAR.sub(" ", text)

    if ist_quelle:
        text = AUSSCHLUSS.sub(" ", text)

    verweise = set(z for z in HREF.findall(text)
                   if z and not z.startswith(("http", "mailto", "../styles")))
    ueberschriften = set()

    for _, innen in UEBERSCHRIFT.findall(text):
        roh = MARKUP.sub(" ", unescape(innen))

        if "%" in roh:
            continue

        schluessel = " ".join(ASCII_WORT.findall(roh.lower()))

        if schluessel:
            ueberschriften.add(schluessel)

    return verweise, ueberschriften


def hilfepfad(*teile):
    return pfad("tcl", "help", *teile)


def seiten_des_verzeichnisses(sprache):
    """Die in Contents.dat genannten HTML-Dateien."""
    datei = hilfepfad(sprache, "Contents.dat")
    if not os.path.isfile(datei):
        return []
    text = lies_bytes(os.path.join("tcl/help", sprache, "Contents.dat")).decode("utf-8")
    return sorted(set(re.findall(r"[A-Za-z0-9._-]+\.html", text)))


def txt_dateien():
    """Alle Hilfequellen als Pfad relativ zu tcl/help/."""
    ergebnis = []
    for sprache in SPRACHEN:
        ordner = hilfepfad(sprache)
        if not os.path.isdir(ordner):
            continue
        for name in sorted(os.listdir(ordner)):
            if name.endswith(".txt"):
                ergebnis.append("%s/%s" % (sprache, name))
    return ergebnis


class TestInhaltsverzeichnis(unittest.TestCase):
    def test_jede_sprache_hat_ein_verzeichnis_oder_keines(self):
        """Beide gepflegten Sprachen fuehren eines."""
        mit = [s for s in SPRACHEN if os.path.isfile(hilfepfad(s, "Contents.dat"))]
        self.assertIn("de", mit)
        self.assertIn("en", mit)

    def test_jedes_verzeichnis_ist_utf8(self):
        for sprache in SPRACHEN:
            datei = os.path.join("tcl/help", sprache, "Contents.dat")
            if not os.path.isfile(pfad(datei)):
                continue
            with self.subTest(sprache=sprache):
                self.assertTrue(ist_utf8(lies_bytes(datei)))

    def test_die_klammern_sind_ausgeglichen(self):
        """Das Format ist eine Tcl-Liste: {{{Titel} {Datei.html}}}."""
        for sprache in SPRACHEN:
            datei = os.path.join("tcl/help", sprache, "Contents.dat")
            if not os.path.isfile(pfad(datei)):
                continue
            text = lies_bytes(datei).decode("utf-8")
            with self.subTest(sprache=sprache):
                self.assertEqual(text.count("{"), text.count("}"))

    def test_jeder_eintrag_trifft_nach_dem_rueckfall_auf_eine_datei(self):
        """Fehlt die Seite auch in en und de, zeigt die Hilfe nichts."""
        for sprache in SPRACHEN:
            for seite in seiten_des_verzeichnisses(sprache):
                orte = [sprache] + [s for s in RUECKFALL if s != sprache]
                with self.subTest(sprache=sprache, seite=seite):
                    self.assertTrue(
                        any(os.path.isfile(hilfepfad(ort, seite)) for ort in orte),
                        "weder in %s noch im Rueckfall %s vorhanden"
                        % (sprache, list(RUECKFALL)))

    def test_deutsch_und_englisch_sind_vollstaendig(self):
        """Die beiden gepflegten Sprachen tragen jede genannte Seite selbst."""
        for sprache in ("de", "en"):
            for seite in seiten_des_verzeichnisses(sprache):
                with self.subTest(sprache=sprache, seite=seite):
                    self.assertTrue(os.path.isfile(hilfepfad(sprache, seite)))


class TestKodierungen(unittest.TestCase):
    def test_jede_html_datei_ist_utf8(self):
        for sprache in SPRACHEN:
            ordner = hilfepfad(sprache)
            if not os.path.isdir(ordner):
                continue
            for name in sorted(os.listdir(ordner)):
                if not name.endswith(".html"):
                    continue
                with self.subTest(datei="%s/%s" % (sprache, name)):
                    self.assertTrue(
                        ist_utf8(lies_bytes(os.path.join("tcl/help", sprache, name))))

    def test_die_deutschen_quellen_sind_latin1(self):
        """Alle de/*.txt sind Latin-1 -- Python-Binary-I/O statt Edit-Werkzeug."""
        for name in txt_dateien():
            if not name.startswith("de/"):
                continue
            rohdaten = lies_bytes(os.path.join("tcl/help", name))
            if all(b < 128 for b in rohdaten):
                continue
            with self.subTest(datei=name):
                self.assertFalse(ist_utf8(rohdaten),
                                 "%s liest sich als UTF-8, die Dokumentation "
                                 "fuehrt de/ als Latin-1" % name)

    def test_die_dokumentierten_ausnahmen_sind_noch_latin1(self):
        """Steht eine Datei nicht mehr auf der Liste, ist die Doku veraltet."""
        for name in sorted(LATIN1_AUSNAHMEN):
            datei = os.path.join("tcl/help", name)
            if not os.path.isfile(pfad(datei)):
                continue
            with self.subTest(datei=name):
                self.assertFalse(ist_utf8(lies_bytes(datei)),
                                 "%s ist inzwischen UTF-8 -- Liste in CLAUDE.md "
                                 "nachziehen" % name)

    def test_die_uebrigen_quellen_sind_utf8(self):
        """Eine neue Latin-1-Datei muss in die Liste, sonst wird sie zerlegt."""
        for name in txt_dateien():
            if name.startswith("de/") or name in LATIN1_AUSNAHMEN:
                continue
            with self.subTest(datei=name):
                self.assertTrue(ist_utf8(lies_bytes(os.path.join("tcl/help", name))),
                                "%s ist kein UTF-8 -- in LATIN1_AUSNAHMEN "
                                "aufnehmen und nur mit Binary-I/O bearbeiten" % name)


class TestPaare(unittest.TestCase):
    def test_zu_jeder_quelle_gehoert_ein_erzeugnis(self):
        """make_html.tcl wird nicht aufgerufen -- .txt und .html werden
        von Hand synchron gehalten. Eine Quelle ohne HTML sieht niemand."""
        for name in txt_dateien():
            html = pfad("tcl/help", name[:-4] + ".html")
            with self.subTest(datei=name):
                self.assertTrue(os.path.isfile(html),
                                "%s hat kein .html" % name)


class TestErzeugbarkeit(unittest.TestCase):
    """make_html.tcl verlangt eine END-Direktive als letzte Zeile.

    Gemessen 26.11.14 ueber alle 149 Paare: 79 Erzeugnisse sind
    **byteweise** das, was der Generator aus ihrer Quelle macht, 31
    sind davon abgewichen (ihr Kopf wurde von Hand modernisiert, der
    Generator steht noch auf dem Scidb-Stand mit
    sourceforge-Verweisen), 36 Quellen fuehren kein END, und drei
    scheiterten an ihrer Kodierung (es/File-Selection-Dialog,
    es/Overview, it/Clipbase, Latin-1 ohne CHARSET-Zeile; mit den
    Sprachen es/it in 26.12.05-b9 entfernt).
    Nachmessen laesst sich das nur mit dem Generator selbst:

        cd tcl/help/de && LD_LIBRARY_PATH=../../../deps/tcltk/lib \\
            ../../../deps/tcltk/bin/wish9.0 ../make_html.tcl Clipbase.txt \\
            | diff - Clipbase.html
    """

    def test_die_quellen_ohne_end_sind_die_bekannten(self):
        ohne = set()

        for name in txt_dateien():
            zeilen = lies_bytes(os.path.join("tcl/help", name)).split(b"\n")

            if not any(z.startswith(b"END") for z in zeilen):
                ohne.add(os.path.basename(name)[:-4])

        self.assertEqual(ohne, OHNE_END,
                         "neu ohne END: %s | nicht mehr ohne END: %s"
                         % (sorted(ohne - OHNE_END), sorted(OHNE_END - ohne)))


class TestAbgleich(unittest.TestCase):
    """Quelle und Erzeugnis muessen dieselben Abschnitte nennen.

    make wird hier nicht aufgerufen, .txt und .html werden von Hand
    synchron gehalten -- und genau das geht vergessen. Verglichen
    werden Abschnittsueberschriften und innere Verweise, nicht der
    Fliesstext: der steht in der Quelle als Markup und im Erzeugnis
    gesetzt, mit aufgeloesten Platzhaltern und erzeugten
    Querverweisen.

    Geprueft wird **eine** Richtung: was in der Quelle steht, muss im
    Erzeugnis ankommen. Die Gegenrichtung ist so nicht messbar -- der
    Generator fuegt Querverweise hinzu und loest die %...%-Platzhalter
    zu Ueberschriften auf, die in der Quelle nirgends stehen.

    Gefunden hat der Fall beim ersten Lauf zwei Stellen: in
    es/Overview.txt stand noch der Verweis auf die geloeschte Seite
    Development-Roadmap.html (Schritt 4 der Entfernen-Checkliste, nur
    fuer es vergessen), und in es/Database-Formats.txt hiess ein
    Abschnitt "formato antiguo", im ausgelieferten .html aber
    "formato anterior".
    """

    def test_jede_quelle_nennt_dieselben_abschnitte_wie_ihr_erzeugnis(self):
        for name in txt_dateien():
            erzeugnis = name[:-4] + ".html"

            if not os.path.isfile(pfad("tcl/help", erzeugnis)):
                continue

            quelle = struktur(hilfetext(name), True)
            ziel = struktur(hilfetext(erzeugnis), False)

            with self.subTest(datei=name):
                self.assertEqual(quelle[0] - ziel[0], set(),
                                 "Verweis nur in der Quelle")
                self.assertEqual(quelle[1] - ziel[1], set(),
                                 "Abschnitt nur in der Quelle")


class TestCqlBeispiele(unittest.TestCase):
    """Die Beispiele der CQL-Hilfe sind formal vollstaendig, seit 26.12.16-b3.

    Bis dahin hatten fuenf Beispiele eine Klammer zu viel oder zu wenig, und
    eines in CQL-Relation-List begann mit "position" statt "(position" -- der
    Sammler in Lage 3 setzte die Klammer stillschweigend davor. Ob ein
    Beispiel auch etwas findet, prueft Lage 3 (TestCqlHilfe); hier nur der
    Aufbau, ohne laufendes Programm. Geprueft wird die englische Hilfe, aus
    der Lage 3 sammelt.
    """

    def test_klammern(self):
        from .test_laufend import cql_hilfebeispiele
        beispiele = cql_hilfebeispiele()
        self.assertGreater(len(beispiele), 300)
        for seite, abfrage in beispiele:
            with self.subTest(seite=seite, abfrage=abfrage[:60]):
                self.assertTrue(abfrage.startswith("("))
                tiefe = 0
                for c in abfrage:
                    tiefe += {"(": 1, ")": -1}.get(c, 0)
                    self.assertGreaterEqual(tiefe, 0, "schliessende Klammer zu viel")
                self.assertEqual(tiefe, 0, "Klammern nicht ausgeglichen")


#: Funktionswoerter, an denen ein deutscher Absatz zu erkennen ist. Ein
#: einzelnes Wort reicht nicht ("die" ist auch englisch, "Partie" steht in
#: manchem Beispielkommentar) -- verdaechtig ist erst eine Zeile mit
#: mindestens zwei davon und mehr deutschen als englischen.
DEUTSCH = set("""und der die das nicht wird werden eine einer einen ist sind
mit fuer auf oder auch wenn dass nur sich diese dieser dieses bei zum zur
kann wurde siehe alle wie ein im den dem des von""".split()) | {"für", "daß", "können", "Züge"}
ENGLISCH = set("the is of and a to in for with be this that are or".split())
WORT = re.compile(r"[A-Za-zÄÖÜäöüß]+")


class TestEnglischOhneDeutsch(unittest.TestCase):
    """Die englische Hilfe enthaelt keine deutschen Absaetze, seit 26.12.16-b4.

    Bis dahin standen in en/CQL-Position-List gut 300 deutsche Zeilen (18
    Abschnitte, darunter :pawncount fast ganz), dazu Reste in
    CQL-Piece-Designators, CQL-Match-List und CQL-Percentage-Specifiers und
    deutsche Zusaetze in den Ueberschriften ("<n>(Schachgebot?)</n>").
    Auskommentierte Zeilen (Tip-of-the-Day fuehrt deutsche Tipps mit "#"),
    Kommentarbloecke und CQL-Kommentare (";") zaehlen nicht -- das
    Beispielskript in CQL-File-Format zeigt ausdruecklich eine deutsche
    Beschreibung ("; Description (de): ...").
    """

    def test_keine_deutschen_zeilen(self):
        for name in txt_dateien():
            if not name.startswith("en/"):
                continue
            text = KOMMENTAR.sub(" ", hilfetext(name))
            for nr, zeile in enumerate(text.split("\n"), 1):
                if zeile.startswith("#") or zeile.lstrip().startswith(";"):
                    continue
                woerter = WORT.findall(MARKUP.sub(" ", zeile))
                de = sum(1 for w in woerter if w in DEUTSCH)
                en = sum(1 for w in woerter if w in ENGLISCH)
                with self.subTest(datei=name, zeile=nr):
                    self.assertFalse(de >= 2 and de > en, zeile.strip()[:80])
                    self.assertNotIn("<n>(", zeile)


class TestAnker(unittest.TestCase):
    """Jeder Verweis auf einen Anker einer Hilfeseite trifft, seit 26.12.16-b4.

    Am Vorstand waren es 137 tote Anker: Tippfehler (catureforced,
    pieccount, "ratingdifference:"), falsche Praefixe (#match:markall in der
    Stellungsliste), Verweise auf Abschnitte zu Schluesselwoertern, die es
    nicht gibt, und seit 26.12.16-b5 auch die 90 aus ECO-Code: die Baende-
    listen in ECO-Codes.txt (seit dem Scidb-Import) verwiesen auf "A11-A19",
    "A22-A09" usw., die Abschnitte heissen "A10-A19", "A20-A29".
    """

    def test_innere_verweise(self):
        anker = {}
        for sprache in SPRACHEN:
            for name in os.listdir(hilfepfad(sprache)):
                if name.endswith(".html"):
                    text = lies_bytes(os.path.join("tcl/help", sprache, name)).decode("utf-8")
                    anker["%s/%s" % (sprache, name)] = (text, set(re.findall(r'id="([^"]+)"', text)))
        for datei, (text, _) in sorted(anker.items()):
            sprache = datei.split("/")[0]
            for ziel in re.findall(r'href="([^"]+)"', text):
                if ziel.startswith(("http", "mailto", "../")) or "#" not in ziel:
                    continue
                seite, marke = ziel.split("#", 1)
                schluessel = datei if not seite else "%s/%s" % (sprache, seite)
                if schluessel not in anker:
                    continue
                with self.subTest(datei=datei, ziel=ziel):
                    self.assertIn(marke, anker[schluessel][1])


class TestKommandozeile(unittest.TestCase):
    """Command-Line-Options nennt genau die Optionen aus exec.tcl, seit 26.12.16-b4.

    Bis dahin hiessen zwei Optionen in der Hilfe anders als im Programm
    (--dont-recover, --recover-old: das Programm meldet "Unrecognized
    option" und tut nichts), die deutsche Hilfe beschrieb ein nicht
    vorhandenes --update-player-photos, und fuenf Optionen fehlten.
    --session-id gehoert nicht dazu: es steht nicht in ProgramOptions,
    sondern wird vom Sitzungsverwalter uebergeben und still uebersprungen.
    """

    def test_optionen(self):
        exec_tcl = lies_bytes("tcl/exec.tcl").decode("utf-8")
        block = exec_tcl[exec_tcl.index("set ProgramOptions"):exec_tcl.index("array set Options")]
        programm = set(re.findall(r'\[list "(--[a-z-]*)"', block))
        self.assertIn("--dont-recover-files", programm)
        for sprache in SPRACHEN:
            hilfe = set(re.findall(r"<code>(--[a-z-]*)</code>",
                                   hilfetext("%s/Command-Line-Options.txt" % sprache)))
            with self.subTest(sprache=sprache):
                self.assertEqual(hilfe, programm)


class TestCqlSchluesselwoerter(unittest.TestCase):
    """Jedes beschriebene CQL-Schluesselwort steht in der Tabelle des Parsers,
    seit 26.12.16-b4.

    Gemessen am Programm lehnte die Suche bis dahin 17 beschriebene Woerter
    mit "Invalid_Keyword" ab: :error (dessen Fehlercodes ChessBase-Formate
    betrafen), :match und :skip in Stellungslisten, im Deutschen ausserdem
    :blackid/:whiteid/:playerid, :comment*, :eco*, :kingonthehill,
    :threechecks, :perpendicular, :piececountdifference, und
    :ischess960/:isshufflechess/:startposition als Stellungs- statt
    Suchlistenwort. Ein "*" im Namen (Anker "_") ist eine Lesart des
    Grundworts und steht nicht eigens in der Tabelle.
    """

    LISTEN = (("match", "cql_match.cpp"),
              ("position", "cql_position.cpp"),
              ("relation", "cql_relation.cpp"))

    def test_abschnitte_gegen_parser(self):
        for art, quelle in self.LISTEN:
            code = lies_bytes(os.path.join("src/db/cql", quelle)).decode("utf-8", "replace")
            woerter = set(re.findall(r'Pair\("([^"]+)"', code))
            self.assertTrue(woerter)
            for sprache in SPRACHEN:
                name = "%s/CQL-%s-List.txt" % (sprache, art.capitalize())
                text = AUSSCHLUSS.sub(" ", KOMMENTAR.sub(" ", hilfetext(name)))
                for wort in re.findall(r'<h3 id="%s:([^"]+)"' % art, text):
                    with self.subTest(datei=name, wort=wort):
                        self.assertIn(wort.rstrip("_"), woerter)

    #: Woerter der Parser-Tabellen ohne eigenen Abschnitt, mit Grund. Seit
    #: 26.12.16-b6 hat jedes andere einen -- bis dahin fehlten 25, darunter
    #: alle ":no..."-Formen, :piecedrop, :fiftymoverule und :preceding.
    OHNE_ABSCHNITT = {
        "match:position",       # die Stellungsliste selbst: eigene Seite
        "match:language",       # Keyword_Not_Implemented
        "position:endmost",     # Keyword_Not_Implemented
        "position:following",   # Keyword_Not_Implemented
        # umgesetzt seit 26.12.15, der Abschnitt steht aber in EXCLUDE: sein
        # Beispiel (Tripelbauern) trifft am Programm auch einen Doppelbauern
        # (gemessen 26.12.17: 3 statt 2 Partien)
        "position:reset",
    }

    def test_jedes_wort_beschrieben(self):
        for art, quelle in self.LISTEN:
            code = lies_bytes(os.path.join("src/db/cql", quelle)).decode("utf-8", "replace")
            woerter = {w.replace("*", "_") for w in re.findall(r'Pair\("([^"]+)"', code)}
            for sprache in SPRACHEN:
                name = "%s/CQL-%s-List.txt" % (sprache, art.capitalize())
                text = AUSSCHLUSS.sub(" ", KOMMENTAR.sub(" ", hilfetext(name)))
                ids = set(re.findall(r'<h3 id="%s:([^"]+)"' % art, text))
                for wort in sorted(woerter - ids):
                    with self.subTest(datei=name, wort=wort):
                        self.assertIn("%s:%s" % (art, wort), self.OHNE_ABSCHNITT)


class TestNurDeutschUndEnglisch(unittest.TestCase):
    """Die Hilfe gibt es nur auf Deutsch und Englisch -- festgelegt am
    16.12.2026 (26.12.16-b5). Die Verzeichnisse es/it/hu/sv sind seit
    26.12.05-b9 entfernt; bis b5 fuehrte make_html.tcl noch ihre
    Figurenbuchstaben, und tcl/help/README beschrieb, wie man eine weitere
    Sprache anlegt.
    """

    def test_sprachverzeichnisse(self):
        ordner = sorted(n for n in os.listdir(hilfepfad())
                        if os.path.isdir(hilfepfad(n)) and len(n) == 2)
        self.assertEqual(ordner, list(SPRACHEN))
        appdir = pfad("AppDir", "usr", "share", "scidc-beta", "help")
        if os.path.isdir(appdir):
            self.assertEqual(sorted(n for n in os.listdir(appdir) if len(n) == 2), list(SPRACHEN))

    def test_generator(self):
        text = lies_bytes("tcl/help/make_html.tcl").decode("utf-8")
        block = text[text.index("array set Pieces {"):]
        block = block[:block.index("}\n}") + 1]
        self.assertEqual(sorted(re.findall(r"^\t([a-z]{2}) \{", block, re.M)), list(SPRACHEN))
