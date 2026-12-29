# Änderungsprotokoll – Scidc

Versionierte Änderungen, neueste zuerst. Versionsschema **`JJ.MM.TT bN`** (Jahr.Monat.Tag + Tages-Build-Zähler).

> **Pflegehinweis:** Bei jedem versionierten Code-Commit (der den Build-Zähler erhöht) hier einen Eintrag
> mit der neuen Versionsnummer ergänzen – analog zum Versions-Bump in den drei Versionsdateien.
> Reine Housekeeping-Commits ohne `bN` müssen nicht eingetragen werden.

## 26.12.29

- **b1** – **Abhängigkeits-Updates**: Tcl/Tk 9.0.4 → 9.0.5 (`build-tcltk.sh`: neue Vorgabeversion und URLs auf den
  direkten SourceForge-Mirror umgestellt, dazu SHA256-Prüfung der Tarballs; `deps/tcltk` neu gebaut, kompletter
  Neubau von Scidc und grüne Prüfreihe gegen 9.0.5). zziplib 0.13.80 → 0.13.81 (die fünf im Baum liegenden
  geänderten Dateien `err.c`, `fetch.h`, `format.h`, `plugin.c`, `zip.c` übernommen, Versionsstring in
  `_config.h`; Änderungen betreffen Fehlertexte, Zip64-Extra-Blöcke und Windows-only-Code). Arasan-Engine im
  Downloadkatalog v26.1 → v27.0 (`tools/make-engine-catalog.py`, fünf Varianten mit neuer SHA-256). Tcl/Tk 9.1
  bleibt zurückgestellt. hyph-utf8: CTAN 2026-02-21 geprüft – Musterkörper identisch mit 2024-02-28, kein Update nötig.

## 26.12.22

- **b2** – **Text-Fork: Cursor bei `-padx 0`, Randfarbe, Neuzeichnen** (die beiden letzten, kosmetischen Punkte aus
  `revised_text`, Bug 6e16952a49 und d2331df5a6). (1) Bei `-padx 0` war der Cursor unsichtbar: seine Breite wurde
  auf den Innenabstand begrenzt. Jetzt ist er immer `-insertwidth` breit, die linke Hälfte wird abgeschnitten – wie
  Upstream in der späteren Fassung; 8ea887e51 allein (Mindestbreite 1) zeichnete im Fork weiterhin nichts.
  (2) `-lmargincolor` malte einen Streifen in den Innenabstand, auch ohne linken Rand (ff4381409). Upstream beginnt
  dabei bei `padX` ohne Rahmen und endet einen Pixel vor dem Text; hier wird genau der Rand gefüllt.
  (3) `RegionIntersects` zählte eine Zeile, die genau am Anfang der ungültigen Region endet, mit (63094426b,
  fddf4eebf) – im Fork ohne messbare Wirkung (105 Konstellationen, dieselben Zeilen neu gezeichnet), aber
  folgerichtig. Scidc benutzt weder `-padx 0` an Textfeldern noch `-lmargincolor`; mit den Vorgaben (`-padx 1`,
  Cursorbreite 2) zeichnet alles wie vorher (201 Upstream-Tests aus `textDisp.test` an beiden Ständen gleich).
  Neu: `test_text_cursor_und_randfarbe`, misst die Bildpunkte über `XGetImage` (Gegenprobe: drei von vier Fällen rot).

- **b1** – **Text-Fork: neun Absturzursachen bei Undo, `replace`, weichen Trennstrichen und Umlauten**. Gefunden
  mit Zufallsfolgen aus `insert`/`delete`/`replace`/`tag`/`mark`/`edit undo` unter ASan und mit den Upstream-Tests
  der übrigen Nebenzweig-Korrekturen von `revised_text` (514 Tests, je einer in eigenem Prozess). (1) Undo einer
  Gruppe aus mehreren Schritten verglich in `FindNewTopPosition` mit einem `topIndex`, dessen Zeile der erste
  Schritt gelöscht hatte – die neue Position wird jetzt nach jedem Löschschritt gesetzt, wie in `DeleteIndexRange`
  (eigene Korrektur). (2) Zwei Löschungen rückwärts (Rücktaste) wurden mit negativem Anfang zusammengelegt –
  `TkBTreeJoinUndoDelete` aus 35be095ae/71143ee71. (3) `replace` über die oberste Zeile verglich beim Einfügen
  mit dem gesicherten, nicht neu aufgebauten `topIndex` (eigene Korrektur). (1) und (3) greifen nur, solange das
  Widget nicht angezeigt wird (verdeckter Reiter oder Bereich). (4) `count` – und damit `replace` – über einen
  weichen Trennstrich brach ab (fe45aee0b). (5) Zeichen vor und nach einem weichen Trennstrich wurden nicht mit
  den Nachbarn zusammengelegt (759236914, 54008fb78). (6) Zwei weiche Trennstriche hintereinander (d1aae4460).
  (7) Weicher Trennstrich mit Zeilenumbruch in einer Zeile mit Tags (2ae37b236). (8) Indexrechnung in Bytes statt
  Zeichen bei Umlauten, etwa `tag add` auf einem Umlaut vor einem Bild (b1086fc58). (9) Undo von `tag raise`
  gab den Tag beim Zerstören des Widgets doppelt frei (fe2ad007a) – der Kommentareditor hebt Tags in einem Widget
  mit Undo an. Weiche Trennstriche können aus PGN-Kommentaren kommen. Vorher stürzten 98 von 100 Zufallsläufen ab
  (nicht angezeigtes Widget), jetzt keiner von 280. Neu: `test_text_undo_replace_trennstrich` (neun Fälle,
  Gegenprobe: alle neun brechen am alten Stand ab).

## 26.12.21

- **b1** – **Text-Fork: Undo nach einer Einfügung davor** (`revised_text` 6fdbb1b0e, [cef1ef9d52]). Eine Einfügung
  wurde im Undo-Stapel mit der vorigen zusammengelegt, wenn sie dort endete, wo jene begann – obwohl sie jene
  verschoben hatte. `edit undo` entfernte dann falsche Bereiche oder brach mit einer Zusicherung ab, auch mit den
  Voreinstellungen des Kommentareditors. Zusammengelegt wird nur noch Anhängen. Dazu der Schutz in
  `edit info -undocommands` nach `tag delete` (8a0ed796e; vorher Speicherzugriffsfehler, von Scidc nicht benutzt).
  Von den sieben durchgesehenen Undo-/Use-after-free-Zusammenführungen sind die übrigen für Scidc nicht erreichbar:
  `-elide`, `delete -marks`/`-inclusive` und `-steadymarks` mit Undo benutzt Scidc nicht, und die Stücke-Korrektur
  der Anzeige (e35eb0d4f) gilt nur mit `TK_LAYOUT_WITH_BASE_CHUNKS` (macOS). Neu:
  `test_text_undo_einfuegung_davor` nach text-27.48 bis 27.50 (Gegenprobe: falscher Bereich entfernt).

## 26.12.20

- **b22** – **Fünf Korrekturen aus dem Original des Text-Forks** (`tcltk/tk`, Zweig `revised_text`, seit der Basis
  `0cdc1b6f2` vom 01.10.2018): `ResizeLengths` las über den Puffer auf dem Stack hinaus (ecb9bad04, Tags mit
  `-undo 1`); `TextGetText` stürzte ab, wenn das Ende in verborgenem Text lag (cfc0c9461); `TkBTreeNextDisplayLine`
  rechnete falsch (3558b31ca – „951.0 + 1 displaylines“ lieferte 1002.0 statt 952.0); `UpdateElideInfo` brach beim
  Umschalten von `-elide` mit einer Zusicherung ab (d94abc767); `TkTextUpdateLineMetrics` rechnet veraltete
  Anzeigezeilen vorher neu (3223b613a). Scidc benutzt `-elide` nicht; erreichbar ist für Scidc vor allem der erste
  Fall (Undo im Kommentareditor). Neu: `test_text_korrekturen_aus_revised_text` nach den Upstream-Tests
  (Gegenprobe: zwei Abstürze, eine falsche Zeile; `ResizeLengths` und `TkTextUpdateLineMetrics` nicht nachstellbar).
- **b21** – **`tools/check-forks.py` sucht an der richtigen Stelle**: die Bewertung prüfte, *ob* eine Zeile im Fork
  vorkommt, nicht *wo*. Eine allgemeine Zeile wie `if (nodePtr) {` steht irgendwo immer – so galt die fehlende
  Absturzkorrektur `revised_text` 3558b31ca als „schon drin“. Jetzt wird jeder Hunk über seine Kontextzeilen im Fork
  verortet und nur dort gesucht; bei gleichem Kontext an zwei Stellen entscheiden die geänderten Zeilen (gemessen an
  TreeCtrl 283413c). Eichung jetzt 12 von 15. Gefunden bei der rückwirkenden Durchsicht von `revised_text` seit der
  Basis des Text-Forks (`0cdc1b6f2`, 01.10.2018): fünf Absturzkorrekturen fehlen, s. TODO-Liste. Zwei Testfälle
  dazu, Gegenprobe rot.
- **b20** – **Überwachung der Originale der drei Tk-Forks**: `tools/check-forks.py` meldet neue Commits an
  `tcltk/tk` (Zweig `revised_text`, Vorlage des Text-Forks), `tcltk-depot/tktreectrl`, `olebole/tkhtml3` und
  `Andereoo/TkinterWeb-Tkhtml` seit dem in `tools/fork-upstreams.json` gesichteten Stand und bewertet jede geänderte
  Datei gegen den Fork: ohne Gegenstück / schon drin / anwendbar / abgewichen; Fehlerbehebungen sind markiert.
  Läuft im Tagesblock von `build-appimage.sh` nach `check-updates.py`, rein informativ. `--quittieren` trägt den
  gesichteten Stand ein, `--commit` bewertet einen einzelnen Commit. Geeicht an 15 Upstream-Commits mit bekanntem
  Ergebnis (11 richtig, die übrigen melden „anwendbar“, wo wir anders behoben haben). Neu: `tests/test_forks.py`
  (Lage 1, ohne Netz; Gegenprobe: jede der sechs Eichkorrekturen einzeln abgeschaltet → rot).
- **b19** – **Windows- und macOS-Zweige aus dem eigenen C++-Code entfernt** (nur Linux seit 19.12.2026): 30 Dateien
  unter `src/mstl`, `src/sys`, `src/tk`, `src/util` sowie `src/tkscidc.cpp`, rund 820 Zeilen. Entfernt mechanisch
  (die Zielsymbole `__WIN32__`, `_WIN32`, `WIN32`, `__MacOSX__`, `__APPLE__` u. ä. als nicht definiert, `__unix__` als
  definiert); Direktiven ohne diese Symbole blieben unverändert. Fremdcode (Tk-Forks, zlib, expat …) ist nicht
  angefasst. Dazu `tcl/dnd/tkdnd_windows.tcl` und `tkdnd_macosx.tcl` entfernt – sie standen nie im Bundle.
  `sys::info::isWindows()` bleibt (fest `false`, Vorgabe für Zeilenenden in ZIP-Archiven).
- **b18** – **`$text checksum` stürzte bei jedem Text ab** (Text-Fork, `TextChecksumCmd`): die Endmarke wurde auf NULL
  gesetzt, sobald sie in einer anderen Zeile lag als die Startmarke – also immer –, und die Schleife lief über die
  letzte Zeile hinaus in einen Nullzeiger. Jetzt endet sie an der Endmarke und in jedem Fall am Ende der letzten
  Zeile. Scidc ruft den Befehl nicht auf; gefunden bei b17. Neu: `test_text_checksum` (Gegenprobe: Instanz stirbt).
- **b17** – **Korrekturen aus TreeCtrl- und Tkhtml3-Upstream nachgezogen**, nach Prüfung von 19 Upstream-Fixes gegen die
  Forks. (1) `Tcl_GetIndexFromObjStruct` mit einer Tabelle auf dem Stack: Tcl merkt sich ihre Adresse im `Tcl_Obj`
  und lieferte für eine andere Tabelle an derselben Adresse den alten Index (Upstream TreeCtrl 2012, „Brian
  Griffin's crash“). Acht Stellen bekommen `TCL_INDEX_TEMP_TABLE`: TreeCtrl `item`, Tkhtml `csssearch.c`,
  `htmlutil.c`, `htmltcl.c` (zweimal, eine davon `callSubCmd` für drei Befehle), Text-Widget `dump`. Gemessen:
  `$html tag index …` führte `tag remove` aus, statt abzuweisen. Im Text-Widget nicht nachstellbar, eingebaut nach
  Tcl-Vorgabe. (2) Tkhtml `search`: ein ungültiger Selektor ließ einen Cache-Eintrag mit NULL zurück, das nächste
  `reset` stürzte ab; dazu reservierte die Suche drei Bytes zu viel und ließ den Parser dahinter lesen (Upstream CVS
  1142/1144). (3) `Tcl_AppendResult(…, 0)` → `NULL` an 22 Stellen in Tkhtml (Upstream 2015). Nicht übernommen, weil
  am Fork nicht nachstellbar: `!important` im style-Attribut, fehlerhafte Tabellen. Neu:
  `test_tkhtml_stapeltabelle_und_suchcache` (Gegenprobe rot, bzw. Instanz stirbt).
- **b16** – **Zeichensatzerkennung: uchardet 0.0.8 statt universalchardet von 2012.** Die alte Kopie hielt
  tschechische, polnische, ungarische und türkische Texte (cp1250, iso8859-2, iso8859-9) für iso8859-1 – gemessen an
  28 Probetexten gegen beide Bibliotheken. Wirksam ist das beim Laden einer SI3/SI4-Partie: der Decoder rät die
  Kodierung je Partie aus Tags und Kommentaren (die Namensbasis nicht – beim Öffnen wird `auto` in
  `Database::open` zu UTF-8, der Erkennungszweig in `readNamebases` ist nur für Dateien ohne Kennung). Bei kurzen
  polnischen Texten wählt uchardet iso8859-2 statt cp1250, dann fehlt nur „ź“; vorher waren alle Sonderzeichen falsch. `src/util/universalchardet` enthält jetzt `src/` und `src/LangModels/` von uchardet unverändert
  (Prüfsumme des Tarballs gegen die veröffentlichte geprüft); die Tcl-Namen, die vorher in `encodingNames.h` im
  Fremdcode standen, bildet die eigene Klasse `TclCharsetDetector` ab. Reiner ASCII-Text wird wie bisher nicht
  gemeldet. Die `eStateMax`-Ergänzung aus b4 des Audits entfällt: uchardet führt die Zustände als `int`. Neu:
  `t_chardet.cpp` (Lage 2), `test_si4_kommentar_in_cp1250_wird_erkannt` (Lage 3, Gegenprobe rot: „Erõs“).
- **b15** – **Deutsche Trennmuster aus hyph-utf8 (2024).** Die Muster von 2012 trennten selbst bei richtigem Programm
  „kur-z-en“, „Da-tein-amen“, „Co-de“ und ließen „einen“ ungetrennt; sie stimmten nur bei 39 von 3805 Einträgen des
  Wörterbuchs mit ihm überein. Jetzt `hyph-de-1996.tex` (Deutschsprachige Trennmustermannschaft, 2024-02-28, MIT,
  Kopf samt Lizenz in `pattern/de.dat` erhalten): 3098 von 3805. Das Wörterbuch ist ausgedünnt: entfernt sind die
  Einträge, die die Muster ohnehin gleich trennen (3098), und die nach der alten st-Regel (423, „rü-stet“); es bleiben
  284 echte Ausnahmen („Al-ler-gie“, „As-pekt“). Programm und Python-Nachbildung des Liang-Algorithmus stimmen bei 3000
  Hilfewörtern überein. Lizenz in `info.tcl` ergänzt. `test_silbentrennung_der_hilfe` auf Wörter umgestellt, die
  am alten `table_index` mit den neuen Mustern scheitern (Gegenprobe rot).
- **b14** – **Silbentrennung der Hilfe eingeschaltet und repariert.** `$share/hyphen` fehlte im AppImage
  (`build-appimage.sh` kopierte die Muster nicht), die Hilfe stand im Blocksatz ohne Trennung. Dazu ein Fehler in
  `HyphenationTree::table_index`: bei Kleinbuchstaben fehlte der Versatz der Kinder unter 64 (der Punkt als
  Wortgrenze), die Suche landete im Teilbaum eines anderen Buchstabens – „ge-s-etzt“, „Sch-lüs-sel“; das Wörterbuch
  verdeckte es für einzelne Wörter. Gegen eine Python-Nachbildung des Liang-Algorithmus nachgeprüft. Außerdem wuchs
  die Sprungtabelle je Kind um zwei Einträge. Deutsch trennt jetzt nach neuer Rechtschreibung (`de-1996.dat` wird
  `de.dat`), die Muster der entfernten Sprachen sind weg. Neu: `test_silbentrennung_der_hilfe` (Lage 3),
  `test_die_trennmuster_stimmen_ueberein`.
- **b13** – **Nalimov-Endspieltabellen entfernt (toter Code).** `db::Probe` wurde nirgends angelegt; beim Start lief nur
  `Probe::initialize()`, `setup`, `findScore` und `findBest` hatten keinen Aufrufer. Entfernt sind `src/db/egtb/`
  (`tbindex.cpp`, `tbdecode.c/.h` von Eugene Nalimov und Andrew Kadatch) und `db_probe.cpp/.h/.ipp`, zusammen rund
  8300 Zeilen; das Programm wird gut 490 KB kleiner. Endspieltabellen der Engines (Syzygy über deren eigene
  Optionen) sind davon nicht berührt, ebenso die Anzeige der Tablebase-Treffer in der Analyse. Gefunden beim
  Durchsehen der Fremdquellen (TODO-Liste Abschnitt 4).
- **b12** – **Aufräumen (TODO-Liste Abschnitt 3).** Die Windows- und macOS-Zweige in `tk_base.cpp`, `tk_busy.cpp`,
  `tk_window_manager.cpp` und `tk_selection.cpp` sind entfernt (darunter mehrere `# error "not yet implemented"` und
  die Windows-Zwischenablage), die X11-Zweige unverändert übernommen. Entfernt sind außerdem `db::Tablebase` samt
  Online-Abfrage bei shredderchess.com (Audit H4: nie aufgerufen), `util::Http` und `tcl::Http` – alle drei ohne
  einen einzigen Aufrufer. `theme.tcl::currentTheme` nutzt jetzt `ttk::style theme use`; unter Tk 9 für alle fünf
  Themes gleich `$::ttk::currentTheme`, nachgemessen. Nur Kommentare: der BETA-Block in `configure` (`feature(sse2)`
  steuert nur das ausdrückliche `-msse2`, unter x86_64 setzt gcc `__SSE2__` ohnehin) und die Begründung von
  `BROKEN_LINKER_HACK` in `tkscidc.cpp` – der Schalter ist auf jedem System nötig, weil die Reihenfolge der
  `__attribute__((constructor))`-Funktionen über Übersetzungseinheiten hinweg nicht festgelegt ist.
- **b11** – **Eröffnungsnamen mit Zeichen jenseits von Latin-1 brachen die Übersetzung ab; ECO- und NAG-Dateien
  UTF-8.** `::mc::translateEco` schickte jedes Ergebnis durch `encoding convertfrom $encoding` (`Encode`), als wären
  es noch Bytes, und `browser.tcl` tat es mit der fertigen Eröffnungszeile ein zweites Mal. Für Latin-1 wirkungslos –
  aber die ECO-Tabelle führt „Gligorić-Taimanov System“, „Opočenský-Donegan Line“, „Benkő's Opening“ und
  „Romanishin–Psakhis Variation“, und dafür warf Tcl 9 in beiden Sprachen „expected code point values below 0xff“
  (am alten Stand nachgemessen). Betroffen waren Zugbaum, Partiebrowser, Spieler-Steckbrief und ECO-Tabelle. Beide
  Umwandlungen sind entfernt; `tcl/lang/eco/deutsch.tcl` und `tcl/lang/nag/deutsch.tcl` sind jetzt UTF-8 und werden
  unabhängig von der Kodierung der Sprachdatei so gelesen (TODO-Liste Abschnitt 2, „XXX we should convert the files in
  tcl/lang/eco to UTF-8“). `build-appimage.sh` gleicht `lang/eco` und `lang/nag` jetzt ab – `eco/proof.tcl` wich in
  AppDir noch ab. Neu: `test_eco_und_nag_texte_mit_umlauten` (Lage 3), `test_eco_und_nag_sind_utf8`,
  `test_eco_und_nag_stimmen_ueberein`.
- **b10** – **Zugbaum: Erfolgszahl für Schnellschach, „Rating“ und ECF; USCF in eigener Skala.** `TreeInfo::performance`
  lieferte für ECF, IPS, Rapid und „Rating“ −1 („don't know how to calculate“, TODO-Liste Abschnitt 2), und USCF kam
  als Elo-Zahl neben der USCF-Durchschnittswertung heraus. Jetzt: Rapid und „Rating“ (CCRL) über die Elo-Formel,
  USCF und ECF über die vorhandenen Umrechnungen nach Elo und zurück in die eigene Skala; IPS bleibt ohne Zahl (keine
  Umrechnung bekannt). Gemessen mit zwölf Partien zu 75 % gegen gleich starke Gegner: Elo/Rapid/Rating/DWZ 2193,
  USCF 2224, ECF 218 (bei 180). Neu `TestBaumLeistung` (Lage 3; Gegenprobe am alten Stand: vier rot). Dabei gelernt:
  `::scidc::tree::finish` ohne `-sort` antwortet mit einem Fehler, und `fetch` liefert dann den Baum, den die
  Anwendung nach ihrer eigenen Wertungsart rechnet – ein erster Testentwurf maß deshalb Elo statt der gewünschten Art.
  Hilfe: „Das Zugbaum-Fenster“ (de/en) beschreibt die Erfolgszahl.
- **b9** – **Hineinziehen aus dem Dateimanager: Dateien mit Leerzeichen oder Umlaut im Namen.** Dateimanager schicken
  `text/uri-list` prozentkodiert (`file:///…/Meine%20Partien/Gr%C3%B6%C3%9Fte%20Siege.pgn`); weder das mitgelieferte
  tkdnd noch `::fsbox::parseUriList` dekodierten das, die Datei galt als nicht vorhanden. Der Kommentar dort fragte
  nur, ob Kommentarzeilen (RFC 2483, `#`) verworfen werden sollen (TODO-Liste Abschnitt 1) – das wurden sie nicht,
  sie kamen als Dateiname an. Jetzt dekodiert `parseUriList` `file:`- und `trash:`-URIs über
  `::scidc::misc::url unescape` und überspringt Kommentarzeilen. Betrifft Datenbankumschalter und Dateiauswahl.
  Neu `TestUriListe` (Lage 3; Gegenprobe am alten Stand: drei rot). Nachgesehen und gestrichen, weil die Umgehung
  wirkt oder nur erklärt wird: Busy-Fenster (Windows-Zweig), `raiseWindow` (vom Fenstermanager abhängig), Maxima-
  Zusicherung im TWM, JPEG-Hochrechnen, Backtrace, `<<Redo>>`-Ersatz, `tcombobox`, abgeschaltetes Menü der Partieleiste,
  Handzeiger im Partietext, Fehlerweg im TWM, Tooltip-Bindungen und weitere Tk-Umgehungen. „Was ist neu?“ (de/en).
- **b8** – **PNG-Bilder über den Leser von Tk 9; TkPNG entfernt.** `src/tk/tk_png.cpp` war TkPNG von 2006 (Muonics),
  aus dem Tks eigener PNG-Leser hervorging, und meldete sich als Format `png` an – damit verdeckte es den gepflegten
  Leser von Tk. Die drei offenen TODOs dort (Fehlerangabe, Reihenfolge der Chunks, Daten nach `IEND`) betrafen einen
  Leser fremder Dateien (TODO-Liste Abschnitt 1). Gemessen an allen 643 mitgelieferten PNGs: die 641 lesbaren Pixel für
  Pixel samt Alpha gleich, Tks Leser 0,31 s statt 0,49 s. Die übrigen zwei waren **GIF mit der Endung .png**
  (`help/images/gameflag-Tactics.png`, `termination_reason_RulesInfraction.png`; ohne Formatangabe erkennt Tk sie am
  Inhalt) – in echte PNGs umgewandelt, pixelgleich. Entfernt: Datei, `png_init`, Makefile-Eintrag und
  `package require tkpng` in acht Tcl-Dateien (sie wären sonst auf das nicht vorhandene `Img` zurückgefallen). Neu
  `TestPngBilder` (Lage 3): jedes mitgelieferte PNG lädt ausdrücklich als PNG, `tkpng` ist nicht da; Gegenprobe mit dem
  alten GIF rot. Nachgesehen und als erklärend gestrichen: Vorfilter `db_signature.cpp:91`, `Database::rename`
  (Clipbase), K.-o.-Prüfung der Kreuztabelle, `SetUp`-Tag, die Scid-Reparaturen in `si3_decoder`/`si3_codec`,
  Ländercodes, Rochade in Vorgabepartien.
- **b7** – **Engine-Analyse in Crazyhouse/Bughouse: Einsetzzüge lesen und schreiben.** Fairy-Stockfish meldet beide
  Varianten über `UCI_Variant`, Scidc nahm das an – aber `Board::parseLAN` kannte keinen Einsetzzug („should be used
  only for normal chess“), und die UCI-Anbindung sicherte das an drei Stellen nur mit `M_ASSERT` ab („because
  parseLAN() is not working“, TODO-Liste Abschnitt 1). In die andere Richtung schrieb `Move::printCAN` für UCI und
  WinBoard „e4p“ statt „P@e4“. Jetzt liest `parseLAN` „N@e4“ über `preparePieceDrop` (prüft Hand und Feld), `isLan`
  lässt „P@“ durch, `printCAN` schreibt außerhalb von `protocol::Scidb` „N@e4“ (die interne Schreibweise bleibt);
  die drei Zusicherungen sind entfernt. An Fairy-Stockfish nachgeprüft: „N@e4“ und die Hand in BPGN-Form „…/Nn“ werden
  angenommen. Neuer Lage-2-Fall `Board.uci_piece_drop_is_read_and_written` (Gegenprobe am alten Stand: vier rot).
  „Was ist neu?“ (de/en).
- **b6** – **Hilfe: Engine-Bewertungen in CQL als nicht umgesetzt gekennzeichnet.** `:evaluation`, `:moveevaluation`,
  `:endgameevaluation` und `:endgameevaluation*` werden abgewiesen (`Keyword_Not_Implemented`, gemessen), weil die
  Suche weder an eine Engine (`cql::Engine::hookCreator` wird nirgends aufgerufen) noch an lokale Endspieldatenbanken
  angebunden ist – die Hilfe beschrieb sie, als gingen sie. Jetzt ein Hinweis in der Einleitung des Abschnitts und unter
  jeder der vier Überschriften; `:exchangeevaluation`/`:maxswapevaluation` rechnet Scidc selbst und sind ausdrücklich
  als verfügbar genannt. CQL-Positionsliste (de/en, .txt/.html). Der halb fertige Adapter `app_cql_engine.cpp` bleibt.
- **b5** – **CQL: `:following` entfernt.** Das Schlüsselwort stand seit dem Ursprungsstand in der Parser-Tabelle,
  ohne dass Hilfe oder Quelltext festhielten, was es tun soll; seit 26.12.12 wurde es mit `Keyword_Not_Implemented`
  abgewiesen. Jetzt ist es unbekannt (`Invalid_Keyword`). Als Beispiel für „nicht umgesetzt“ dient in Lage 3 nun
  `:preceding`; aus `OHNE_ABSCHNITT` (`test_hilfe.py`) fallen dazu `match:language` und `position:endmost`, die seit
  b2 einen Abschnitt haben. Keine Hilfeseite betroffen – `:following` war nie beschrieben.
- **b4** – **CQL: Folgen über den schnellen Lesepfad; Rest von Abschnitt 3 nachgemessen.** Folgen schlossen den
  schnellen Leser der Hauptlinie aus (`fitsMainlineReader`) und luden jede Partie als `Game`: 4000 Partien
  2,70 s gegen 0,52 s ohne Folge. Gemessen lag die Zeit im Laden, nicht im Kopieren der Bretter (ein wiederverwendeter
  Vektor änderte nichts: 2,69 s). Jetzt legt `matchMainlineCql` die Einträge selbst an, ausgewertet wird für beide
  Pfade in `matchGameLine`: 0,62 s. Tagging braucht weiter den vollen Pfad. Neuer Lage-3-Fall
  `TestCqlFolgeSchnellerPfad` vergleicht beide Pfade (ein Zusatz-Tag erzwingt den vollen); Gegenprobe ohne Zug im
  schnellen Pfad zwei Fälle rot. Nachgemessen, ohne Änderung: Zustandsschlüssel in Gliedern zählen seit 26.12.15 je
  Stellung einmal und in Reihenfolge (zwei Fälle dazu); Tagging mit zwei Tags 4,3 s gegen 2,9 s mit einem – die
  Bindungen sind billig, die Zeit liegt im Laden; Strahlen und Angriffe sehen `~` (Fälle in
  `TestCqlReserveUndAngefuegt`). „Was ist neu?“ (de/en).
- **b3** – **CQL: `:sumrange` über Listengrenzen** (TODO-Liste Abschnitt 3). Akkumulatoren gelten für die ganze
  Abfrage, werden aber je Stellung geleert; stand die Liste mit `:sumrange` vor der füllenden Nachbarliste, sah sie
  den Akkumulator immer leer. Jetzt wertet `Match::match` Listen mit `:sumrange` (`Position::usesSumRange`, rekursiv
  samt `:and`/`:or`/`:xor`/`:cond`-Teillisten) nach den übrigen aus, und `:and`/`:or`/`:xor` ordnen ihre Teillisten
  beim Einlesen ebenso (`orderForSumRange`; `:cond` nicht, dort trägt die Reihenfolge Bedeutung). Neuer Lage-3-Fall
  `TestCqlSumRangeReihenfolge`; Gegenprobe vier Fälle rot. Beim Messen nachgeprüft: `Pa2 :shift` zählt einen Bauern
  am Rand mehrfach – das ist die dokumentierte Randregel der Verschiebungen, kein Fehler. Hilfe: CQL-Positionsliste,
  „Was ist neu?“ (de/en).
- **b2** – **CQL: `:endmost` und `:language`** (TODO-Liste Abschnitt 3; bisher `Keyword_Not_Implemented`).
  `:endmost` trifft die letzte Stellung einer Linie: das Partieende wie `:terminal` und – mit `:variations` – das Ende
  jeder Variante (neues `flags::IsLineEnd`, gesetzt in `walkLine`). `:language <codes>` ist `:hascomments` mit
  Pflichtliste; der Index unterscheidet nur Englisch und „andere“, Sprachen kommen im PGN als ` <de> ` herein. Fälle in
  `TestCqlVarianten`, neuer Fall `TestCqlSprache`; Gegenprobe ohne `IsLineEnd` drei Fälle rot. Hilfe:
  CQL-Positions- und Match-Liste (beide Register), „Was ist neu?“ (de/en). `:following` bleibt abgewiesen – weder Hilfe
  noch Quelltext sagen, was es tun soll.
- **b1** – **CQL: `:attackcount` mit leeren Feldern und Rückhand, `added`** (TODO-Liste Abschnitt 3). `AttackCount`
  zählte nur Angriffe auf gegnerische Figuren und prüfte für das Ziel nur Brettfiguren: `[Kk] . 0` und
  `[Nn][+] . 0` aus der Hilfe trafen in jeder Partie. Jetzt gehören leere Felder der zweiten Angabe zum Ziel, und
  eine Figur in der Rückhand greift jedes leere Feld an, auf das sie eingesetzt werden darf (Bauern nicht auf
  Reihe 1/8; je Figurenart einmal) – `Designator::holdingTypes`/`hasHolding`. `:hasspecialmarker added` traf nie
  (`GameInfo` weiß nichts davon); der Treiber reicht `Database::isAdded` je Partie an `SpecialGameMarkers` durch.
  Neuer Lage-3-Fall `TestCqlReserveUndAngefuegt`; Gegenprobe am alten Stand acht Fälle rot, ohne Reihensperre der
  Bauern einer. Hilfe: CQL-Positionsliste, Tippfehler „addedd“ in der Match-Liste (en), „Was ist neu?“ (de/en).

## 26.12.19

- **b18** – **CQL: Suche in Varianten** (TODO-Liste Abschnitt 3). `:variations` und `:variationsonly` wurden bis b17
  abgewiesen (bis b13 setzten sie ein Feld, das niemand las). Jetzt läuft der Treiber (`app_view.cpp`, `walkLine`) durch
  Hauptlinie und alle Varianten, Tiefe zuerst, mit eigener Brett- und Markenkopie je Linie; `Game::startNode()` gibt
  den Zugbaum lesend frei. Jede äußere Stellungsliste entscheidet in `Match::match` selbst: ohne Schlüssel sieht sie
  keine Variantenstellung, mit `:variationsonly` keine der Hauptlinie. Die Ausgangsstellung einer Variante wird mit
  deren erstem Zug als Variantenstellung ausgewertet – sonst sähe keine Zugbedingung den ersten Variantenzug.
  `:terminal` bleibt das Ende der Partie. Mit `:sequence` zusammen abgewiesen (`Match::parse`), der schnelle
  Lesepfad wird umgangen. Damit ist auch `:insidevariation` erreichbar. Neuer Lage-3-Fall `TestCqlVarianten`
  (24 Abfragen, drei Partien, Tagging durch Varianten); zwei Gegenproben: ohne die Prüfung je Liste fünf Fälle rot,
  ohne die Ausgangsstellung der erste Variantenzug. Hilfe: CQL-Positionsliste und „Was ist neu?“ (de/en). Dazu die
  `TODO`-Marke beim Farbverlauf-Griff (`board-piece.tcl`) als Erklärung – die Näherung bleibt, entschieden 19.12.2026.
- **b17** – **Partietext folgt dem Zug ohne Springen** (TODO-Liste Abschnitt 2, `app-pgn.tcl`). `See` rechnete die
  Vorausschau in logischen Zeilen und Zeichen (`CharLimit` 250); der Text bricht aber wortweise um, ein kommentierter
  Absatz ist eine einzige logische Zeile. Gemessen an einer Partie mit 85 Halbzügen: der Zug lief beim Vorwärtsschalten
  bis in die letzte sichtbare Zeile (y = 441 bei 458 px), nahm 29 verschiedene Höhen ein, gescrollt wurde um 1 bis 8
  Zeilen. Jetzt in Anzeigezeilen: bis zu drei Zeilen Luft unter bzw. über dem Zug (höchstens ein Viertel des Fensters),
  gescrollt wird nur so weit wie nötig, nach einem Sprung steht der Zug im oberen Drittel. `adjustLinePosition` entfällt
  auf diesem Weg – seine Schätzung aus Anteilen ließ den Zug in kleinen Fenstern pixelweise wandern. Gemessen vorwärts,
  rückwärts, mit Sprüngen und in einem halb so hohen Fenster; neuer Lage-3-Fall `TestPartietextScrollen`. Hilfe:
  „Partietext-Fenster“ und „Was ist neu?“ (de/en). Der zweite Punkt aus Abschnitt 2 (Farbverlauf-Griff) ist vermessen,
  aber offen: der SVG-Renderer nimmt aus `x1…y2` nur den Winkel, die Stop-Versätze bilden die Griffe nur auf der
  Diagonale genau nach; eine genaue Formel verschöbe fünf mitgelieferte Verläufe um bis zu 8,6 Prozentpunkte.
- **b16** – **Bau: Abhängigkeiten aus dem Compiler, `make -j` bindet zuverlässig** (TODO-Liste Abschnitt 5). Die zwölf
  eigenen Makefiles (`src/`, `app`, `db`, `mstl`, `sys`, `tcl`, `tk`, `tk/jpeg`, `tk/svg`, `util`, `util/libTeXt`,
  `util/universalchardet`) erzeugen ihre Abhängigkeiten jetzt mit `-MMD -MP`; die makedepend-Listen (rund 18 900 Zeilen)
  sind entfernt. Sie waren veraltet: nach `touch src/mstl/m_vector.ipp` blieben `u_sevenzip.o`, `cql_designator.o`,
  `cql_pawn_count.o` und `cql_transform.o` liegen – jetzt werden genau die 131 Einheiten neu übersetzt, deren `.d` den
  Kopf nennt. Fremdcode (Tk-Text, TreeCtrl, Tkhtml, agg, zlib, expat, libhyphenate …) behält seine Listen. Zweitens
  baut `all` die Bibliotheken jetzt in einem eigenen Aufruf vor dem Binden (wie `check`): standen `recursive` und die
  Programme gleichrangig in den Voraussetzungen, band `make -j8` gegen die alte `libdb.a` und meldete Erfolg –
  am alten Stand zweimal hintereinander nachgemessen. Ein Neubau mit `make -j8` braucht 24 s statt 87 s seriell.
  Neu in Lage 1: `TestBauregeln` (`test_quellen.py`). Nach dem Wechsel einmal aus leerem Objektbestand bauen.
  Dabei fand `make -C src check-ubsan` einen Verstoß aus b11: ein verschobener `mstl::byte_buf` hat `m_data == 0`, und
  `clear()`, Kopierkonstruktor, Kopierzuweisung, `copy()` und der Konstruktor mit Daten gaben diesen Nullzeiger an
  `memset`/`memcpy` (auch bei Länge 0 undefiniert). Alle fünf Stellen abgesichert; `t_mstl_move.cpp` deckt sie ab –
  Gegenprobe ohne Fix: sechs Meldungen an den fünf Stellen.
- **b15** – **TODO-Liste Abschnitte 3 und 5: vier Punkte nachgemessen, keiner war noch offen.** Tags zusammen mit
  `:relation` weist der Leser seit 26.12.15 ab (`Tag_With_Relation`). Die Designatoren in
  `:missingpiececount`/`:newpiececount` werden in transformierten Kopien zwar mitgedreht eingelesen, ausgewertet
  wird aber nur die Relation der ursprünglichen Liste (`Position::match`) – fünf neue Fälle in
  `TestCqlTransformRest` halten das fest. Rest von H3 des Audits: ungültiges UTF-8 in PGN-Namen erreicht die
  `validate`-Vorbedingung der Namensbasis nicht (gemessen: sci/si4/si5 × utf-8/iso8859-1/automatisch, Import und
  Wiederöffnen), neuer Fall `TestPgnUngueltigesUtf8`. Die Paket-12-Kandidaten sind beantwortet bzw. ohne Marke,
  `TestSymbolverweise` prüft alle relativen Variablennamen. `tk::mainWindow()` beim Beenden: keine Meldung,
  Rückgabewert 0. Nur Prüfreihe, keine Änderung am Programm.

- **b14** – **Darstellung nach der TODO-Liste; SVG-Rechtecke mit runden Ecken.** Der SVG-Leser (`svg_parser.cpp`) kannte
  `rx`/`ry` bei `<rect>` nicht, meldete „not implemented“ auf stderr und zeichnete eckig; jetzt nach SVG 1.1 (fehlt
  einer, gilt der andere; begrenzt auf halbe Breite/Höhe; Ecken als kubische Bézierkurven wie bei der Ellipse –
  `<rect rx="10">` und `<circle r="10">` ergeben Pixel für Pixel dasselbe Bild). Damit hat die farbige
  Feldmarkierung (`board-stuff.tcl`) die abgerundeten Ecken, die der Autor vorgesehen hatte. Partienliste:
  `F_ShuffleChessPos`/`T_ShuffleChessPos` waren verwaist (keine solche Spalte); die Länderspalten bleiben bewusst
  Textzeichen (folgen der Schriftfarbe im Nachtmodus), die auskommentierten Bilder sind entfernt. Befund statt Marke:
  Einzugsbild in `setup-board.tcl`, Mindestbreite im Systemreiter (`info.tcl`, gemessen: erst bei 609 px bricht eine
  Zeile um), Rochade ohne Bewegung (`board-stuff.tcl`). Lage 3: `TestSvgRundeEcken`, 4 Fälle, am alten Stand 3 rot.
  Hilfe: „Was ist neu“.

- **b13** – **Aufräumen nach der neuen TODO-Liste.** `sys_fam.cpp` hat nur noch inotify und den leeren Rückfall
  (999 → 545 Zeilen): entfernt sind die Zweige für Windows und macOS (beide nur `#error`), für libfam (Erkennung in
  `configure` auskommentiert, unerreichbar) und der abgeschaltete dnotify-Zweig. `sys_dl.cpp`/`.h` entfernt – niemand
  rief `sys::dl` auf; die Attrappen für Tcls interne `TclLoadFile`/`TclpFindSymbol` gelangten nur deshalb nicht ins
  Binary. `fsbox.tcl`: Vorgaben für den Einzelbetrieb ohne Plattformweiche und ohne `XXX` (im Programm ersetzt
  `end.tcl` beide). Ein auskommentierter Zweig in `u_block_file.cpp` und eine Zeile in `browser.tcl` entfallen.
  **CQL: `:variations`/`:variationsonly` melden „nicht umgesetzt“** – beide setzten ein Feld, das niemand las;
  `:variationsonly` suchte damit trotzdem in der Hauptvariante. **`make -C src bump-version` funktioniert wieder**: die
  Regel ruft `tools/bump-version.py`, das nur die drei Dateien ändert, kein Tag setzt und bei neuem Tag auf `b1`
  zurücksetzt (b13 ist damit erzeugt). Lage 1: `TestBumpSkript`; Lage 3: zwei Absagen in `TestCqlNachgetragen`, am
  alten Stand beide rot. Hilfe: „CQL-Position-List“ (`:variations`), „Was ist neu“.

- **b12** – **Erledigte Vermerke aus dem Quelltext entfernt.** Die Marke `XXX` in `cql_designator.cpp` stand in den
  alten Transformationsfunktionen des Designators (`flip*`, `shift*`, `flipcolor`, `transform`, samt neun
  Hilfsfunktionen), die seit 26.12.12-b5 niemand mehr aufruft – die Transformationen liegen in `cql_transform`;
  sie sind entfernt. Ebenso die verwaiste `cql_match_relation.ipp` (ihre `.cpp`/`.h` fielen in 26.12.15-b4).
  `t_ring.cpp` benutzt wieder die Verschiebe-Zuweisung (seit 26.12.12-b6 wirksam), `t_guess_eval.cpp` verweist
  nicht mehr auf eine längst ersetzte Marke. Lage 2 und 3 grün, 31 Abfragen auf SCI wie vorher. Die TODO-Liste
  (außerhalb des Repositorys) ist aus den verbliebenen Marken und Befunden neu angelegt. Hilfe: nicht betroffen.

- **b11** – **mstl: Verschiebe-Operationen der übrigen Container.** In 26.12.12 waren `vector`, `stack`, `memblock`
  und `hash` berichtigt worden, die anderen Container blieben ungeprüft. `string`, `bitset`, `byte_buf` und
  `chunk_vector` ließen die Quelle mit ihrer alten Länge zurück, während der Speicher gewandert war: `string::clear()`
  schrieb danach auf einen Nullzeiger, `byte_buf::clear()` ebenso. Die Zuweisung gab der Quelle bei `string` und
  `bitset` den Speicher des Ziels mit fremder Länge; bei `bitset` mit unterschiedlicher Komprimierung zudem die
  falsche Freigabeform. `chunk_vector` und `pvector` verloren bei der Zuweisung die Blöcke bzw. Objekte des Ziels.
  `list`, `ring` und `pvector` hatten ihren Verschiebe-Konstruktor nur erklärt. `list::swap()` tauschte nur die
  Wächterzeiger, ohne die Nachbarn umzuhängen, und übersetzte nicht, ebenso `ring::swap()`, `ring::back()` und
  `pvector::swap()`. `ring::size()` lag um eins daneben (leer: −1), die Kopierzuweisung von `ring` setzte `m_last`
  aus `m_last` statt aus `m_list`. Jetzt wird überall mit einem leeren Zwischenwert getauscht; die Quelle bleibt
  leer und gültig. Im Programm war keine Wirkung messbar: `ring` und `pvector` benutzt derzeit niemand, und der
  `list`-Konstruktor wird in CQL nur übersetzt und durch Kopierauslassung nie aufgerufen. Lage 2: `t_mstl_move.cpp`,
  9 Fälle; am alten Stand 2 Abstürze, 3 Fälle rot, der Rest nicht übersetzbar. 31 Abfragen auf SCI, SI4 und SI5
  wie vorher. Hilfe: nicht betroffen (keine sichtbare Änderung).

- **b10** – **Scid-Formate verloren vier Tags beim Speichern.** Der si3-Encoder führte `WhiteCountry`, `BlackCountry`,
  `Annotator` und `EventDate` in seiner Ausschlussliste (`m_ignore`); seine Schlüssel 241–243/245, die auch Scid
  benutzt und der Decoder liest, waren unerreichbar. Ein Umlauf PGN → si4 → PGN verlor die vier Tags (eine
  `EventDate` bis drei Jahre vom Datum stand im si3/si4-Index und blieb). Der si5-Index führt **keine** `EventDate`:
  dort ging jede verloren – der Encoder schreibt sie bei si5 jetzt immer (`eventDateInIndex`), `tagFilter` führt sie
  dort nicht mehr als Indexangabe. Die Schlüssel folgen nun wie bei SCI der Tag-Auswahl des Exports; der
  Exportdialog bietet die vier für Scid an (Vorgabe an, damit gespeicherte Auswahlen sie nicht abschalten). Damit
  findet `:country` in neu geschriebenen Scid-Datenbanken (b8 nahm den Verband noch als verloren an). Lage 3:
  `TestScidTagUmlauf`, `TestCqlSpielerangabenScid` erweitert; am Vorstand 13 Fälle rot. 31 Abfragen auf SI4 wie
  vorher. Hilfe: „CQL-Match-List“ (Spielersuche) berichtigt, „Was ist neu“.

- **b9** – **Abgeschaltete Engine-Blöcke entfernt, Plattform-Marken.** `app_uci_engine.cpp`: das `#if 0`-`pause()`/
  `resume()` über „stop“/„go infinite“ (galt nur im Analysemodus) – pausiert wird weiter über `app::Engine::pause`, das
  den Engine-Prozess anhält. `app_winboard_engine.cpp`: ein `#if 0`-Block schickte einer WinBoard-Engine UCI-Syntax
  (`setoption name Ponder …`); Ponder setzt `sendPondering`. Beide Blöcke waren nicht übersetzt, kein Verhalten
  geändert. Marken in Windows-/macOS-Zweigen durch den Befund ersetzt: `fileselectionbox.tcl`, `trash.tcl` (zweimal),
  `fsbox.tcl`. Keine Hilfeseite betroffen.

- **b8** – **CQL-Suche: Titel und Wertungen außer Elo in Scid-Datenbanken.** Die neun Marken „depends on database
  format“ in `cql_match.cpp` waren ein echter Fehler: der Index von si3/si4/si5 führt Titel, Verband und Wertungen außer
  Elo nicht, nach dem Wiederöffnen fanden `:title`, `:whitetitle`, `:blacktitle`, `:rating`/`:whiterating`/
  `:blackrating` (außer Elo), `:averagerating` und `:ratingdifference` nichts – direkt nach dem Import (Angaben noch im
  Speicher) und in SCI dagegen schon. Neu `Section_PlayerData`; in Scid-Formaten lädt der Treiber dann die Tags der
  Partie (voller Pfad), und `strictRating`/`playerTitle`/`playerFederation` (`cql_match_info.cpp`) fallen auf sie
  zurück. Der Verband bleibt in Scid-Formaten unauffindbar: der si3-Encoder schreibt `WhiteCountry`/`BlackCountry`
  nicht (`m_ignore`); `:goodgame` verlangt zudem den Zeitmodus, den der Scid-Index nicht führt. Lage 3:
  `TestCqlSpielerangabenScid` (si4/si5 nach dem Wiederöffnen, am Vorstand 10 von 16 Fällen rot). 31 Abfragen auf SCI
  und SI4 wie vorher. Hilfe: Absatz in „CQL-Match-List“ (Spielersuche), „Was ist neu“.

- **b7** – **Marken entschiedener Punkte durch den Befund ersetzt** (nur Kommentare, kein Verhalten geändert).
  SCI-Format eingefroren: 32-Bit-Partienzähler (`sci_codec.cpp`), NAGs im Datenbereich (`sci_v93_decoder.cpp`),
  Schach-Bits der Signatur (`db_signature.h`), Sprachkennung je Kommentar (`sci_decoder.cpp`, zweimal). Gemessen in b3:
  SSE in der Statistik (`db_statistic.cpp`), ECO-Zeilensuche (`si3_stored_line.cpp`). Nur Linux: Bitfelder der
  Namensbasis (`db_namebase_entry.h`, dreimal, nur Vergleichsschlüssel im Speicher), `dropdownbutton.tcl`,
  `memAvail` für Windows/macOS (`sys_info.cpp`, zweimal). Keine Hilfeseite betroffen.

- **b6** – **CQL-Suche: fortsetzbarer Zeilen-Decoder statt zwei Stufen.** Neu `db::LineCursor`
  (`DatabaseCodec::openLine`/`doOpenLine`, `Database::openMainline`): der Datensatz wird einmal geholt, danach liefert
  `next()` je vier Halbzüge nach, bis die Abfrage entschieden ist. Umgesetzt für SCI (damit auch PGN) und si3/si4/si5
  (`Decoder::beginLine`/`nextLine`, der SCI-Decoder merkt sich den Rest seines ersten Laufs in `m_lineRun`); die alten
  SCI-Fassungen v91–v93 und `end-N` lesen weiter die ganze Linie. Die zwei Stufen samt Zählern aus b5 sind entfallen.
  Der Cursor zeigt in den Puffer des Lesers der Datenbank und wird vor der nächsten Partie geschlossen. 578 262 Partien
  (SCI): `:movefrom K` 62,5 → 26,5 s, `Qd1` 8,6 → 6,3 s, `:mate` 117,9 → 118,3 s. 31 Abfragen auf SCI, SI4 und SI5 wie
  vorher; Lage 3 auch unter vorgeladenem ASan ohne Meldung. `TestCqlStufen` prüft jetzt die Teilgrenze (gegengeprobt:
  hört der Leser nach dem ersten Teil auf, 8 von 8 Fällen rot). Hilfe: „Was ist neu“.

- **b5** – **CQL-Suche: Hauptlinie in zwei Stufen lesen.** Gemessen war: fast die ganze Zeit des schnellen Pfads geht
  ins Dekodieren der Hauptlinie, nicht ins Lesen des Satzes (20 000 Partien, `Qd1` mit 2 Halbzügen 0,14 s, mit der
  ganzen Linie 2,0 s). `MainlineReader` dekodiert jetzt zuerst 8 Halbzüge (`FirstStage`) und liest die Linie erst ganz,
  wenn die Abfrage dann nicht entschieden ist; die ersten Züge sind dieselben, das Brett läuft weiter. Weil jede spät
  entschiedene Partie die ersten Halbzüge doppelt dekodiert (gemessen: `:mate` 117 → 127 s an 578 262 Partien), zählt
  der Leser, wo entschieden wurde, und lässt die Stufe weg, wenn weniger als etwa jede neunte Partie früh entscheidet
  (`useFirstStage`). `end-N` liest wie bisher gleich ganz. Scheitert die zweite Stufe, wird der Zustand der Abfrage
  über `doMatch` zurückgesetzt, dann übernimmt der volle Pfad. 578 262 Partien (SCI): `Qd1` 58,8 → 8,6 s, `:mate`
  117,1 → 117,9 s, `:movefrom K` 62,8 → 62,5 s. 31 Abfragen auf SCI, SI4 und SI5 wie vorher. Lage 3: `TestCqlStufen`
  (Partien mit genau 8 und 9 Halbzügen; mit der gekappten Linie als ganzer 8 von 8 Fällen rot). Hilfe: „Was ist neu“.

- **b4** – **CQL-Suche: Scid-Formate auf dem schnellen Lesepfad; Export Dreischach → Scid repariert.** Die Scid-Formate
  gingen in b3 noch den vollen Pfad, weil Dreischach dort nur im Tag `Variant` steht. Der si3-Zeilen-Decoder liest die
  Tags jetzt beim Überspringen mit (`skipTagsCheckVariant`), der Codec meldet die Variante (`DatabaseCodec::
  lineVariant`), und `Database::loadMainline` gibt sie zurück wie `loadGame` – auch die Antichess-Art nach dem Index.
  Die Suche zieht das Brett mit dieser Variante (vorher in b3 bei Antichess mit der Datenbankvariante). si4, 20 000
  Lichess-Partien: `Qd1` 13,4 → 2,3 s, `:mate` 15,5 → 4,3 s; si5 ebenso. Gegenprobe: 31 Abfragen auf si4 und si5,
  alter und neuer Bau gleich; ohne die Variantenmeldung trifft `:ischeck 2 2` in einer Dreischach-Partie nicht mehr.
  Beim Bauen des Prüffalls gefunden: **der Export einer Dreischach-Datenbank nach SI4/SI5**, den der Dialog anbietet,
  endete in einer Zusicherung – `Database::exportGames`/`exportGame` fragten das Format der Quelle statt des Ziels;
  jetzt `variantsFit` (beide Richtungen). Lage 3: `TestDreischachNachScid` (am Vorstand rot: Export scheiterte).
  Keine Hilfeseite betroffen außer „Was ist neu“.

- **b3** – **CQL-Suche gut sechsmal schneller (SCI, PGN).** Messlauf mit der Lichess-Monatsdatei 2013-12 (578 262
  Partien, CC0): Öffnen samt Statistik 1,0 s, Import 107 s, eine Suche nur über Indexdaten 1,6 s – aber jede
  Stellungssuche kostete 0,63 ms je Partie, gleich welche Abfrage (`(position Qd1)`, trifft in der Ausgangsstellung,
  20 000 Partien 12,7 s). Die Zeit ging in das vollständige Laden jeder Partie als `Game` (Baum, Kommentare, Tags).
  Braucht eine Abfrage nur Stellungen und Züge der Hauptlinie, liest die Suche jetzt die Zugnummern wie die Zugliste
  (`Database::loadMainline`, neu; `MainlineReader`/`matchMainlineCql` in `app_view.cpp`) und spielt sie auf einem
  Brett nach – Rückzug, Farbe und Zulässigkeit wie im Decoder. 20 000 Partien: `Qd1` 12,7 → 2,0 s, `:movefrom K`
  12,9 → 2,2 s, `:mate` 14,9 → 4,1 s; volle Datei `Qd1` 59 s statt rund 365 s. Weiter über den vollen Pfad:
  Abfragen mit Tags, Kommentaren, ungültigen Zügen, Folgen, Tagging, `:isillegal`/`:isinvalid` (neu
  `Section_Legality`; die Markierung steht nur als NAG 0 in den vollen Partiedaten) und **alle Scid-Formate** –
  dort steht Dreischach nur im Tag `Variant`, das Brett zählte die Schachs sonst anders. Beim ersten Anlauf über den
  asynchronen Leser der Zugliste sah die Suche frisch importierte Partien nicht („read error“) und die Datenbank
  ließ sich danach nicht mehr schließen (Zusicherung `!m_stream || !m_isDirty`); jetzt nehmen die vier
  Zeilen-Decoder (`sci`, `v91`, `v92`, `si3`) ohne eigenen Leser den der Datenbank. Gegenprobe: 31 Abfragen auf
  20 000 Partien, alter und neuer Bau gleich; Lage 3 komplett grün; neu `TestCqlSchnellerPfad` (Suchen, Schließen,
  neu Anlegen; Absicherung, am Vorstand grün). Keine Hilfeseite betroffen außer „Was ist neu“.

- **b2** – **Abmeldung: toter Zweig für Schreiben im Hintergrund entfernt.** `SmInteractRequest` (Sitzungsverwalter,
  X11) fragte nach dem Vordergrund noch `::scidc::app::writing -background yes` ab und benutzte dort `$parent`, das nur
  im anderen Zweig gesetzt wird. Erreicht wurde das nie: Schreiben im Hintergrund gibt es nicht, und die Brücke gab mit
  `-background` dieselbe Antwort wie ohne – war sie leer, endete der Zweig sofort. Zweig entfernt, ohne laufendes
  Schreiben stimmt die Anwendung der Abmeldung zu; die Brücke nimmt keine Option mehr an (`cmdWriting`, die
  TODO-Marke `tcl_application.cpp:478` entfällt). Keine Hilfeseite betroffen. Lage 3: `TestAbmeldung`, 2 Fälle,
  Gegenprobe 1 rot (der andere sichert das Verhalten ohne Schreiben ab).

- **b1** – **CQL: `:reset` mit Transformationen, Hilfeabschnitt eingeblendet.** `:reset` leerte den Zähler nur einmal je
  Stellung, und `:sumrange` sah die Summe über alle Transformationen – das Tripelbauern-Beispiel der Hilfe zählte damit
  alle Bauern einer Farbe und traf auch Doppelbauer plus dritten Bauern (3 statt 2 Partien). Jetzt zählt eine Liste mit
  `:reset` auf ihren eigenen Akkumulator je Schritt der **zuletzt genannten** Transformation getrennt (Linie bei
  `:shifthorizontal`, Reihe bei `:shiftvertical`, Feld bei den übrigen Verschiebungen, Symmetrie bei Spiegelungen,
  Farbe bei `:flipcolor`) und prüft `:sumrange` je Schritt; jede Kopie merkt sich dafür ihre Transformation
  (`Position::groupKey`, `accumulateGrouped`). Die Quelle (CQL 3.GX, hornid.com) ist nicht mehr erreichbar – die
  Festlegung folgt dem Beispiel und steht so in der Hilfe. Ohne Transformation bleibt `:reset` beim Leeren je Liste.
  Hilfe de/en: Abschnitt aus `EXCLUDE` geholt und neu beschrieben, in Gruppentabelle und Index (122 Einträge), als
  bessere Fassung `:pawncount triple >0`; die drei toten Verweise auf hornid.com sind jetzt Text. Lage 1:
  `position:reset` aus `OHNE_ABSCHNITT`. Lage 3: `TestCqlReset`, 9 Fälle, Gegenprobe 2 rot (Rest Absicherung).

## 26.12.17

- **b1** – **CQL: Hilfe für jedes Schlüsselwort, vier Fehler der Suche behoben.** 25 Wörter, die der Parser kennt,
  hatten keinen Abschnitt; jetzt beschrieben (de/en, mit Gruppentabellen und Index): `:fiftymoverule`,
  `:halfmoveclocklimit`, `:repetition`, `:nocastling`, `:nocontactcheck`, `:nodoublecheck`, `:noendgame`, `:nomate`,
  `:nomatingmaterial`, `:nostalemate`, `:piecedrop`, `:flipoffdiagonal`, `:whiterating`/`:blackrating` in
  Stellungslisten, `:preceding`; in der Suchliste `:hasmarkers`, `:hasspecialmarkers`, `:positionnumber`. Ohne
  Abschnitt bleiben benannt: `match:position` (eigene Seite), `:language`/`:endmost`/`:following` (nicht umgesetzt) und
  `:reset` (Abschnitt in `EXCLUDE`, sein Beispiel trifft auch einen Doppelbauern). Jedes Wort wurde vorher am
  Programm gemessen; dabei fielen auf und sind behoben: **(1)** eine Stellungsliste nur aus Wörtern, die
  `Section_Positions` nicht setzten (`:contactcheck`, aus der Suchliste übernommene wie `:whiterating`, `:result`),
  wurde nie ausgewertet und traf jede Partie – jetzt setzt `Match::addPosition` den Abschnitt für jede Liste;
  **(2)** `:matingmaterial`/`:nomatingmaterial` waren vertauscht; **(3)** `:gameisover` verlangte alle Endzustände
  zugleich und traf nie (jetzt eine eigene Prüfung, `m_state` bleibt unberührt); **(4)** `:piecedrop` las die
  Figur aus dem Schlagfeld statt aus `Move::dropped()` und traf nie. Dazu **Einfügen-Dialog**: `ConvertPastedText`
  wandelte die schon dekodierte Auswahl unter Tcl 9 erneut um und brach an jedem Umlaut ab („unexpected byte
  sequence“) – das war der zeitweise Lage-3-Fehler mit `'\xE4'`/`'\xFC'`, abhängig davon, was auf dem Bildschirm
  markiert war. Lage 1: `TestCqlSchluesselwoerter.test_jedes_wort_beschrieben` (am Vorstand 38 rot). Lage 3:
  `TestCqlNachgetragen`, `TestEinfuegenAuswahl` (am Vorstand 15 rot).

## 26.12.16

- **b5** – **Hilfe: keine toten Verweise mehr, nur Deutsch und Englisch.** Die Bändelisten in `ECO-Codes.txt`
  (gemeinsam für beide Sprachen, unverändert seit dem Scidb-Import) verwiesen auf `A11-A19`, `A22-A09` …, die
  Abschnitte heißen `A10-A19`, `A20-A29` – 45 tote Anker je Sprache, jetzt 0 in der ganzen Hilfe; die Ausnahme
  in `TestAnker` ist gestrichen (Gegenprobe 90 rot). `make_html.tcl` führt die Figurenbuchstaben nur noch für
  de/en (Erzeugnis für beide unverändert, nachgemessen), `tcl/help/README` ist statt der svn-Übersetzungsanleitung
  eine Pflegeanleitung für die zwei Sprachen. Neue Lage-1-Prüfung `TestNurDeutschUndEnglisch` (Verzeichnisse in
  `tcl/help` und AppDir, Generator). Festgelegt: die Hilfe wird bei jeder Änderung im selben Commit nachgezogen.
- **b4** – **Hilfe: englische Fassung vollständig englisch, Beschreibung an das Programm angeglichen.**
  `en/CQL-Position-List` trug gut 300 deutsche Zeilen in 18 Abschnitten (`:pawncount` fast ganz,
  `:pawncountdifference`, `:captureforced`, `:forced`, die `:is…`-Gruppe, `:takeslastpiece`, `:line*`,
  `:matchconsecutive`, die Wiederholungszähler, `:endgameevaluation`) und einen doppelten `:xor`-Abschnitt; dazu
  Reste in `CQL-Piece-Designators` (umgewandelte Figuren), `CQL-Match-List`, `CQL-Percentage-Specifiers` – alles
  übersetzt. Am Programm gemessen und **entfernt**, weil die Suche sie mit `Invalid_Keyword` ablehnt: `:error`
  (Fehlercodes für ChessBase-Formate), `:match`/`:skip` in Stellungslisten, im Deutschen `:blackid`/`:whiteid`/
  `:playerid`, `:comment*`, `:eco*`, `:kingonthehill`, `:threechecks`, `:perpendicular`,
  `:piececountdifference`, `:ischess960`/`:isshufflechess`/`:startposition` als Stellungswort (als Suchlistenwort
  beschrieben und vorhanden); `:preceding` (nicht umgesetzt) im englischen `:cut` durch `:exclude` ersetzt wie im
  Deutschen, `:promotion` → `:promote`. `Game-Flags`: Absatz über das Lesen von ChessBase-Datenbanken entfernt.
  **Kommandozeilenoptionen**: `--dont-recover`/`--recover-old` heißen `--dont-recover-files`/`--recover-old-files`
  (die alten Namen meldet das Programm als „Unrecognized option“), `--update-player-photos` gibt es nicht,
  `--version`, `--full-screen`, `--initial-layout`, `--recover-options`, `--update-themes` fehlten. Tote Anker
  137 → 96 (übrig nur `ECO-Code`, benannte Ausnahme); der Index der Stellungsliste ist neu angeordnet. HTML der
  generatorgleichen Seiten aus `make_html.tcl` neu erzeugt, die übrigen von Hand. Lage 1: vier neue Prüfungen in
  `test_hilfe` (`TestEnglischOhneDeutsch`, `TestAnker`, `TestKommandozeile`, `TestCqlSchluesselwoerter`),
  Gegenprobe 403 rot; Lage 3: Hilfebeispiele mit Trefferzahl 304 → 303 (das doppelte `:xor` zählte zweimal).
- **b3** – **CQL-Hilfe: Tippfehler in den Beispielen.** `CQL-Position-List`: `:sequence … :terminal` (Klammer
  fehlte), `(match (` vor einer Stellungsliste (Klammer zu viel), `:pretransformmatchcount … :shift))`, der
  `:moveevaluation`-Fall (verwaiste Zeile `(position :preceding)`, jetzt wie in der deutschen Fassung) und im
  ausgeblendeten Teil `&P;d[2-7]` → `&P;[d2-7]`; in `:sequence` stand viermal ein bloßes Feld (`:moveto e4`),
  laut Hilfe selbst heißt der Zug auf ein leeres Feld `.e4` (de und en). `CQL-Relation-List`: ein Beispiel
  begann mit `position` statt `(position` – der Sammler in Lage 3 setzte die Klammer bisher selbst davor; der
  Umweg ist entfernt. Neue Lage-1-Prüfung `test_hilfe.TestCqlBeispiele` (Klammern je Beispiel, Gegenprobe
  5 rot); Hilfebeispiele mit Trefferzahl 299 → 304. **Werkzeugleiste „Partiennummer“ gemessen**: sie ist per
  Vorgabe sichtbar (frisches Profil: abgebildet, 214×30 px), die Notiz aus 26.12.12 traf nicht zu.
- **b2** – **CQL: Wertungen genau nach Art.** `GameInfo::findRating` fällt ohne Wertung der verlangten Art auf
  die Elo zurück – gewollt für Partienliste und Sortierung, in der Suche aber falsch: `:rating ECF 1500 1600`
  traf Partien, die nur Elo führen, `:ratingdifference`/`:averagerating` rechneten mit der Elo, und
  `:goodgame` hielt über „ECF ≥ 220“ jeden mit Elo ≥ 220 für stark. Neuer Schalter `fallbackToElo` an
  `GameInfo::findRating`/`NamebasePlayer::findRating` (Vorgabe wie bisher), die CQL fragt streng
  (`strictRating` in `cql_match_info.cpp`). Lage 3: `TestCqlWertung`, 9 Fälle, Gegenprobe 4 rot.
- **b1** – **Messpunkte nachgeholt, keine Verhaltensänderung.** `shadow.tcl`: das „TODO“ zu
  `overrideredirect` durch den Messbefund ersetzt (unter Wayland/Xwayland keine Reste nach dem Ausblenden der
  Menüschatten, Pixelvergleich per `XGetImage`). Abdocken nach dem `makeSnapshot`-Fix (26.12.12-b6) gemessen:
  die Größen der übrigen Fenster kehren beim Andocken zurück; einmalig verrutscht die senkrechte Teilung um
  1 px, weil der Schnappschuss nur das nächste Panedwindow sichert.

## 26.12.15

- **b6** – **CQL: Abschluss.** `:exclude` (beide Formen; der Treiber läuft die Partie dafür bis zum Ende ab),
  `:preceding` (nur in einer `:cut`-Teilliste, sonst „nicht umgesetzt“) und `:reset` sind umgesetzt; `:cut` ohne
  Teilliste löste den Rückruf nie aus. `~` gilt jetzt auch in Angriffen (`:attackcount` & Co.) und bei `:power`
  (`Designator::effective`). **Strahlen trafen praktisch nie**: die Folgeangaben begannen bei Index 2, die letzte
  Ausgangsfigur jeder Linie wurde übergangen, die Diagonale bestand aus den übrigen Ausgangsfiguren statt aus
  ihren Feldern (`cql_match_board.cpp`). Glieder von `:gappedsequence`/`:matchconsecutive` werden je Stellung
  nur einmal und in Partiereihenfolge ausgewertet (`GappedSequence::memberAt`); Zähler darin liefen vorher je
  Startstellung weiter. `db::Board` vergisst das Umwandlungskennzeichen einer geschlagenen Figur (außer
  Zhouse, wo es in den Vorrat wandert). `:evaluation` weist ohne angebundene Engine ab statt in eine
  Zusicherung zu laufen (dazu Lesefehler bei der Tiefe behoben), `:moveevaluation`/`:endgameevaluation` melden
  „nicht umgesetzt“ statt „unbekannt“. Lage 2: `Board.captured_promoted_piece_leaves_no_mark`. Lage 3:
  `TestCqlAbschluss` (24 Fälle, Gegenprobe 15 rot) und drei Fehlerfälle; Hilfebeispiele mit Trefferzahl 298 → 299.
- **b5** – **CQL: Reste der Transformationen.** `:fen` unter einer Transformation meldete „nicht umgesetzt“;
  jetzt wird die Stellung umgerechnet (`transformFen` in `cql_position.cpp`, Einzelfeld über das neue
  `transform::applySquare` – ohne die Randauffüllung der Feldermengen, eine Figur fällt vom Brett statt sich zu
  verdoppeln; dann trifft die Kopie nie). Beim reinen Farbwechsel tauschen auch Zugrecht, Rochaderechte,
  En-passant-Feld, Schachzähler und Reserve; nach Spiegelung oder Verschiebung vergleicht `board::Fen` nur
  Figuren, Zugrecht und Reserve – der König steht dort nicht mehr auf seinem Ausgangsfeld, Rochade und
  En passant hätten keinen Sinn. `:iscastling` tauschte beim Farbwechsel die Seiten nicht (anders als
  `:castling`). Nachgemessen ohne Änderung: `:pretransformmatchcount`/`:pretransformrepetitioncount` zählen
  längst je Kopie, wie die Hilfe es will; der Vermerk aus Paket 33 war veraltet. Lage 3:
  `TestCqlTransformRest`, 14 Fälle, am Vorstand 6 rot (die übrigen sind Gegenstücke ohne Transformation und
  die Zähler); der alte Absagefall in `TestCql` entfällt.

- **b4** – **CQL: Kleinkram nach Tagging und Folgen.** Getaggte Designatoren folgen jetzt den Transformationen:
  `$n[c6] :flip` prüft auch f3 usw., `$k[d3] :flipcolor` auch d6 (die Figur bleibt dieselbe, nur die Felder
  verschieben sich). Tags zusammen mit `:relation` werden abgewiesen, wie es die Hilfe verlangt – neuer Fehler
  `Tag_With_Relation` mit Text in beiden Sprachdateien. Entfernt: `mstl::pattern::search` (defekt, ohne Aufrufer),
  die alte Kommentarphase der CQL (`m_matchCommentList`, `matchComments` in den logischen Listen) und
  `cql_match_relation.*` (nirgends eingebunden; dazu die veralteten Abhängigkeitszeilen in `src/db/Makefile`).
  Lage 3: fünf neue Fälle in `TestCqlTagging`, am Vorstand die drei mit neuem Verhalten rot, die beiden
  Vergleichsfälle grün.

- **b3** – **CQL: Folgen werten vorwärts aus.** `:sequence`, `:gappedsequence`, `:matchconsecutive` und `:line`
  beginnen an der aktuellen Stellung (Hilfe: „beginning with the current position“); bisher schlossen sie dort
  ab. Für sich allein ändert das am Treffer einer Partie nichts, mit weiteren Bedingungen derselben Liste aber
  schon: `:initial :gappedsequence (...)` traf nie, `Ra1 :sequence (...)` prüfte die falsche Stellung. Damit trifft
  auch das Excelsior-Beispiel der Tagging-Hilfe. Der Treiber legt die Stellungen der Hauptlinie samt nächstem Zug
  und Marken vorab an, sobald eine Folge vorkommt (`GameLine`, Abschnitt `Section_Sequence`); die Folge wählt
  ihre Stellungen daraus. `:gappedsequence` nimmt je Glied die früheste passende Stellung, und die
  Rückfalllogik des alten `:sequence` entfällt. Neue Lage-3-Klasse `TestCqlFolgeVorwaerts`, 15 Fälle, am
  Vorstand 7 rot (die übrigen sind Folgen ohne weitere Bedingung und Negativfälle, die vorher schon stimmten);
  die übrige Lage 3 bleibt unverändert grün.

- **b2** – **CQL: Tagging.** Neu: `:forany` (höchstens zwei Tags, nur in der obersten Liste), `$name` bzw.
  `$name[felder]` als Designator und `:tagmatch`. Der Treiber verfolgt jede Figur der Ausgangsstellung über
  die Züge der Hauptlinie (Marke; Umwandlung behält sie, Einsetzen vergibt eine neue) und lässt die Abfrage
  einmal je Bindung laufen; Kandidaten sind die Marken, deren Figur irgendwann eine der Arten des Designators
  hat. Ein getaggter Designator zieht sein Brett vor jeder Benutzung nach, Transformationen wirken auf ihn
  nicht. Dazu, weil ohne das keines der vier Tagging-Beispiele traf: **jede Stellungsliste der Match-Liste muss
  irgendeine Stellung treffen** (Hilfe „The match list“) – bisher mussten alle in derselben Stellung treffen,
  `(position Ra1) (position Rh1)` traf nie, wenn der Turm zog. Außerdem die Reihenmenge `?[27]` aus dem
  Tagging-Beispiel. Beim Messen gefunden: der Konstruktor von `:attackcount` fragt die Farben schon beim Lesen
  ab und hätte den Platzhalter des getaggten Designators überschrieben. Das Excelsior-Beispiel trifft weiter
  nicht – Folgen werten rückwärts aus, eine Folge ab `:initial` kann nie abschließen (auch ohne Tags). Neue
  Lage-3-Klasse `TestCqlTagging` (fünf Partien), 25 Fälle, am Vorstand 23 rot (die zwei grünen sind Absagen,
  die schon vorher so endeten); Hilfebeispiele mit Trefferzahl 294 → 298.

- **b1** – Paket 42. **CQL: Rest der Match-Liste.** Neu: `:eventcategory` (Tag „EventCategory“, Zahlen auch
  römisch, 0 = ohne Angabe), `:goodgame` (die Abkürzung aus der Hilfe; mit `!` verneinbar), `:startposition *`
  (jede Nummer außer 0) und die Marke `invalidmove` bei `:hasspecialmarker` (der Treiber prüft die Züge der
  Partie samt Varianten). `:comment` ist jetzt ein gewöhnlicher Spielinfo-Vergleich, dem der Treiber die
  Kommentare der Partie reicht – vorher lehnte die Brücke jede Kommentarsuche ab, und die eigene Kommentarphase
  aus Scidb rief nie jemand auf. Beim Messen gefunden: `mstl::pattern::search` arbeitet im einfachen Zweig mit
  einem Nullzeiger weiter und beendete bei `:comment "*kurz*"` das Programm; benutzt wird nun `match` mit
  `*…*`. Neue Lage-3-Klasse `TestCqlPartie` (neun Partien), 29 Fälle, am Vorstand alle rot; Hilfebeispiele
  mit Trefferzahl 288 → 294.

## 26.12.13

- **b1** – Paket 41, zweiter Teil. **CQL: Designatoren und Akkumulatoren.** Neu: `~`/`~~` für (nicht)
  umgewandelte Figuren (in `match`/`count`/`find`, `:movefrom`, `:moveto`), `[+]`/`[*]` für die Reserve in
  Crazyhouse/Bughouse (`match`, `count`, Einsetzen bei `:movefrom`), `:accumulate`, `:accumulate*` und
  `:sumrange` (je Stellung geleert; `*` zählt die Farben getrennt). `:reset` bleibt „nicht umgesetzt“ – es steht
  in der Hilfe in einem ausgeblendeten Block. Beim Messen gefunden: `db::Board` löscht das Umwandlungs-
  kennzeichen beim Schlagen nur in Crazyhouse/Bughouse – die CQL zählt deshalb nur Kennzeichen, auf deren Feld
  eine Figur dieser Farbe steht; die Kurzformen des Designators für `U` & Co. vergleichen nur die Vereinigung
  beider Farben und laufen unter `~` nicht; `:moveto` traf beim Einsetzen nie. Lage 3: zwei Datenbanken
  („figuren“, „reserve“, Crazyhouse), 27 neue Fälle, am Vorstand 26 rot; Hilfebeispiele mit Trefferzahl
  283 → 285.

## 26.12.12

- **b13** – Paket 41, erster Teil. **CQL: `:relation` neu.** Der Leser fand kein einziges Schlüsselwort (er
  las den Namen ohne den Doppelpunkt), ohne Abschnittsmarke lief der Treiber nicht über die Stellungen
  (`(position :relation ())` traf jede Partie), und verglichen wurde nur mit der ersten Stellung der Partie.
  Jetzt merkt sich die Relation jede Stellung P1, an der ihre Liste trifft, und vergleicht jede spätere
  Stellung P2 damit: `:missingpiececount`/`:newpiececount` (mit Designator zählen nur passende Figuren, andere
  dürfen nicht fehlen bzw. hinzukommen), `:originaldifferentcount`, `:originalsamecount`, `:pattern` (nur die
  Felder der Designatoren der Liste), `:shift`, `:flip`, Seite am Zug, `:variationsonly` (trifft nie: gesucht
  wird nur in der Hauptvariante). `cql_relation.ipp` entfällt. Lage 3: vierte Datenbank „relation“, 12 neue
  Fälle, am b12-Stand alle rot; Hilfebeispiele mit Trefferzahl 280 → 283.
- **b12** – Paket 40. **CQL: Zugfolgen und Zähler.** Neu in der Stellungsliste: `:line` (Zugfolge in langer
  Notation, wird in eine `:sequence` übersetzt; Zugnummern, Schachzeichen, Umwandlung, `e.p.`, Feldangaben wie
  `[ac]3`, beliebiger Gegenzug zwischen zwei Zügen derselben Farbe) und `:line*` bzw. `"… *"`
  (zugumstellungsfrei: die Zielstellung wird aus der Ausgangsstellung der Partie gespielt), `:xor`, `:cond`,
  `:matchconsecutive`, `:repetitioncount`, `:pretransformmatchcount`, `:pretransformrepetitioncount`,
  `:pawncountdifference`, `:goodbishop`. Zwei neue Fehlermeldungen (`Invalid_Line_Move`,
  `Ambiguous_Line_Move`). Beim Messen gefunden und behoben: **ein Designator für den schwarzen König las den
  weißen** (alle fünf `BK`-Zweige in `cql_designator.cpp`, `ke8` traf nie), und **`:matchcount`** entschied
  vor der Endstellung mit „Zähler ≥ Obergrenze“ – `:matchcount 0` traf jede Partie schon in der
  Ausgangsstellung, `:matchcount 2` auch bei drei Treffern. Hilfe: Beispiel zu `:pawncountdifference` nannte
  die unbekannte Eigenschaft `lines` statt `files`. Lage 3: 50 neue Fälle an einer dritten Datenbank, am
  b11-Stand 47 rot; Hilfebeispiele mit Trefferzahl 261 → 280.
- **b11** – Paket 39. **CQL: Zugbedingungen gelten dem nächsten Zug**, wie die Hilfe es beschreibt
  („the next move is the move about to be played“). Bisher galten sie dem Zug, der zur Stellung führte,
  in einer eigenen Phase – Brett- und Zugbedingungen sahen verschiedene Stellungen, `(position Qh5
  :moveto pf7)` traf nie. Jetzt wertet `matchGameCql` jede Stellung einmal aus, samt Ausgangsstellung,
  und reicht den nächsten Zug über `Match::setNextMove` durch; die Endstellung hat keinen. Die
  Zwei-Phasen-Hilfen aus b10 (`isMoveOnly`, `hasMoves`, `Match::match(board, move)`) sind entfallen.
  Dabei behoben: `:movefrom`/`:moveto` liefen bei einem Nullzug in eine Zusicherung (Abfrage scheiterte
  stumm); Zugbedingungen unter `:and`/`:or` wurden nie geprüft; `:cut (…)` hängte seine Teilliste als
  Bedingung an (sie musste selbst treffen, `m_cutExpression` blieb leer), und `:cut` wurde nur in der
  Ausgangsstellung abgefragt und nie je Partie zurückgesetzt; `:initial`/`:terminal` schränkten die ganze
  Abfrage ein statt ihrer Liste (`board::PositionFlag`), `!:terminal` verneinte nichts; Teillisten meldeten
  „getroffen“, sobald sie in der Partie irgendwann trafen (jetzt zählt die Stellung, außer bei
  ausdrücklichem `:matchcount`); `:sequence` fiel nach einem Abriss auf die älteste Stellung zurück und
  wirkte wie `:gappedsequence`, beim Rückfall sahen die Zugbedingungen den falschen Zug.
  `logical::And`/`Or` reichen `observe` weiter. Lage 3: `TestCqlStellung` um 27 Fälle erweitert, zwei auf
  den neuen Bezug umgestellt; am alten Stand 24 rot.
- **b10** – Paket 38. **CQL-Stellungsliste.** Hilfebeispiele 261 statt 234 von 329.
  Neue Zugbedingungen (wie `:ischeck` für den Zug, der zur Stellung führt, alle verneinbar):
  `:ismate`, `:isstalemate`, `:isdoublecheck` (über `Board::isDoubleCheck` – `checkState` meldet bei
  Matt nur das Matt), `:iscontactcheck`, `:isnull`, `:isillegal`, `:isinvalid`, `:forced`, für
  Schlagschach `:captureforced` und `:takeslastpiece`. Neue Stellungsbedingungen: `:mustcapture`,
  `:insidevariation`, `:threefoldrepetition`, `:fivefoldrepetition`, `:opposition` (rein formal über
  den Abstand der Könige, wie die Hilfe es beschreibt). Leser: helle/dunkle Felder `L`/`D` als Linie
  oder Reihe, `:promote` ohne Feld (`[RBN]`) und `:promote []`, `end`/`end-N` bei `:movenumber` und
  `:halfmovenumber` (`board::NumberRange`; die Endstellung liefert der Treiber über
  `Match::Section_GameEnd`). Dabei vier vorhandene Fehler behoben: `:movenumber` wirkte nur mit einer
  Zugbedingung (`:movenumber 1000` traf jede Partie); eine verneinte Zugbedingung (`!:ischeck`) traf
  nie, weil die Teilliste auch in der Stellungsphase „nein“ sagte (`Position::isMoveOnly`/`hasMoves`);
  `:initial` wurde gemerkt, aber nie ausgewertet (`flags::IsInitialPosition`); `:repetition` zählte
  nicht, sobald eine frühere Bedingung der Liste scheiterte (`board::Match::observe`, dazu zählt die
  Ausgangsstellung jetzt mit, und der Zähler wird je Partie verworfen). Hilfe: fünf Verweise auf das
  nicht vorhandene `:final` zeigen auf `:terminal`. Lage 3: `TestCqlStellung` (45 Fälle, eine
  Schlagschach-Datenbank mit sieben), am alten Stand 49 rot; `TestCqlHilfe.MINDESTENS_ZAHLEN` 261.
- **b9** – Paket 37. **CQL-Match-Liste: Logik und `:tag`.** Hilfebeispiele 229 statt 221 von 329.
  Neu: `:xor` (genau eine Unterliste trifft; über Stellungslisten `Keyword_Not_Implemented`),
  `:cond` (Paare aus Bedingung und Ausdruck, direkt oder in einer umschließenden Klammer; bei
  ungerader Zahl ist die letzte Liste die Vorgabe), Gruppen `( :schlüssel … )` in derselben Liste
  (bis b8 `Keyword_Position_Expected`), `:eithercolor` (die Liste bzw. Gruppe wird ein zweites Mal
  mit Farbwechsel gelesen und beide Lesarten mit „oder“ verbunden; die einfarbigen Schlüssel
  `:white*`/`:black*` folgen dazu über `colorBit` dem Farbwechsel des Kontexts, wie `:result` seit b5)
  und `:tag Name|* [Muster]` für die Tags der Partiedaten. Der Treiber (`matchGameCql`) lädt dafür
  die Partie (`Section_Tags`) und übergibt nur, was der Index nicht führt
  (`Database::removeInfoTags`, dazu die beim Laden ergänzte `StartPosition`); ebenso zählen
  berechnete Tags (`Opening` aus der ECO-Einordnung) nicht. Gemessen an SCI und SI4.
  `:result 1-0, 0-1` scheiterte am Leerzeichen nach dem Komma. Nebenbei: `Match(bool)` ließ
  `m_proceed` uninitialisiert, und `~Match` gab die Logik-Unterlisten nicht frei.
  Lage 3: `TestCqlLogik` (32 Fälle an zwei Formaten, vier Absagen), am alten Stand 64 rot;
  `TestCqlHilfe.MINDESTENS_ZAHLEN` 228.
- **b8** – Paket 36. **CQL-Match-Liste (Spielinfos).** Hilfebeispiele 221 statt 196 von 329.
  Leser: Datumsbereiche nach der Hilfe zu `:date` (`a .. b`, zwei Daten in beliebiger Reihenfolge,
  `>=`/`>`/`<`/`<=`, `*`, `-`/Gedankenstrich, bloßes Jahr) – vorher musste `..` direkt am Datum
  stehen, die Grenzen wurden bei richtiger Reihenfolge vertauscht, und das Vorzeichen eines
  Versatzes wurde ein Zeichen zu früh gelesen (`+1m` zog ab). Länderlisten: jeder weitere Code
  begann am Komma, der letzte wurde als nächster Schlüssel gelesen, und die ISO-3166-Suche
  (`cql_common.cpp`) wies wegen fehlendem `== 0` jeden gefundenen Code ab. `:timemode` übergab den
  ganzen Resttext, `:termination` verglich klein gegen groß, `:variant` hatte Leerzeichen im Namen,
  verglich gegen großgeschriebene Bezeichner und rief für Suicide/Giveaway `toIndex()` mit
  verletzter Vorbedingung. `:eventmode` kennt die Namen der Hilfe (`email`, `internet`, `tele`).
  `:title` legte eine verdeckende Variable an: in die Menge kam immer „kein Titel“. `:hasmarker`
  nimmt Komma-Listen; dazu die Schreibweisen der Hilfe `:hasmarker`/`:hasspecialmarker`. `:round`
  ist ein Bereich (0 = ohne Runde), `unlimited` gilt als obere Grenze. Auswertung: `:eventmode`/
  `:eventtype` mit `|` statt `&` (immer wahr), `:country` las das Land des Turniers statt des
  Verbands, `:hasmarker` verlangte alle Marken (ohne Angabe passte nie etwas), ein leerer
  Wertungsbereich („ohne Wertung“) passte nie. Neu: `:subround`, `:averagerating`,
  `:averagerating*`, `:ratingdifference`, `:annotator ""`, `:hascomments` mit Sprachliste (nur
  Vorfilter: der Index kennt „Englisch“ und „andere Sprache“) samt Fehlerart
  `Invalid_Language_Code` (de/en). Lage 3 `TestCqlSpielinfo` (64 Fälle), am alten Stand 56 rot;
  `TestCqlHilfe` verlangt 220.
- **b7** – Paket 35. **Sauberes Programmende; PGN-Export mit Sprachauswahl.**
  Jedes `exit` endete bis b6 mit SIGABRT (Rückgabewert −6): beim Abbau in `Tcl_Exit` liefen die
  Destroy-Handler des TWM (`Node::destroyed`), die `tk::exists` und `tk::isAlreadyDead` fragten.
  Beide gingen über `tk::mainWindow()`, das wirft, sobald das Hauptfenster weg ist – die Ausnahme
  lief durch `Tk_HandleEvent` und endete in `terminate`. Jetzt antwortet `exists` ohne Hauptfenster
  mit nein, `isAlreadyDead` mit ja; `isAlreadyDead` löste außerdem den Pfad auf, *bevor* es prüfte,
  ob es ihn gibt. Lage 3 prüft in `tearDownModule` den Rückgabewert der gemeinsamen Instanz nach
  allen Fällen; am alten Stand rot (−6). – `View::exportGames` reichte die Sprachauswahl nur an
  SCI/SI3/SI4 weiter, der PGN-Schreiber bekam sie nicht und schrieb immer alle Sprachen; der Dialog
  und der Export einer einzelnen Partie gaben sie längst mit. Lage 3
  `TestSprachauswahl.test_pgn_ziel`, am alten Stand rot.
- **b6** – Paket 34. **mstl: Verschieben, `vector::insert`, `release`; Export mit Sprachauswahl.**
  `mstl::vector` und `mstl::stack` verschoben bis b5 `*this` statt des Arguments: der
  Verschiebe-Konstruktor lieferte einen leeren Container, die Verschiebe-Zuweisung tat nichts,
  `memblock::operator=(&&)` rief sich selbst auf. `set`, `pvector`, `chunk_vector` und `hash` erbten
  das; `hash` (`m_hash.ipp`) verschob dazu Größe und Verkettung, aber nicht die Buckets, und geht
  jetzt über `swap`. Die Bestandsaufnahme zur Laufzeit (Lage 2 und ganze Lage 3) fand drei
  erreichte Stellen: der Rücksetzer `m_gradient = gradient()` in `svg_parser.cpp` (jeder weitere
  Verlauf erbte die Farbstopps der vorigen), `Node::makeSnapshot` in `tk_twm.cpp` (`mstl::swap`
  leerte die Größenliste eines Snapshots – nach Quelltext, am Programm nicht nachgemessen) und
  `setUsedLanguages(mstl::move(langs))` im SCI-Decoder (die Sprachmenge kam leer an, mit
  Sprachauswahl fielen beim Export nach SCI/SI3/SI4 **alle** Kommentare weg). Im Consumer stand der
  Rückfall auf eine nicht bevorzugte Sprache zweimal als `< empty()` statt `< size()` und griff nie.
  Beim Messen gefunden, mit vorgeladenem `libasan.so`: `vector::insert` eines Bereichs verschob bei
  ausreichender Kapazität die n Elemente *ab* der Einfügestelle statt des Rests – beim Anhängen
  unbelegte Bytes, die danach abgebaut wurden (`makeLangList`: `langs += languages`; der zweite
  Export mit Sprachauswahl nach SI4 stürzte ab). `vector::release` gab mit `delete m_start` statt
  `operator delete` frei (bei Klassentypen zweiter Destruktoraufruf des ersten Elements), und die
  Symbolzeilen von `mstl::backtrace` standen ohne Nullabschluss, `strstr` las beim Aufbereiten jeder
  Ausnahme dahinter. `stack::end()` rechnet bei leerem Stapel ohne Speicher nicht mehr auf den
  Nullzeiger zurück (UBSan). Neu `src/tests/t_move.cpp` (11 Fälle), Lage 3 `TestSprachauswahl`
  und `TestSvgVerlauf`. Am alten Stand: Lage 2 Speicherzugriffsfehler bzw. `free(): invalid
  pointer`, SVG rot statt blau, Export ohne Kommentare. Der PGN-Export reicht die Sprachauswahl
  weiterhin nicht weiter (unverändert).
- **b5** – Paket 33. **CQL-Transformationen; Absturz bei `:sequence`.**
  `:flipcolor`, `:flip`/`:flipdihedral`, `:fliphorizontal`, `:flipvertical`, `:flipdiagonal`,
  `:flipoffdiagonal`, `:shift`, `:shifthorizontal`, `:shiftvertical`, `:shiftdiagonal`,
  `:shiftmaindiagonal`, `:shiftoffdiagonal` meldeten bis b4 „nicht umgesetzt“. Neues Modul
  `src/db/cql/cql_transform.{h,cpp}`: eine Positionsliste mit Transformationsschlüsseln wird je
  Transformation **neu eingelesen**, die Transformation steht dabei im Kontext, und
  `Designator::parse` rechnet jede Figurenangabe beim Lesen um – so erreicht sie auch `:ray`,
  `:attackcount`, `:moveto`, `:pawncount` und enthaltene Listen, die ihre eigenen
  Transformationen dabei selbst ausfalten (Hintereinanderausführung). Die Kopien sind
  ODER-verknüpft (`Position::m_transformed`); eine Kopie, deren Figurenangabe vom Brett
  geschoben wurde, entfällt. Mengen nach der Hilfe: Spiegelungen als erzeugte Gruppe, Verschiebungen
  mit der Randregel (Feld am gegenüberliegenden Rand bleibt stehen – eine volle Menge bleibt
  voll), Farbwechsel = Spiegelung an der waagerechten Mittellinie plus Farbtausch, wie im
  Beispiel `[Rbp][a2,c2]` → `[rBP][a7,c7]` (die Schlüsselwortseite sagt „vertikale“, das
  Beispiel und die Schachlogik sagen waagerecht). Unter Farbwechsel getauscht: `:wtm`/`:btm`,
  `:result`, `:whitecannotwin`/`:blackcannotwin`, `:checkcount W+B`, `:castling`; bei
  `:powerdifference` kehrt sich das Vorzeichen um. `:fen` unter einer Transformation meldet
  `Keyword_Not_Implemented`. Neu `:inside` (zweites Argument ohne Transformation, auch als nackte
  Feldangabe `[b2,c3]`). Der alte, nie aufgerufene Ansatz in `Designator`/`Position::finish`
  bleibt ungenutzt.
  **Absturz:** `:sequence` aus vier oder mehr Listen endete mit einem Speicherzugriffsfehler,
  auch ohne Transformation. `mstl::ring::reserve` vergrößerte den Speicher und verkettete nur die
  neuen Knoten; `m_first`/`m_last` und die alten Knoten zeigten in den freigegebenen Speicher
  (`:sequence` ruft es je Liste auf). Jetzt wird neu verkettet und der Inhalt übernommen.
  Hilfebeispiele: 196 statt 171 von 329 mit Trefferzahl. Lage 2: `t_transform.cpp` (Beispiele der
  Hilfe, Mengengrößen, Kontext), `t_ring.cpp` (am alten Stand Speicherzugriffsfehler). Lage 3:
  15 Fälle in `TestCql`, Untergrenze 196; Gegenprobe am Stand b4: 13 Fehlschläge.
  Nebenbefund, **nicht** behoben: die Verschiebe-Zuweisung von `mstl::vector` verschiebt `*this`
  und bleibt wirkungslos, der Verschiebe-Konstruktor liest uninitialisierten Speicher (TODO-Liste).

- **b4** – Paket 32. **CQL `:pawncount`, `:halfmoveclock`, `:halfmovenumber`, `:ischeck`.**
  `:pawncount` neu in `src/db/cql/cql_pawn_count.{h,cpp}` (nur Bitbretter, a1 = 0): alle
  Attribute der Hilfe – Linie (`single`/`double`/`triple`), Reihe (`uno`/`duo`/`trio`/`quart`,
  `quart(n)` als Verbund), Nachbarn (`connected`, `integrated`, `isolated`, `halfisolated`,
  `backward`), Ketten (`defended`, `defender`, `chained(n)`), Gegner (`passed`, `candidate`,
  `blocked`, `stoppable`, `stopped`, `behind`, `inside`, `symmetrical`, `mirrored`, dazu
  `unblocked`/`unstoppable`), Sicht (`forefront`, `rear`) und Zählweisen (`islands`, `compounds`,
  `files`, `ranks`, `bothsides`, `oneside`); `!` verneint, `!`/`(n)` mit den Grenzen der Hilfe.
  Die Attribute filtern in ihrer Reihenfolge, Struktur wird gegen die verbliebene Menge
  gerechnet (Beispiel `single-behind`). Maßgeblich war die deutsche Hilfe – die englische ist
  halb übersetzt und vertauscht „line“ und „file“. Bereich als Anzahl oder in Prozent der
  ausgewählten Bauern; ohne Bereich „mindestens 1“; Designator freigestellt. Neue Fehlerart
  `Invalid_Pawn_Attribute` (Brücke, Dialogtext de/en). `:halfmovenumber end` trifft die
  Endstellung, `end-N` meldet `Keyword_Not_Implemented` (die Auswertung kennt die Partielänge
  nicht). `:ischeck` rechnet das Schach am Brett nach – die Schachmarke des Zuges ist nicht
  immer gesetzt. Hilfebeispiele: 171 statt 143 von 329 mit Trefferzahl.
  Lage 2: `t_pawn_count.cpp` (9 Fälle, darunter jede Spezifikation gegen die farbgespiegelte
  Stellung; Mutationsprobe an `ahead`, `defended`, `stopped` je rot). Lage 3: 17 Fälle in
  `TestCql`, Untergrenze in `TestCqlHilfe` 171; Gegenprobe am Stand b3: 18 Fehlschläge.

- **b3** – Paket 31. **CQL-Hilfebeispiele durch den Parser.** Alle 329 Beispiele aus
  `tcl/help/en/CQL-*.txt` laufen über `::scidc::view::cql`. Am alten Stand: 65 mit Trefferzahl,
  drei Hänger (`:ray`, `:rayattack`, `:comment`), ein Absturz (`:birthyear`), drei
  Zusicherungsverletzungen ohne Namen (`:castling`, `:moveto`). Jetzt: 143 mit Trefferzahl,
  der Rest mit benannter Absage (meist nicht umgesetzte Schlüsselwörter, Schablonen wie
  `<Expression>`, Tippfehler der Hilfe). Behoben:
  Bereichsangaben nach `CQL-Range-Specifiers` (eine Zahl, zwei, `<`/`<=`/`>`/`>=`, `*`, `–`; bisher
  genau zwei Zahlen, und die Stelle vor dem Leerzeichen wurde gelesen);
  `!:schlüssel` auf beiden Ebenen; mehrere `;`-Kommentarzeilen; Schlüssel mit Ziffern
  (`:ischess960`); Unterlisten der Match-Ebene (`:not (match …)`, `:and`/`:or` mit `(match …)` –
  `logical::Or` meldete „wahr“, sobald eine Liste *nicht* traf); `:comment` (Endlosschleife);
  `:ray`/`:rayattack` (verkehrte Fehlerbedingung, Endlosschleife); `:birthyear`/`:deathyear` ohne
  Lexikoneintrag (Nullzeiger; `:deathyear` prüfte nur die erste Farbe); Figurentyp-Angaben
  (`[KQ]` verlor das letzte Zeichen, schwarze Figuren lagen als Bitnummer außerhalb von 32 Bit,
  unbekannte Zeichen wurden übergangen); `:castling` (Signatur statt `castlingRights()`, traf nie);
  `:iscastling` mit Seite; Zugbedingungen trafen schon in der Ausgangsstellung jede Partie
  (`matchGameCql`); `:moveto` auf ein leeres Feld (`captured()`-Zusicherung); `:fen "…"`;
  `:checkcount N`; `:attackcount` (Angreifer auf, nicht vom Feld; nicht ans Zugrecht gebunden);
  Leerzeichen zwischen zwei Angaben bei `:attackcount`/`:maxswapevaluation`; `:eco`
  (verkehrte Bedingung wies jeden Code ab; jetzt Listen `A00`, `B00-99`, `*`, `–`).
  Lage 3: `TestCqlHilfe` (jedes Beispiel endet mit Zahl oder `CQL <Name> at <Stelle>`,
  Untergrenze 143) und 40 neue Fälle in `TestCql` (34 Treffer, 6 Absagen); Gegenprobe am alten Stand: Hänger und rund
  30 Abweichungen.

- **b2** – Paket 30. **CQL-Suchdialog** in der Partienliste (`app-db-games.tcl`): Knopf neben der
  Lupe in der Werkzeugleiste „Partiennummer“ (die wie bisher erst eingeblendet werden muss).
  Mehrzeiliges Abfragefeld (Strg+Eingabe sucht, Eingabe bricht um), Suchen/Schließen/
  Zurücksetzen/Hilfe (öffnet `CQL-Syntax`), Trefferzahl als Statuszeile. Die Treffer liegen wie
  beim Stellungsfilter in einer eigenen Ansicht – Ansicht 0 bleibt unberührt, und die Lupe löst
  die CQL-Suche ab. Ein Fehler lässt die Liste stehen: die Abfrage wird vor der Suche geprüft, die
  Meldung nennt die Stelle (in Zeichen, `::scidc::view::cql` zählt UTF-8-Bytes) und markiert sie bis
  zum nächsten Trenner. Alle 60 CQL-Fehlerarten haben einen englischen und einen deutschen Text
  (`mc::CqlError(<Name>)`, beide Sprachdateien). Die Abfrage überdauert das Schließen.
  Lage 3: `TestCqlDialog` (drei Fälle; am alten Stand gibt es `CqlDialog` nicht).

- **b1** – Paket 29. **CQL-Suche erreichbar.** Die CQL-Maschine (`src/db/cql/`, rund 8800 Zeilen
  aus Scidb r1531) war nie aufrufbar: kein Brückenbefehl, keine Oberfläche, und ein Teil wurde nicht
  einmal gebunden. Neu ist **`::scidc::view::cql <db> ?<variante>? <ansicht> <abfrage>`**: setzt den
  Filter der Ansicht auf die Treffer und liefert ihre Zahl, bei einem Fehler `CQL <Name> at <Stelle>`
  (`View::searchGames`, `Application::searchGames`; gesucht wird in Spielinfo und Hauptvariante).
  Beim ersten Ausführen kamen der Reihe nach zutage:
  **Binden** – `cql_piece_type_designator.cpp` fehlte in `src/db/Makefile`, und `logical::And/Or`
  stand in `cql_match.cpp` und `cql_position.cpp` verschieden im selben Namensraum (ODR-Verstoß).
  **Parser** – `match` wurde an der Klammer statt dahinter gesucht, mit einem Leser, der `:` davor
  verlangt (*jede* Abfrage: `Keyword_Match_Expected at 0`); `(position …)` auf oberster Ebene ließ
  den Lesezeiger stehen (Endlosschleife) und rief `finish()` nicht; `:position` nahm nur
  **fehlerhafte** Listen auf; `Position::parse` las über die eigene Klammer hinaus; `:and`/`:or`/
  `:sequence`/`:not`/`:cut` prüften das Wort `position` mit verwechselten Zeigern – jetzt eine
  Klammerregel über `openPosition`. Zwei Schlüsseltabellen waren für die Binärsuche falsch sortiert
  (`positionnumber`, `cut`), `whitedeatchyear` hieß so.
  **Figurenangaben** – die Feldangabe begann wieder beim Figurenzeichen (`Qh4` war ungültig), in
  `[…]` fiel das letzte Zeichen weg, `finish()` rief niemand auf (jede Angabe verglich gegen leere
  Masken und traf nie), `[Qq]` verlangte **beide** Damen (`&&` statt `||`), und in `getFuncs`
  waren die Zweige für einzelne Figurenarten unerreichbar.
  **Absturz** – `pushBack()` legte bei `:and`/`:or`/`:sequence` einen Nullzeiger ab und
  dereferenzierte ihn; `:forany` und `:language` waren Zusicherungen, die das Programm beendeten.
  **Falsche Treffer** – der Trefferzähler verschachtelter Listen wurde je Partie nie
  zurückgesetzt: ein Treffer in Partie 1 galt für alle folgenden (neu: `board::Match::reset`).
  **Spielinfo** – `"Muster"` blieb am Anführungszeichen hängen (`Pattern_Expected`), ein Wort ohne
  Anführungszeichen ist wie in der Hilfe eine Teilkette ohne Groß/Klein; dafür rechnete
  `mstl::match_ignore_case` hinter `*` wieder mit Groß/Klein. `:startposition` (so heißt der
  Schlüssel in der Hilfe) war nicht eingetragen, und jede positive Nummer galt als ungültig.
  **Nicht ausgeführt** sind 17 Schlüssel und alle Transformationen (`:flip*`, `:shift*`): sie melden
  jetzt `Keyword_Not_Implemented`, statt still übergangen zu werden – `finish()` hätte eine
  Stellungsliste flach kopiert und doppelt freigegeben. Ein Suchdialog folgt in einem eigenen Paket.
  Lage 3: `TestCql` (24 Treffer- und 8 Fehlerfälle; Gegenprobe ohne Rücksetzer und ohne den
  Abgleich-Fix: sechs Fehlschläge, darunter `:or` 3 statt 2 und `:sequence` 3 statt 1).

## 26.12.09

- **b9** – Paket 28. **Lage abgedockter Fenster** (`twm.tcl`): gemerkt wird die Lage des
  Inhalts, `wm geometry +x+y` setzt aber die Außenkante samt Titelleiste. `Undock` glich das gar
  nicht aus (abgedocktes Fenster 37 px tiefer als angedockt), `DoDeiconify` (Laden eines Layouts)
  mit dem festen KDE-Wert `-4/-18` (unter GNOME 4 px links, 19 px tiefer). Jetzt an beiden
  Stellen die Rahmenmaße des Fenstermanagers; Lage 3 `TestAbdockLage`. `theme.tcl:236/276`
  (14×14 statt 16×16 im Menü) gemessen und beantwortet: ein „zusätzliches Pixel“ gibt es nicht,
  bei der Vorgabeschrift sind alle Zeilen gleich hoch.

- **b8** – Paket 27, **Monitore**. Neuer Unterbefehl `::scidc::tk::wm monitors` (RandR 1.5,
  `XRRGetMonitors`; `libXrandr.so.2` wird zur Laufzeit geladen, ohne sie gilt wie bisher die
  ganze Fläche). `utils/place.tcl` platziert auf dem Monitor geschnitten mit der Arbeitsfläche
  statt auf `winfo screenwidth` (zwei Monitore: 3840): Dialoge ohne Elternfenster und das
  Hauptfenster beim Start lagen über der Naht bzw. wurden vom Fenstermanager an den Rand
  geschoben, Begrenzen und Ausweichen rechneten mit beiden Monitoren. Dabei behoben: ein auf
  das Elternfenster zentrierter Dialog lag um den Ursprung der Arbeitsfläche versetzt
  (47/32 px). Die Hauptfläche für Layouts (`workArea`) ist der Monitor des Hauptfensters
  (vorher 3789 px breit), Tooltips und Aufklapplisten bleiben auf ihrem Monitor. Das
  Zentrieren nach dem Vollbild (`+4/-2`, „TODO why?“) war toter Code und ist entfernt.
  Lage 3 `TestMonitore`.

- **b7** – Paket 26. **Höhe der Rahmenköpfe** (`twm.tcl`, `FrameHeaderSize`): geschätzt 26 px,
  tatsächlich 28 (das ttk-Label gibt je Seite 2 px dazu, im Theme classic bestimmen die Knöpfe
  den Kopf) – jedes Layout speicherte die Inhaltshöhe 2 px zu groß. Jetzt wie `ConfigureLabelBar`
  aus dem ersten Label und den Knöpfen; beim Theme-Wechsel werden die Köpfe neu vermessen (blieben
  vorher auf der alten Höhe). Lage 3 `TestFensterkopf`. **Vollbild auf zwei Monitoren**
  (`menu.tcl`, `CheckFullscreen`): verglich die Fenstergröße mit `winfo screenwidth` (alle
  Monitore, 3840) – das Vollbild galt sofort als aus, der erste Klick zum Verlassen tat nichts.
  Jetzt aus `wm attributes -fullscreen`; Lage 3 `TestVollbild` nur mit
  `SCIDC_PRUEFE_VOLLBILD=1`. Vier nicht gelistete `XXX`-Marken beantwortet (`u_html.cpp` CDATA,
  `T_Macros.cpp` errmessage, `db_namebase.ipp` Konsistenz, `comment.tcl` Schriften). Der
  Fehllauf der Prüfreihe aus b6 war in sieben Läufen nicht nachzustellen.

- **b6** – Paket 25. **Fensterrahmen waren geraten** (`tk_window_manager.cpp`): `wm extents`
  lieferte stets die Vorgabe 3 3 16 6 – die Anfrage ging an das nie abgebildete „.“, der Handler
  verglich mit dem Atom der Anfrage, und `isEmpty()` hält jeden Rand 0 für leer. Unter GNOME ist
  der Rahmen 0 0 37 0. Jetzt wird `_NET_FRAME_EXTENTS` am Wrapper des Fensters gelesen; davon
  hängen die Arbeitsfläche des Hauptfensters, das Anpassen geladener Layouts und das Platzieren
  von Dialogen ab. **`place.tcl`**: beim Platzieren relativ zum Elternfenster wurde oben der
  rechte Rand abgezogen, ein Dialog „above“ überdeckte die Titelleiste. **UCI**: bei
  „registration checking“/„copyprotection checking“ wurde die Engine sofort abgeschaltet, auch
  wenn „ok“ folgte; jetzt erst bei „error“. Lage 3 `TestFensterrahmen`, `TestUciRegistrierung`.

- **b5** – Paket 24. **Hauptfenster schrumpfte mit jedem Theme-Wechsel** (`app-twm.tcl`,
  `geometry`): der Rand zwischen Fenster und Reiterseite wurde aus dem Theme geschätzt und lag
  für clam und alt 1–2 px zu niedrig (721 → 713 px nach acht Wechseln). Jetzt gemessen; beim
  Theme-Wechsel bleibt das Fenster unverändert – damit ist auch die alte Frage beantwortet, ob es
  das soll. Lage 3 `TestThemeWechselFenster`. **Verschmolzene Titelleiste im Layout**
  (`tk_twm.cpp`, `updateHeader`): kann ein Rahmen nicht mehr verschmolzen werden, blieb
  `amalgamate 1` in der Attributliste und damit im gespeicherten Layout, nach dem Neustart war
  die Titelleiste wieder verschmolzen. Lage 3 `TestTwmAndocken`. `T_Macros.cpp:97`: Marke der
  schon beantworteten Frage umformuliert. Der PGN-`\input`-Punkt war seit Paket 7 erledigt.

- **b4** – Paket 23. **Zugerratung sah die Bauernstruktur nicht** (`db_guess_eval.cpp`,
  `db_guess_antichess.cpp`): `evaluate()` setzte `m_pawnData` erst *nach* `evaluatePawns()`, das
  seine Befunde (Freibauern, offene Linien, Belegung) darüber schreibt – sie landeten im vorigen
  Tabelleneintrag. Ein einzelner Freibauer war danach unbekannt, die Freibauern-Bewertung lief
  nie. **Königsschutz**: `evaluateKingsFyle` zählte einen Schritt vorgerückten Bauern wie zwei
  (`EpRank[side]` statt `EpRank[opponent]`). **Bauernendspiel**: die Quadratregel in
  `evaluatePassedPawnRaces` mischte absolute und gespiegelte Ränge (Weiß nachsichtig, Schwarz
  streng, „letzte Chance“ griff nie). Neue Lage-2-Datei `t_guess_eval.cpp` (Spiegelprobe),
  am alten Stand 7 Fehlschläge. Der `#if 0`-Block „something is wrong“ ist begründet, nicht
  eingeschaltet. **SCI-Index**: die Namensnummern eines Indexsatzes gingen ungeprüft in
  `m_lookup` – jetzt über `lookupAt`, Lage 3; ein Füllwert für nicht belegte Nummern
  verworfen, weil eine echte Datenbank von 2018 auf ein fehlendes Turnier verweist.
  `db_consumer.cpp` (Vorgabe/Schach bei gestellter Stellung): gemessen, schon zulässig.

- **b3** – Paket 22. **SCI-Namensdatei blieb ungeschrieben** (`db_namebase.cpp`, `Namebase::update`): als geändert galt die Namensbasis nur, wenn sich Anzahl oder Höchstwerte der benutzten Namen änderten. Kommt ein Name mit Häufigkeit 0 wieder in Gebrauch, während ein anderer herausfällt, bleibt beides gleich – SCI schrieb die `.scn` (dort stehen nur benutzte Namen) nicht neu, der Indexsatz verwies auf eine fehlende Nummer, und `m_lookup` löste sie still auf den ersten Namen auf. Gefunden über die Marke `sci_codec.cpp:421` (dort jetzt beantwortet, ebenso in v91/v92/v93: `index` ist die Listenposition). Zufallsläufe: vorher 8 von 40 falsch, danach 0 von 60 je Format sci/si4/si5. **Zugbaum einer gestellten Stellung leer** (`db_tree.cpp`, `buildTree0`): ohne Grundstellung liefert `Game::currentLine` hpSig 0, und `HomePawns::isReachable(0, …)` ließ nur Partien mit 16 gezogenen Bauern durch. Jetzt ohne Heimbauern wie `SearchBoard`. **`::scidc::db::get eco` mit Variante** (`tcl_database.cpp`): las die Datenbank nur bei `objc == 4`; `save-replace.tcl` übergibt die Variante, die Abfrage scheiterte ohne Meldung. **Leerraum unter der letzten Zeile der Partienliste** (`app-database.tcl`, `AlignList`/`InitList`): das „+1“ aus b2 war **nicht** richtig begründet – der Rand des Notizbuchs ist je Theme 1–4 px, gemessen wird jetzt `winfo y` der Liste plus `notebookBorderwidth` (unterer Rand in allen vier Themes gleich der Randbreite). Lücke vorher 0/18/16/17 px (default/darkmode/clam/alt), jetzt 0. **Gemessen ohne Änderung**: Export zwischen sci/si4/si5 (und nach PGN mit `Flag_Use_UTF8`) hält Umlaute und Sonderzeichen in Namen, Ort, Turnier und Kommentar – die Quellkodierung braucht der Consumer nicht (`db_database.cpp`, Marken beantwortet). Mindesthöhe im Layout „unten“: bei sichtbarer Liste 64 px, die 49 entstehen nur vor dem Abbilden. Whats-New für b2 nachgetragen, die Aussage zum Kompaktieren aus b1 berichtigt. Lage 3: `TestNamensbasisUmbenennen.test_namen_tauschen_bei_gleicher_anzahl`, `TestZugbaumGestellt`, `TestEcoAbfrage`, `TestListenAusrichtung` – alle am alten Stand rot.

- **b2** – Paket 21. **Mindestbreite der Partienliste nach Theme-Wechsel**: im Layout „rechts“ rechnete `scrolledtable::TableMinSize` die *tatsächliche* Breite der Bildlaufleiste hinzu; das Ereignis kommt aber, bevor der Geometriemanager die Breite des neuen Themes (13/15/16 px) gesetzt hat – die Mindestbreite hing einen Wechsel hinterher (gemessen: nach alt 591 statt 592). Jetzt `winfo reqwidth`. Der Zweig „unten“ bleibt bei `winfo height`: in der Prüfinstanz ist die Liste nicht abgebildet, die angeforderte Höhe hätte die Mindesthöhe von 49 auf 64 gehoben, ohne dass sich das am sichtbaren Fenster belegen ließ. Lage 3 `TestListenMindestbreite`, am alten Stand rot. **Gemessen, ohne Änderung**: nicht mehr benutzte Namen (seit b1 mit Häufigkeit 0 in `.sn3`/`.sn4`) zählen nicht als Spieler und überstehen das Wiederöffnen folgenlos; Kompaktieren wird für SI3/SI4 nicht angeboten und täte ohne gelöschte Partien nichts (`compact?` = 0). `app-database.tcl` „+1 any border“: die Höhe der Liste springt in ganzen Zeilen (567/586/605 bei 19 px), keine Zeile wird angeschnitten. `comment.tcl` „+40, why?“: Werkzeugleisten packen sich erst bei `<Map>`, die Formatleiste fehlt beim Setzen der Mindestgröße (210 statt 243 px); ein zweites `update idletasks` hilft nicht. `move.tcl` `<<MenuUnpost>>`: kommt aus dem eigenen `::tk::MenuUnpost` (`contrib/tkmenu.tcl`), Escape und Schließen lösen es unter Tk 9.0.4 aus. **Beantwortet aus dem Quelltext**: `si3_consumer.cpp` – Figurinen bei UTF-8, sonst englische Buchstaben; die Phrase ist mehrsprachig.

- **b1** – Paket 20. **SI3/SI4: Umbenennen beschädigte die Namensdatei**: `NameList::update` gab die Nummer eines nicht mehr benutzten Namens frei – mit der Nummer der Namensbasis (`entry->id()`) statt der Dateinummer (`Node::id`), die nach dem ersten `renumber()` auseinanderfallen. „Anna“ aus Partie 0 entfernen, dann in Partie 1 statt „Cleo“ eintragen: Anna und Dora trugen in der `.sn4` dieselbe Nummer, nach dem Wiederöffnen las Partie 1 „Dora Dora“; zufällige Folgen endeten am alten Stand nach 15 Schritten in `adjustListSize`. Eine Reparatur der Freigabe allein reichte nicht (Zusicherung in `writeNamebase` nach 30 Schritten), denn `updateCharacteristics` schreibt nur den einen Indexeintrag. Jetzt bleiben Dateinummern fest, ein unbenutzter Name steht mit Häufigkeit 0 bis zum Kompaktieren in der Datei (wie bei Scid; die Spielerzahl nach dem Öffnen bleibt gleich, gemessen). 43 Zufallsfolgen à 60 Schritte über SI3/SI4 fehlerfrei. Lage 3 `TestNamensbasisUmbenennen`, am alten Stand rot (SI5 grün als Gegenprobe). **Variante einfügen nur vor dem ersten Zug**: der PGN-Leser rief im Variantenmodus `startGame(tags, idn)` mit `idn = Standard` und setzte das Brett des `VarConsumer` auf die Grundstellung zurück – nach `1. e4` war „1... c5“ ein „illegal move“. Und das statische `isValidVariation` reichte Untervarianten `variation(i)->next()` statt `variation(i)` weiter; jede Variante mit eigener Untervariante scheiterte an `M_ASSERT(node->atLineStart())`. Lage 3 `TestVarianteEinfuegen`, beide Teile am alten Stand getrennt rot. **Edit-Schlüssel**: `setPosition` („XXX correct“) trifft alle Schlüssel, die die Navigation erzeugt (gemessen gegen die FEN); `findPosition`/`isValidKey` ließ aber Zugnummern unter dem Anfang einer Variante durch, und `go trykey` warf dann, statt stehenzubleiben. Dazu prüft `setPosition` die Untervariantennummer selbst. Lage 3 `TestSchluesselSprung`, am alten Stand rot. **Tote Kette entfernt**: `TableLayout` mit dem doppelten `ChangeLayout` („its a trick“) hing an `<<TableLayout>>`, dessen einziger Auslöser an einer auskommentierten Bindung hing – bei Theme-Wechseln nie aufgerufen, gemessen. **Beantwortet**: `VarConsumer::sendMove` (zweite Linie hinter dem Leser), ECO-Statistik nur für Normalschach (`m_eco` stammt aus der Tabelle der Datenbankvariante), BPGN-Symbol = PGN-Symbol.

## 26.12.08

- **b6** – Paket 19. **Partiebrowser meldete `gameData` nie ab**: jede geöffnete Ansicht blieb nach dem Schließen bei der Datenbank angemeldet (gemessen über die Warnung von `::scidc::db::unsubscribe`); die auskommentierte Abmeldung von `board`/`pgn` ist dagegen unnötig – `::scidc::game::release` nimmt die Partie samt Rückruf-Objekt weg. Lage 3 `TestBrowserAbmeldung`, am alten Stand rot. **Spaltenbreiten der `tlistbox` folgen der Schrift**: Breiten in Zeichen wurden nur beim Anlegen umgerechnet; nach einer Schriftvergrößerung im laufenden Programm passte „2850“ nicht mehr in die Elo-Spalte des wiederverwendeten Speicherdialogs (44 px Text, 41 px Spalte). `FontChanged` rechnet bei `<<TkWorldChanged>>` nach. Lage 3 `TestListenSpaltenbreite`, am alten Stand rot. **Altlasten**: die Hülle um `::table::setOptions` in `end.tcl` entfernt (alle Aufrufer und geschriebenen Optionsdateien übergeben zwei Argumente; ein echter Block aus einer Kopie der Benutzerdatei läuft ohne sie), `scrolledtable::loadOptions` rief `table::loadOptions` mit einem überzähligen Argument (ohne Aufrufer). Die drei Schriften-Wächter in `fonts.tcl` bleiben – unter Tk 9 nicht ausgelöst, auch nicht mit unbekannter Familie. **Beantwortet**: `tcl_misc.cpp` Bughouse-Tags (der SCI-Encoder schreibt nur Tags bis `tag::LastTag`, in der Auswahl lägen sie wirkungslos), `app-pgn.tcl` `-marks` bei `clear` (Marken wachsen nicht an, gemessen).
- **b5** – Paket 18. **„URL öffnen“ im Turnier-Kontextmenü**: `eventtable::GetSite` las Element 0 von `eventInfo` – den Turniernamen, nicht den Ort –, der Eintrag erschien deshalb nie; aus Partieleiste und Browser kommt eine Partie, die als Zeile der Turnierliste gelesen wurde (jetzt wie `crosstable::open` über `gameNumber`). Lage 3 `TestTurnierUrl`, am alten Stand rot. **Exportmeldungen begrenzt**: `exportGames` meldete nach 40 ungültigen Runden für *jede* weitere Partie „maximal warning count exceeded“, obwohl der Text verspricht, dass keine mehr kommen; `tcl::Log` begrenzt die Fehler je Partie (`GameTooLong`, `UnsupportedVariant`, `DecodingFailed`) je Art auf 40 plus eine Grenzmeldung, wie der PGN-Leser – dieser Teil ist nicht am Programm ausgelöst (keiner der drei Fehler ließ sich mit einer Probedatei erzeugen). Gemessen: das Protokollfeld läuft nicht über, eine Zeile kostet gleichbleibend etwa 1,6 ms und 0,8 KB. **Exportdialog bot „Scid“ für Crazyhouse & Co. an** – SI3/4/5 nehmen nur Normal und Three-Check auf, der Export endete mit einer Vorbedingungsverletzung (`db_database.cpp:207`). Lage 3 `TestExportProtokoll` (zwei Fälle, beide am alten Stand rot). **Beantwortet**: Tooltip-`hide` vor `show` in `player-card.tcl`/`crosstable.tcl` (ohne bleibt der alte Text bis zum Ablauf der Verzögerung stehen, gemessen), `export.tcl` „verifymcd“ (fsbox nimmt `ValidateFile`), `app-tree.tcl` (Befund aus b3), `player-dict.tcl` Trophäen (Merkmal samt Daten fehlt). `comment.tcl` `Init`: tote Schleife entfernt – `info exists Vars(widget:text:$l).text` fragt eine Skalarvariable ab, der Rumpf lief nie und war auch nicht nötig.
- **b4** – Paket 17. **Engine-Kommentare als Zuginformation**: Arena/Winboard-Kommentare der Form „+0.31/15 12s“ (Bewertung/Tiefe, optional Zeit; auch „+M5/20“, „-0.40/14“, nach einem Text wie „Draw accepted“) werden beim Einlesen zu Bewertung und Zeit (`MoveInfoSet::extractFromComment`, `matchEngineEvaluation`); eine Zahl ohne zwei Nachkommastellen („+1/2 reicht“, „+0.5/10“) bleibt Kommentar. **PGN-Export schrieb leere `{}`**: Zeilen der Zeittabelle führen für jede Zuginformationsart einen Platz, `writeMoveInfo` schrieb auch die leeren. Lage 3 `TestEngineKommentare`, am alten Stand rot (auch mit nur einem der beiden Fixe). **TWM**: `Node::unfloat` setzte „fullscreen“ nur am Metarahmen zurück, `set!` setzt es aber am Rahmen darin – der angedockte Rahmen behielt es, es ging ins Layout und kam beim nächsten Abdocken wieder mit; `unfloat` nimmt jetzt auch die Einträge aus der Attributliste, `removeAttr` gibt den Wert frei (Referenz blieb hängen). Lage 3 `TestTwmAndocken`, am alten Stand rot; `tk_twm.cpp` „XXX may not contain actual value“ damit beantwortet. **Beantwortet**: `app-twm.tcl` `workArea` (der frühe Wert gilt nur für den ersten Aufbau eines verborgenen Reiters, `updateDimen` fragt nach), `app-pgn.tcl` Hervorhebung in der Zusammenführen-Vorschau (bewusst aus). Eine ausdrücklich gesetzte `EventCountry` wird nicht berichtigt (`TagSet::add` überschreibt Benutzerwerte nicht) – so gewollt.
- **b3** – Paket 16. **Zugbaum „In Varianten suchen“** aus dem Kontextmenü genommen (der Knopf war schon abgeschaltet, `app-tree.tcl:446`): gemessen findet die Suche mit der Option nichts zusätzlich – die Decoder brechen ab, sobald die Bauernstruktur der Hauptvariante die Stellung nicht mehr erreicht (`sci_decoder.cpp`, `findExactPosition`), und `buildTree518` filtert vorher über die Signatur der Hauptvariante und übergeht Partien mit eigener Ausgangsstellung. `DoSearch` setzt die Option auf 0, damit ein alter Wert aus `options.dat` nicht wirkt. **`Site::searchSite` wortweise**: die längste bekannte Wortfolge gewinnt, „Ulaanbaatar Open MON“ wird beim Einlesen zu MGL berichtigt; Lage 3 `TestOrtUndLand`, am alten Stand rot. **Beantwortet**: `db_pgn_writer.cpp:730` (Nicht-Standard-NAGs – Umlauf verlustfrei, Lage 3 `TestNagUmlauf`), `app_uci_engine.cpp:1454` (kein `ucinewgame` bei `setoption`, an Stockfish gemessen). Whats-New: 19 Fehlerbehebungen aus „Neue Funktionen“ nach „Behobene Fehler“, der Export-Eintrag nach „Entfernte Funktionen“.
- **b2** – Paket 15. **Partietext-Einstellungen ohne Partie im Editor**: `ConfigureEditor` sprang nach dem Schließen zu einem Zug der Partie `-1` (`can't read "Vars(successor:-1)"`, Applikationsfehler); Lage 3 `TestEditorOhnePartie`, am alten Stand rot. **`::scidc::view::search`**: die Abfrageköpfe AND/OR/REMOVE/RESET/NULL scheiterten ohne Meldung (jetzt „not implemented“; die Oberfläche schickt sie nie), `NOT` reichte eine ungültige Unterabfrage als Nullzeiger an `SearchOpNot` (Vorbedingung `db_search.cpp:47`); Lage 3 `TestSuchabfrage`, am alten Stand rot. **`TkRangeListTruncateAtFront`** ließ alles stehen, wenn jeder Bereich unter der Grenze lag; Lage 2 nimmt die Funktion in die Zufallsprobe auf. **`db_guess.cpp:1374`** beantwortet, durch vollständiges Lösen von KPK: weder „+ 2“ noch „+ 1“ ist sicher (356 gewonnene Stellungen als Remis erklärt, die Regel übergeht die Quadratregel); der Erkenner steht ohnehin unter `#if 0`. `sq::isAdjacent` lieferte das Gegenteil (`distance > 1`), einziger Nutzer ist dieser Erkenner. Whats-New: die Einträge zu Importprotokoll und Kommentar-Editor (b9/b10 von 26.12.07) stehen jetzt unter „Behobene Fehler“.
- **b1** – Importdialog fuer PGN-Partien oeffnet wieder: `import.tcl` setzte die Eintraege von `::log::colors` roh als Farbe ein, seit dem Nachtmodus-Umbau steht dort der Schluessel `log,foreground`; `tcombobox` liefert fuer `current` ohne Auswahl wieder -1 statt Tk 9s "" und nimmt `current -1` an. Neue Lage-3-Klasse `TestDialoge` oeffnet 30 Dialoge und misst dort die Tcl-9-Namensaufloesung; der Scan liegt jetzt als `SKRIPTSCAN` gemeinsam vor und erfasst auch `wm protocol`, Text- und Canvas-Bindungen. `T_Macros.cpp:97` beantwortet (Datenbankwerte sind TextToken, kein Rekursionsweg). Dazu `merge.tcl`: die `<Destroy>`-Bindung des Abbrechen-Knopfs ersetzte die von `dialogButtons`, deren Schreibspur auf `::widget::mc::Label(cancel)` blieb stehen -- nach dem Schliessen des Zusammenfuehren-Dialogs scheiterte jeder Sprachwechsel. `TestDialoge` wechselt am Ende die Sprache. Dazu ein Absturz im Text-Widget (`assertion failed: (r - 1)->high + 1 < r->low`, tkRangeList.c:68), schon in b11: Partietext-Einstellungen schliessen oder mit einer Partie im Editor zweimal die Sprache wechseln beendete das Programm. `TkRangeListDelete` verschmolz einen nach unten verschobenen Bereich nicht mit seinem Vorgaenger (`{1,3}{6,8}` ohne 4..5 ergab `{1,3}{4,6}`) und kuerzte einen angeschnittenen Bereich auf eine Zahl; neu geschrieben. `TkRangeListAdd` verlor den oberen Teil eines Bereichs, der vor einem vorhandenen beginnt und ueber ihn hinausreicht. Lage 2: `t_range_list.cpp` (feste Faelle und Zufallsvergleich gegen ein Mengenmodell, am alten Stand rot); Lage 3 wechselt die Sprache mit offener Partie und schliesst die Partietext-Einstellungen. Ausserdem `ecotable.tcl`: der ECO-Auswahldialog hatte kein `WM_DELETE_WINDOW`, der Fensterknopf zerstoerte ihn, und `tkwait variable` kehrte nie zurueck. `TestDialoge` schliesst wie der Benutzer (Fensterknopf, sonst Knopf der Meldung) und verlangt, dass danach keine Ereignisschleife mehr wartet.

## 26.12.07

- **b11** – Tcl-9-Namenspruefung (Lage 3 TestSymbolverweise) schliesst die Luecke aus b10: Zugriffe ohne $ ([set a::b], info exists, array names/get/size/exists, auch mit veraenderlichem Ende a::b::$x), Schreibzugriffe (Elternnamensraum muss existieren) und Skripte ausserhalb von Prozeduren (Bindungen aller Bindtags, -command & Co., Menueeintraege, after; -variable/-textvariable/-listvariable global). Ein Fund: ::application::database::LogCopyDb fragte "info exists import::mc::$code" (unter Tcl 9 immer 0) - die Prozedur hat aber keinen Aufrufer (benutzt wird die gleichnamige in database-switcher.tcl, die korrekt ist), sie ist entfernt
- **b10** – Pruefung auf Tcl-9-Namensaufloesung auf alle relativ qualifizierten Variablen ausgeweitet (Lage 3 TestSymbolverweise, mit namespace origin fuer importierte Prozeduren; Befehle fallen unter Tcl 9.0.4 weiterhin auf :: zurueck, nachgemessen). Zwei weitere Funde behoben: ::import::makeLog las $mc::VariantName statt ::mc:: (Importprotokoll mit Partienummer brach ab), ::font::installChessBaseFonts las den nirgends definierten Text CannotCreateDirectory (jetzt in fonts.tcl, english.tcl, deutsch.tcl)
- **b9** – Kommentareditor oeffnet wieder: comment.tcl las $icon::iconClear/iconReset/16x16::blackPawn, und Tcl 9 loest relativ qualifizierte Namen nur noch im aktuellen Namensraum auf (::comment::icon, ohne diese Symbole), Tcl 8 fiel noch auf ::icon zurueck - der Editor brach beim Oeffnen ab. Ebenso das Konfigurationsmenue der Partieleiste (gamebar.tcl, icon::16x16::none). Gefunden mit einem Lauf ueber alle Prozedurrumpfe der laufenden Instanz, der als Lage-3-Fall bleibt. Dazu: Einfuegen in den Kommentar erkennt Emoticons (wie das Laden), und ein Emoticon am Anfang/Ende kostet in DumpToComment nicht mehr das Leerzeichen daneben ("gut :-)" wurde "gut:-)"). Und: nach einem Dialog mit Hilfe-Knopf (Kommentareditor, Startstellung) scheiterte jeder Sprachwechsel mit "variable is array" - ::mc::SetStripped las bei einer Schreibspur auf ein Feldelement nur den Feldnamen
- **b8** – Stellung wird auch in Varianten gefunden: Game::goToPosition (Partie an einer Stellung oeffnen, ::scidc::game::go position) suchte nur in der Hauptvariante und blieb sonst am Partieende stehen. Jetzt nach der Hauptvariante alle Varianten der Tiefe nach (Deckel 300 wie MaxVariationLevel); die Hauptvariante bleibt bevorzugt, ohne Treffer steht die Partie wie bisher am Ende. Lage 3 mit Gegenprobe
- **b7** – Speichern meldet ein gescheitertes Umbenennen: sys::file::rename gab den Fehler von Tcl_FSRenameFile nicht zurueck. Danach meldete das PGN-Speichern "Updated", obwohl die Datei unveraendert war (die Daten lagen nur in der .part-Datei), und eine SCI/SI3/SI4/SI5-Datenbank schloss still mit veralteter Namensdatei und liess sich nicht mehr oeffnen. Jetzt kommt ein IO-Fehler, die Zwischendatei wird entfernt, die Datenbank bleibt offen und das naechste Schliessen schreibt die Namen erneut (das Modified-Flag war schon vor dem Umbenennen geloescht). Umbenennen einer Datenbank stellt bei einem Fehler die schon umbenannten Dateien zurueck. Vor dem Umbenennen wird die Zwischendatei mit fsync geschrieben (gemessen: 30000 Partien, Import und Speichern ohne messbaren Unterschied). Die zwei TODO-Marken zur Transaktion in app_application.cpp durch die Schreibreihenfolge ersetzt
- **b6** – Strg+A waehlt in Eingabe-, Text-, Spin-, Kombinationsfeldern und Listen alles aus (mit und ohne Umschalt): in theme.tcl aus <<LineStart>>/<<SelectLineStart>> genommen und auf <<SelectAll>> gelegt. Vorher sprang es nach Tk-Vorgabe an den Zeilenanfang; Pos1 tut das weiterhin
- **b5** – Spielerlexikon: Programme werden auch unter "Comp <Name>" gefunden (ChessBase-Schreibweise); gesucht wird ohne Praefix, gespeichert bleibt der Name wie gelesen, Namen mit Komma bleiben unberuehrt. Vorher wurde aus dem ganzen Namen der Kurzname "Comp" gebildet, und "Comp Fritz 6" blieb ohne Lexikoneintrag
- **b4** – Zusammenfuehren-Ansicht: Hintergruende eingefuegter und geaenderter Zuege aus colors.tcl (pgn,background:inserted/changed), mit eigenen Nachtwerten. Vorher #c0ffc0/#c0c0ff fest in pgn-setup.tcl; im Nachtmodus stand heller Text #bbbbbb darauf, Kontrast 1,67 bzw. 1,12 (gemessen), jetzt 5,11 bzw. 6,15
- **b3** – Exportdialog: fuenf nie angezeigte Texte entfernt (::export::mc::NoGamesCopied und die Optionstexte zu PlyCount, Termination, Mode und TimeMode, die in Fields(pgn) fehlen), aus export.tcl und beiden Sprachdateien. Die Flag-Tabelle bleibt, sie ist an die Bits von db::PgnWriter gebunden
- **b2** – PGN-Leser: ein Backslash im Tag-Wert (ausser vor ") behaelt das folgende Zeichen. Vorher wurde statt des Zeichens ein Backslash zurueckgestellt, und der Rest des Werts bis zum Anfuehrungszeichen wurde zu Backslashes (aus "a \\input b" wurde "a " und acht Backslashes)
- **b1** – Spieler-Steckbrief und Kreuztabelle: xhtml.eXt schreibt einen HTML5-Kopf (Doctype, lang, meta charset, Erzeuger Scidc). Vorher XHTML 1.0 mit XML-Prolog, xml:lang fest auf en, Autor Scidb, Erzeuger scidb.sourceforge.net und ein von dort geladenes Symbol – eine gespeicherte Kreuztabelle fragte im Browser also eine fremde Seite an. Darstellung in Tkhtml3 vor/nach gemessen gleich (Modus kommt aus -mode, nicht aus dem Doctype). Als HTML speichern: </head> ging verloren (durch den Flaggen-Stil ersetzt statt ergaenzt), crosstable.css blieb ein relativer Verweis ins Leere und steht jetzt in der Datei

## 26.12.06

- **b39** – Spieler-Steckbrief und Kreuztabelle: Spieler-, Turnier- und Ortsnamen sowie Lexikoneintraege gehen HTML-maskiert in die Ausgabe (util::misc::html::escape), der Titel wird zusaetzlich fuer den TeXt-Tokenizer maskiert (::util::texText). Vorher stand Markup aus Namen als HTML in der Ausgabe (in einer gespeicherten Kreuztabelle also auch Skript), eine } im Namen leerte die Ausgabe, und Makros im Namen wurden ausgefuehrt. Dazu: % im Spielernamen zerlegte die bind-Skripte des Steckbriefs, der Fehlerdialog hielt das Programm an; libTeXt \\input dereferenzierte bei Dateinamen mit .eXt-Endung einen leeren Zeiger
- **b38** – HTML-, LaTeX- und PDF-Export entfernt (im Dialog nur Attrappen): Exportdialog bietet Scidb, Scid und PGN; entfallen sind ::scidc::game::print und ::scidc::view::print, Application::printGame, View::printGames, die Document-, LaTeX-, HTML- und PDF-Writer, format::LaTeX, libharu und latex-skak.eXt. Dabei behoben: die Sprachwahl im Kommentarreiter kam beim Export nicht an (Keine Kommentare und Alle Sprachen ohne Wirkung, Liste aus Values(tex,...) gelesen; fuer eine einzelne Partie wurden immer alle Sprachen exportiert)
- **b37** – Partie wurde geaendert: Warnung nur noch, wenn sich die Zuege unterscheiden; abweichende Kopfdaten (z.B. von einem anderen Programm geaendert) laden die Partie ohne Warnung neu
- **b36** – Partie speichern oeffnet die inzwischen geschlossene Datenbank der Partie wieder (sci/si3/si4/si5, ohne Wechsel dorthin), statt sie in die aktuelle Datenbank anzufuegen
- **b35** – Ukrainische Figurenbuchstaben: fehlendes Leerzeichen machte aus Dame und Turm ein Element (Turm als lateinisches T); Import und Notation griffen daneben. Marke in comment.tcl durch Kommentar ersetzt
- **b34** – Engine-Verwaltung fragt nach, bevor sie bei einer schon eingetragenen Engine Autor, E-Mail, Land, Elo, CCRL oder URL ersetzt; eine nicht ermittelte Elo/CCRL (0) ueberschreibt keine bekannte mehr
- **b33** – Export in eine Scidb-Datenbank: `White/BlackRatingDiff` gehört jetzt zur Vorgabe der übernommenen Tags (TODO in `export.tcl`). Die Wertungsänderung gehört bei Online-Partien zum Datensatz und ging sonst verloren, sofern man sie nicht von Hand ankreuzte. Lage 3 prüft es, gegengeprobt
- **b32** – Dateidialog, Dateiinfo (mittlere Maustaste): Für Datenbanken fehlten Partienzahl, Beschreibung und Variante – eine Schleife über die zugehörigen Dateien überschrieb `$ext` mit einer Endung ohne Punkt, der Zweig für Datenbanken traf daher nie. Dieselbe Schleife prüfte den Schreibschutz immer wieder an derselben Datei. Jetzt zählen Größe und Schreibschutz über alle Dateien der Datenbank (.sci/.scg/.scn usw., TODO in `fileselectionbox.tcl`). Lage 3 prüft es, gegengeprobt
- **b31** – Fix: Schloss man die aktuelle Datenbank, solange der Datenbank-Reiter seit dem Start nie zu sehen war (z.B. über das Menü vom Brett aus), blieb im Datenbank-Umschalter keine Datenbank ausgewählt. Danach scheiterte jedes `current?`, und der nächste Sprachwechsel brachte einen Fehlerdialog. Ursache: `Vars(subset)` entsteht erst in `LayoutSwitcher`, wenn der Umschalter Platz hat; `DeleteBase` nahm daraus den Nachfolger. Rückfall ist jetzt die Ablage (ID 0). Gefunden, weil der Test zu b30 in der Prüfinstanz genau diesen Fall erzeugte. Lage 3 prüft es, gegengeprobt
- **b30** – Partienliste: Die Spalte „Zugfolge“ sortiert jetzt nach der Klassifikation, wie die ECO-Spalte. Bisher sortierte sie nach der Ausgangsstellung – bei Partien aus der Grundstellung überall dieselbe, die Reihenfolge blieb also die der Datei (TODO in `db_selector.cpp`). Lage 3 prüft es, gegengeprobt
- **b29** – Fix: Scheiterte das Speichern einer Partie (z.B. mehr als 1023 Halbzüge in eine SI3/SI4-Datenbank, `GameTooLong`), ging die Meldung verloren, und das Schließen der Zieldatenbank lief danach in eine Zusicherung. Zwei Stellen: `cmdSave` (`tcl_game.cpp`) baute seinen Protokoll-Rückruf aus den Wertungsarten (`objv[4]/[5]`) statt aus `<log-cmd> <log-arg>` und rief so den Befehl „Elo“ auf; `Application::saveGame` verknüpfte die Partie auch bei einem Fehlschlag mit der Zieldatenbank, bei leerer Datenbank mit Index −1. Gefunden beim Sichten der Marke „check tags“ (TODO-Liste Paket 5), die selbst nur einen Kommentar braucht: die Oberfläche prüft die Tags vorher. Lage 3 prüft es, beide Stellen gegengeprobt
- **b28** – Datenbank-Umschalter: „Partien des aktuellen Filters“ im Kopiermenü (Datenbank auf eine andere ziehen) kopiert jetzt den Stellungsfilter der Partienliste und zeigt dessen Partienzahl. Bisher war der Eintrag immer gesperrt (Zahl fest 0) und sein Zweig leer. Neu ist `::application::database::games::filterView`, das die Ansicht des Filters liefert; Ansicht 0 trägt nie einen Filter. Nebenwirkung: „Alle Partien der Datenbank“ wird jetzt gesperrt, wenn sie nicht mehr Partien hat als die aktuelle Variante – vorher verglich die Bedingung mit der festen 0. Lage 3 prüft es, gegengeprobt
- **b27** – Leere Rümpfe aus Paket 3 der TODO-Liste entfernt: `app-variation.tcl` (661 Zeilen, nie gebaut, rief die nicht vorhandenen Befehle `::scidc::vars::*`), zwei nie aufgerufene `TableOptions` in `app-db-positions.tcl`, `TableMinSize` samt Bindung in `app-tree-games.tcl` (TWM-Fenster regeln ihre Mindestgröße über das Layout) und `Init` in `marks.tcl`. Damit ältere `options.dat` mit `::application::vars::Options` weiter lesbar bleiben, legt `end.tcl` den leeren Namensraum an – ohne ihn bräche das Einlesen der Optionen beim Start ab. Lage 3 prüft es, gegengeprobt
- **b26** – Fix: „Änderungen speichern“ einer PGN-Datei nach dem Löschen einer Partie endete mit einer Zusicherungsverletzung (Fehler aus Scidb r1531, gefunden beim Test zu b25). Zwei Stellen: `FileOffsets::get` ließ die Endmarke hinter der letzten Partie nicht zu, die `MultiBase::save` als Ende eines unveränderten Abschnitts liest; und `Application::save` verdichtete danach auch die leeren, schreibgeschützten Varianten-Datenbanken einer PGN-Datei. Die Datei war zu dem Zeitpunkt schon geschrieben, die Ansicht blieb aber auf dem alten Stand. Lage 3 prüft es, beide Stellen gegengeprobt
- **b25** – „Änderungen speichern“ einer PGN-Datei meldet jetzt, wenn ein anderes Programm sie seit dem Öffnen verändert hat; bisher wurde dann still nichts gespeichert (TODO in `app-database.tcl`)
- **b24** – **Hauptfenster blieb nach einem Layout mit Höchstbreite schmal** (gefunden an der offenen Frage „does this work with multi-screens?“ in `app-twm.tcl`). In `::application::twm::geometry` setzte der Zweig für eine fehlende Höchsthöhe `set maxwidth [winfo screenheight …]` statt `maxheight`. Gemessen auf 3840×1080: nach einem Layout mit Höchstbreite stand `wm maxsize` auf 1080×1050, das Fenster ließ sich nicht breiter als 1080 px ziehen – und das blieb so, weil `need:maxsize` danach bei jedem Layout denselben Zweig nimmt. Jetzt 904×1080 bzw. ohne Grenze 3840×1080. Die Frage selbst ist beantwortet: `winfo screenwidth` ist unter X11 die ganze Arbeitsfläche, als Obergrenze also unschädlich. Lage 3: `test_hoechstgroesse_des_hauptfensters`, am alten Stand rot.
- **b23** – **Schriftgröße mit Strg+Umschalt+Plus/Minus auf der Haupttastatur** (TODO-Marke „Ctrl-Shift-minus is not working on most keyboards“ in `application.tcl`). Mit gedrückter Umschalttaste liefert die Minus-Taste `underscore` (US und deutsch) und die Plus-Taste der deutschen Belegung `asterisk`; gebunden waren nur `minus`/`plus`, wirksam blieb allein der Ziffernblock. Nachgemessen mit erzeugten Tastendrücken über die Tastencodes dieses Rechners (35, 61 → nichts; 86, 82 → ±1). Jetzt zusätzlich `<Control-Shift-asterisk>` und `<Control-Shift-underscore>`. Kehrseite auf US-Belegung: Strg+Umschalt+8 vergrößert die Schrift ebenfalls. Lage 3: `test_schriftgroesse_mit_umschalt_tasten` (über Keysyms, weil Tastencodes von der Belegung abhängen), am alten Stand rot.
- **b22** – **Tastenleiste färbt beim Überfahren ein** (TODO-Marke „background not working; why?“ in `keybar.tcl`). Die Tastenleiste der Datums-, Ergebnis- und Geschlechtsfelder setzt beim Überfahren den Tkhtml-Zustand `hover` richtig; die CSS-Regel `:hover` (Spezifität 0,1,0) verlor aber gegen `kbd.key` (0,1,1), der Hintergrund blieb unverändert. Jetzt `kbd.key:hover`. Gemessen über `$node property background-color`: vorher `#45494d` mit und ohne Hover, jetzt `#5a5f63` beim Überfahren (Nachtschema). Lage 3: `test_tastenleiste_hover_hintergrund`, am alten Stand rot.
- **b21** – **Notbremse Alt+F11 greift wieder** (TODO-Marke „does this emergency handling work?“ in `start.tcl`). Nachgemessen: nein. Die Bindung, die einen hängenden Grab löst, hing an `.application`; bei einem Grab liegt der Fokus aber im modalen Dialog, und dessen bindtags enthalten `.application` nicht – nach Alt+F11 bestand der Grab weiter. Jetzt an `all`. Lage 3: `test_notbremse_alt_f11_loest_den_grab`, am alten Stand rot. Ob die Arbeitsfläche Alt+F11 vorher selbst abfängt, hängt vom Fenstermanager ab und ist nicht geprüft (der Test erzeugt das Ereignis in Tk).
- **b20** – **Hash-Auswahl der Engine: graue Zeile und Färbung berichtigt.** Die Liste der Hash-Größen steht jetzt in `::engine::HashSizes` (Paare {MB grau}) statt im Rumpf von `UseEngine`. Zwei Fehler: (1) die graue Zusatzzeile hinter der Obergrenze kam **immer**, weil `memAvail` in Bytes mit der letzten Stufe in MB verglichen wurde – auch über dem Höchstwert der Engine (eine Engine mit höchstens 1024 MB bekam 1536 MB angeboten). Jetzt ist sie die nächste Stufe über dem verfügbaren Speicher und erscheint nur, wenn der Speicher und nicht die Engine begrenzt. (2) Grau hieß „über `memFree`“ – unter Linux ohne den Dateicache, also viel zu früh (hier 7 GB frei gegen 22 GB verfügbar); innerhalb der Liste ist jetzt nichts mehr grau, denn ihre Obergrenze ist schon der verfügbare Speicher. Am Auswahldialog nachgemessen: 16 … 16384 MB, grau 24576. Lage 3: `test_hash_groessen_der_engine_auswahl`; eine Gegenprobe gibt es nicht, am alten Stand fehlt die Prozedur.
- **b19** – **Speicherdialog warnt bei Ländercode in unüblicher Form** (TODO-Marke in `save-replace.tcl`). Bei den Zusatz-Tags `WhiteTeamCountry`/`BlackTeamCountry` wurde ein Code, den `::scidc::misc::lookup countryCode` umsetzt (z.B. `DEU` → `GER`), still übernommen; jetzt kommt eine Warnung mit dem erwarteten Code, die sich wie die übrigen Warnungen übergehen lässt. Dabei zwei Fehler in derselben Prüfung behoben: die Warnung zur Zeitkontrolle zeigte wörtlich „InvalidTimeControl“ (es fehlte `$mc::`), und die Warnungen zu Zusatz-Tags nannten den Abschnitt des *letzten Feldes* der ersten Schleife statt „Zusatz-Tags“ (`$field` war dort ein Überbleibsel). Lage 3: `test_speicherdialog_warnt_bei_laendercode`, am alten Stand rot.
- **b18** – **Zip ohne PGN wird beim Hineinziehen abgewiesen** (TODO-Marke in `database-switcher.tcl`). `ParseUriFiles` nahm jedes `.zip` als Datenbank an; ein Archiv ohne PGN-Datei landete erst beim Öffnen in einem Fehler. Jetzt wird es wie eine fremde Endung in der Liste „abgewiesen“ gemeldet (`::scidc::misc::zipContent` liefert nur die `.pgn`-Einträge, Groß-/Kleinschreibung egal). Nebenbei baute `cmdZipContent` sein Ergebnis in einem Feld variabler Länge auf, das bei einem Archiv ohne PGN 0 lang war – undefiniert; jetzt als Tcl-Liste. Lage 3: `test_zip_ohne_pgn_wird_abgewiesen`, am alten Stand rot.
- **b17** – **`::game::new` prüft, ob die Datenbank offen ist** (TODO-Marke in `game.tcl`). Eine nicht (mehr) offene Datenbank lief bis `::scidc::db::get codec` und dort in die Zusicherung `Scidb->contains(database, variant)`. Jetzt endet der Aufruf mit −1 wie ein gescheitertes Laden. Alle heutigen Aufrufer reichen offene Datenbanken weiter; es ist eine Absicherung, kein beobachteter Fehler. Lage 3: `test_partie_aus_geschlossener_datenbank`, am alten Stand rot.
- **b16** – **Speichern der Partiedaten meldet Fehler** (TODO-Marke in `app_cursor.cpp`). `app::Cursor::updateCharacteristics` verwarf den `save::State` von `Application::updateCharacteristics`; `::scidc::db::update` – benutzt vom Dialog „Partiedaten ändern“, wenn nur die Kopfdaten gespeichert werden – lieferte nichts zurück. Scheiterte das (zu viele Spieler-, Turnier-, Orts- oder Rundennamen), schloss der Dialog ohne Hinweis. Jetzt liefert der Befehl 0/1, nimmt wie `::scidc::game::save` optional einen Protokoll-Rückruf und meldet den Grund dort; `save-replace.tcl` zeigt dann „Speichern der Partie fehlgeschlagen“ wie im vollen Speicherpfad. Lage 3: `test_eigenschaften_speichern_meldet_ergebnis` (Erfolg samt geändertem Event und Argumentprüfung). Den Fehlerfall selbst erreicht man nur über volle Namenstabellen; er ist nicht nachgestellt, und die Gegenprobe ist nicht gefahren – am alten Stand gab der Befehl schlicht kein Ergebnis.
- **b15** – **Verfügbarer Speicher aus `MemAvailable`** (TODO-Marke in `sys_info.cpp`). `sys::info::memAvail` – Obergrenze der Hash-Auswahl in der Motorenverwaltung – rechnet unter Linux nicht mehr selbst `MemFree + Cached + Buffers`, sondern nimmt die Schätzung des Kerns (seit 3.14); die alte Summe bleibt Rückfall. Dabei fielen drei Fehler in `readProcInfo` auf: es las nur die ersten 1024 Bytes (`CommitLimit` steht weiter hinten, die vorgesehene Begrenzung griff also nie), ließ die Datei offen und hielt einen Wert 0 („Buffers: 0 kB“) für einen Fehler, worauf `memAvail` −1 lieferte. Jetzt zeilenweise mit Namensvergleich am Zeilenanfang. Gemessen: 23,1 GB gegen 22,8 GB des Kerns, vorher 21,7 GB. Lage 3: `test_verfuegbarer_speicher_aus_memavailable`, am alten Stand rot.
- **b14** – **Sprung zur Partienummer meldet Fehler** (zwei TODO-Marken in `app-db-games.tcl`). Das Feld „Partiennummer“ der Partienliste tat bei einer unbekannten Nummer und bei einer Eingabe, die keine Zahl ist, bisher gar nichts. Jetzt kommt „Partie Nr. %s ist in dieser Liste nicht enthalten.“ – auch für eine Partie, die der Filter ausblendet, denn `gameIndex` liefert dann ebenfalls −1 – bzw. „Bitte eine Partienummer eingeben.“; eine leere Eingabe bleibt still. Lage 3: `test_sprung_zur_partienummer_meldet_fehler`, am alten Stand rot.
- **b13** – **Die Brettkonfiguration folgt der Fenstergröße.** Die Vorschau füllt jetzt auch die Höhe des Reiters (`grid rowconfigure $top 1 -weight 1`), ebenso die Themenliste (das Gewicht lag auf der leeren Zeile 1 statt auf der Liste). Die Feldgröße der Vorschau wurde in `DrawBoard` einmal festgelegt und nur je verkleinert; jetzt rechnet `FitSquareSize` sie aus Breite und Höhe (30–256 px), und `ConfigureBoard` baut die Vorschau über `RebuildBoard` neu, sobald sie sich ändert. Die alte Größe wird dabei freigegeben (`unregisterSize`), ebenso beim Schließen – vorher blieb die Registrierung liegen. Die um 50 ms verzögerte Figurenberechnung prüft jetzt, ob ihre Größe noch gilt (`SetupPreviewPieces`); sonst traf sie freigegebene Bilder, und der Fehlerdialog hielt das Programm an. Als eigenes Fenster ist der Dialog auch in der Höhe veränderbar. Lage 3: `test_brettkonfiguration_folgt_der_fenstergroesse`, die Gegenprobe ohne `SetupPreviewPieces` ist rot.
- **b12** – **Offene Reiter werden gemerkt.** `WriteTabOptions` (über `::options::hookWriter`, läuft in `prepareExit`, solange die Reiter noch bestehen) hält in `::application::TabOptions` fest, welche Dialog-Reiter offen sind und welcher vorn war, bei der Hilfe samt Seite. `RestoreTabs` öffnet sie in `Startup2` wieder, jeder in einem `catch`, damit ein Dialog, der nicht mehr aufgeht, den Start nicht aufhält; Schließen führt danach zum Startreiter. Den vorderen Reiter wählt der Start nur, wenn er sonst auf „Information“ landen würde – eine wiederhergestellte Partie behält das Brett. Gemerkt wird, was in `ReopenTab` steht. Schalter unter Einstellungen → „Geöffnete Reiter merken“ (`TabOptions(remember)`, Vorgabe an); aus, wird nichts geschrieben und nichts geöffnet. Über einen echten Neustart in beiden Stellungen nachgemessen; Lage 3: `test_reiter_merken`.
- **b11** – **PGN-Export-Einstellungen als Reiter**, wenn sie aus dem Menü „Einstellungen“ kommen (`::menu::setupPgnOptions .application`): kein grab, kein `tkwait`, erneutes Öffnen wählt den Reiter. Aus dem Speichern-Dialog (`app-database.tcl`) bleiben sie ein modaler Dialog über diesem. Reitertitel über `PgnOptionsTitle`, damit er dem Sprachwechsel folgt. Lage 3: in `test_menuedialoge_sind_reiter` aufgenommen; am alten Stand blockiert der modale Dialog die Instanz.
- **b10** – **Das Protokoll ist ein Reiter** (Menü und Strg+L). Anders als die übrigen Reiter wird es beim Schließen nicht zerstört, sondern nur ausgehängt – sein Inhalt bleibt, wie vorher beim versteckten Fenster. Dafür kennt `::application::embedDialog` jetzt `-closecmd` und hängt einen schon ausgehängten Reiter ohne `wm`-Aufrufe wieder ein; das neue `::application::releaseDialog` hängt aus und kehrt zum vorigen Reiter zurück. Die Bindungen an den Reiter werden nur einmal gesetzt. Eine Warnung oder ein Fehler holt den Reiter wie früher das Fenster nach vorn; nur vor dem Aufbau des Hauptfensters bleibt das Protokoll ein Fenster. Das `-setgrid` des Textes ist entfallen: als Reiter hätte es das Hauptfenster auf Zeichenzellen gerastet. Lage 3: `test_protokoll_als_reiter`, am alten Stand rot.
- **b9** – **HTML-Ansichten scrollen wieder mit dem Mausrad** (gemeldet an „Über Scidc“ → Beteiligte; ebenso betroffen die Hilfe und die Startseite). `tcl/widgets/html.tcl` band unter X11 nur `<ButtonPress-4>`/`<ButtonPress-5>`; Tk 9 meldet das Rad dort aber als `<MouseWheel>` mit %D = ±120 (wie schon in `::widget::bindMouseWheel` vermerkt). Die Bindung der Klasse `Html` geht jetzt über `<MouseWheel>` (5 Zeilen je Rastung, mit Umschalt waagerecht). Nebenbei kam unter win32 der Ausdruck in Klammern als Text an. Die übrigen Seiten des Dialogs sind Text-Widgets mit Tks eigener Bindung und waren nie betroffen. Lage 3: `test_html_mausrad`, am alten Stand rot.
- **b8** – **Die Hilfe ist ein Reiter**, wenn sie aus dem Hauptfenster kommt (Menü, F1, Verweise der Startseite, Mustersuche der Listen): `help::open` hängt `.application.help` über `::application::embedDialog` ein. Aus einem eigenen Dialogfenster heraus (`-parent` mit anderem toplevel: Kommentar-Editor, Partiebrowser, Brettaufstellung …) bleibt sie das Fenster `.help` neben diesem Dialog; ein schon offenes wird in beiden Fällen nur vorgeholt. Fenstergeometrie, `wm minsize` und Titel werden im Reiter übergangen.

  **Tastenbindungen im Reiter:** Die Hilfe bindet Alt+Pfeile, Strg+Auf/Ab, Strg+R, Strg+Plus/Minus, Rechtsklick und FocusIn/Out an `$dlg`. Ein Reiter ist kein toplevel mehr, die Kinder führen `$dlg` dann nicht in ihren bindtags – `AddBindTag` trägt es nach. Lage 3 prüft das (`test_hilfe_als_reiter`, Gegenprobe ohne `AddBindTag` rot).

  **Lage 3 wartet jetzt auf das Ende von `Startup2`**, das noch den Anfangsreiter wählt: allein gestartet verdeckte es den eben geöffneten Hilfe-Reiter wieder.
- **b7** – **Kein Ladebild mehr.** `tcl/splash.tcl` ist entfernt, samt Aufrufen in `load.tcl`, `end.tcl`, `icons.tcl`, `application.tcl`, dem Eintrag in `tcl/Makefile`, der Vorlage `icons/scidc-splash.svg` und `renderSplash` in `tools/render-icons.tcl`. Mit gut 1,5 s Startzeit hatte es nichts mehr zu überbrücken. Die beiden nur dafür genutzten Texte `::load::mc::Startup`/`Icons` sind aus beiden Sprachdateien gestrichen.

  **Nachtrag zu b5:** Das neue Logo gehört in die vorhandene Quelle `icons/scidc-logo.svg` (und `-cropped.svg`), aus der `tools/render-icons.tcl` alle Dateien erzeugt – b5 hatte die PNGs daneben erzeugt, ein Lauf des Werkzeugs hätte das alte Logo zurückgebracht. Dabei sind auch die damals ausgelassenen Fassungen erneuert: `icons/Scidb-Logo-*.png` und `::icon::22x22::variant(Normal)`. `freedesktop.org/scidc.svg` aus b5 ist wieder entfernt.
- **b6** – Ladebild: an der Stelle des alten weißen Springers steht jetzt das neue Programmsymbol (160 px, deckt den alten Springer vollständig ab); Schriftzug und Hintergrund bleiben.
- **b5** – Neues Programmsymbol nach dem Vorbild von Scidc2go: Brettausschnitt in Braun und Creme, darauf der cburnett-Springer in Schwarz. Ersetzt sind Fenster- und Taskleistensymbol (`tcl/icons.tcl`, 16–64 px), das Logo in „Über Scidc“, das AppImage-Symbol und die freedesktop-Symbole `scidb-*.png`. Die Quelle liegt als `freedesktop.org/scidc.svg` bei; die PNGs rendert Tk 9 daraus. Startbild und Dateityp-Symbole sind unverändert.
- **b4** – „Über Scidc“ füllt den Reiter: Notebook und HTML-Seiten wachsen mit (580×400 ist nur noch die erbetene Mindestgröße), das Dialogfenster bekommt den Themenhintergrund statt des hellen Tk-Standards. Die Seite „System“ wächst nur in der Breite, sonst verteilten sich die drei Betriebssystem-Symbole über die volle Höhe. Lage 3 prüft die Größe
- **b3** – Motorenverwaltung als Reiter im Hauptfenster, wenn sie aus dem Hauptmenü kommt – ohne grab. Aus „Motor auswählen“ (selbst modal, lädt danach seine Liste neu) bleibt sie ein modales Fenster; beide Wege teilen den Zustand, ein offener Reiter wird deshalb vorher geschlossen. `CloseSetup` zerstörte `[winfo toplevel $list]` – als Reiter wäre das das Hauptfenster gewesen; jetzt `Priv(admin)`. `OpenDownload` setzt den grab nur noch im modalen Fall. Lage 3 und „Was ist neu?“ ergänzt
- **b2** – Brettkonfiguration / Thema wählen als Reiter im Hauptfenster (`::application::embedDialog`) und zusätzlich im Hauptmenü unter „Einstellungen“. `openConfigDialog` legt den Dialog immer unter `.application` an, ein zweites Öffnen – aus Menü oder Brett-Kontextmenü – wählt nur den Reiter; der Kontextmenüeintrag ist deshalb nicht mehr gesperrt, solange der Dialog offen ist. „Was ist neu?“ (de/en) ergänzt
- **b1** – Start und erster Reiterwechsel ohne ibus-Wartezeit: Tk legt für jedes Fenster einen eigenen Eingabekontext an, und mit ibus über XIM kostete jeder davon Rundreisen zum Server – unter Xwayland je 55–70 ms. Gemessen: Start bis Hauptfenster 14,3 s → 1,5 s, erster Klick auf „Brett“ 4,2 s → 0,08 s, auf „Datenbank“ 1,7 s → 0,09 s. `AppRun` (aus `build-appimage.sh`) und `run-scidb.sh` setzen `XMODIFIERS=@im=none`; die in Xlib eingebaute Methode setzt Tot- und Compose-Tasten weiter zusammen (nachgeprüft: ´e `a ^o ¨u → éàôü, ohne Eingabekontext käme „´e`a^o¨u“). `exec.tcl` gibt den Wert der Sitzung an Kindprozesse zurück, `SCIDC_XIM=1` behält ibus. Lage 1 und 3 prüfen beides

## 26.12.05

- **b17** – „Was ist neu?“ (de/en): veraltete Angaben zum Tip-des-Tages-Fenster entfernt – es steht nicht mehr in der Liste der Menüdialoge, und der Hinweis, es bleibe über das Hilfemenü erreichbar, entfällt
- **b16** – Das Fenster „Tip des Tages“ ist entfernt; der Tipp steht nur noch auf der
  Startseite. `tcl/dialogs/tip-of-the-day.tcl` behält, was die Startseite braucht
  (`startPageTip`, Einlesen von `Tip-of-the-Day.html`, `Options(history)`); weg sind
  `open`/`show`, die Anzeige-Einstellungen („periodisch“, „nicht mehr anzeigen“ – die
  Startseite folgte dem bisher auch, ließ sich danach aber nicht mehr zurückstellen), die
  Mausbehandlung, neun Sprachschlüssel je Sprache, der Aufruf in `beta::welcomeToScidb` und
  die 31 Motiv-Bilder `tcl/images/Motive-*.png` (nur dort benutzt, ohne Herkunftsangabe;
  Abschnitt in `COPYRIGHT` entfernt). Alte Einstellungen in `options.dat` räumt
  `WriteOptions` beim nächsten Speichern weg.
- **b15** – Menüpunkt „Tip des Tages“ aus dem Hauptmenü entfernt, samt Schlüssel
  `::menu::mc::TipOfTheDay` (de/en) und dem nur dort benutzten Symbol `postIt`. Der Tipp
  steht weiter auf der Startseite (seit b3).
- **b14** – Sieben neue Figurensets aus lichess, alle frei und auch kommerziell nutzbar:
  Chessnut (Apache 2.0), Firi und Totoy (CC BY 4.0), Letter, Pirouetti und Pixel (AGPLv3+),
  MPChess (GPLv3+). Umgewandelt mit dem neuen `tools/lichess-figuren.py` in das SVG-Format
  von `tcl/pieces/`, samt Silhouetten für Kontur und Schatten und Vorschaubild. Das Skript
  schreibt Pfade absolut und nur mit M/L/C/Q/Z (Scidcs Leser verstand weder kompakte Zahlen
  wie `1.025-.512` noch relative Befehle nach einem Pfadschluss), löst Bögen in Bézierkurven
  auf, setzt `evenodd` (der Leser richtet alle Teilpfade gleich aus, Aussparungen über die
  Laufrichtung gingen verloren), bringt jedes Set auf eine Zeichenfläche und rechnet in den
  Silhouetten die Transformationen ein (die Konturbreite wurde sonst mitskaliert – bei Firi
  schwarze Felder). SVG-Leser: Kreise und Ellipsen als vier Bézierkurven; Kreise waren bisher
  ausdrücklich abgeschaltet, Ellipsen unbekannt. `build-appimage.sh` gleicht jetzt auch
  `tcl/pieces/` ab, Lage 1 prüft die Doppelpflege. Urheber im „Über“-Dialog, Lizenztexte
  in `tcl/pieces/LIZENZEN-lichess.txt` → `licenses/figurensets-lichess.txt`. Mit GPLv3-,
  AGPL- und Apache-Teilen gilt für das Gesamtpaket GPL Version 3 (Scidc: „v2 oder später“).
  Lage 3: `TestFigurensets`.
- **b13** – Farbschema „Wie das System (Hell/Dunkel)“: vierter Punkt unter Einstellungen,
  Farbschema, und dieselbe Wahl im Willkommensfenster beim ersten Start (dort vorgewählt). Das
  Schema folgt dann bei jedem Start dem Desktop – Nachtmodus bei dunkler, gewöhnlicher Monitor
  bei heller Einstellung. Gefragt wird das freedesktop-Portal (`org.freedesktop.appearance
  color-scheme` über `gdbus`, GNOME, KDE u.a.), danach GNOME direkt (`gsettings`:
  `color-scheme`, dann ein „dark“ im GTK-Thema); ohne Ergebnis bleibt das gespeicherte Schema.
  Im AppImage läuft die Abfrage ohne dessen `LD_LIBRARY_PATH`. Neu gespeichert wird
  `::colors::FollowSystem`; es steht nur beim allerersten Start auf 1, wer schon ein Schema
  hat, behält es. Der Neustart-Hinweis kommt nur, wenn sich das Schema gegenüber dem Start
  wirklich ändert, im Assistenten als Zeile statt als Meldungsfenster. Lage 3: `TestFarbschema`.
- **b12** – Toter Code samt seinen TODOs entfernt. C++: `src/tk/ogl/` (wird nirgends gebaut),
  der nie aktive `TK_9_0_COMPAT`-Block in `tk_compat.h` mit fünf leeren Platzhaltern,
  `Cursor::gameIndex` (warf „not yet implemented“, kein Aufrufer), `MultiCursor::famChanged`/
  `famDeleted` (kein Aufrufer), auskommentiertes `tag::isBughouseTag` und `performFormatDate`
  (libTeXt). Tcl: der Rumpf hinter `return ;# TODO` in `ToolbarShow` (die Prozedur samt ihrer
  Bindungen) und in `twm::resizing`, der nie erreichbare zweite `http:`/`ftp:`-Zweig im
  Datenbankwechsler, der `URI`-Zweig beim Entpacken von SCV (kein Packer schreibt ihn),
  `tcombobox::DestroyHandler`, `move::translate` und `gamebar::PasteClipboardContent` (kein
  Aufrufer), das ungenutzte Tag `h:del` und auskommentierte Blöcke in `app-analysis`,
  `app-pgn`, `app-tree`, `board-options` und `comment`.
- **b11** – Überholte TODOs entfernt. In `app_winboard_engine.cpp` standen fünf „handle …“
  für Züge, Aufgabe und Ergebnisse der Engine – das gehört zum Spiel gegen die Engine, das
  es nicht gibt; ein Kommentar sagt das jetzt einmal. Dabei aufgefallen: der Zweig für
  „0-1“ verglich mit `"resign"` und traf nie; er prüft jetzt `"0-1"` wie sein Gegenstück
  `"1-0"`. In der deutschen CQL-Hilfe stand „TODO: wird nicht benötigt …“ sichtbar im Text,
  mit einem Verweis auf `position::cut`, der ins Leere führte – jetzt ein Satz mit gültigem
  Verweis.
- **b10** – SCV-Archive schreiben beim Öffnen nicht mehr außerhalb ihres Ordners. Der Name
  jedes Eintrags kam ungeprüft aus dem Archiv: `../x` und absolute Namen landeten außerhalb
  des Zielordners, und ein Kopfeintrag `<destDir>` lenkte über `set $attr $value` das ganze
  Ziel um – ein untergeschobenes `.scv` konnte so jede Datei des Benutzers überschreiben.
  `tcl/utils/archive.tcl` nimmt jetzt nur bekannte Attribute an, und vom Namen zählt wie bei
  SC7 nur der Dateiname (leer, `.` und `..` werden abgewiesen). Größen müssen Zahlen sein und
  in der Datei liegen; ein Archiv, das mitten im Eintrag endet, ließ die Leseschleife vorher
  ewig laufen. `OpenArchive` prüft wie `OpenSc7`, ob die Datenbank schon offen ist (das
  TODO in `openBase`). Nebenbei behoben: unkomprimierte Einträge (`.pgn.gz`) ließen sich unter
  Tcl 9 nicht entpacken, der Kanal las die Bytes als UTF-8; und `packStreams` schrieb volle
  Pfade als Namen. Lage 3: `TestScvArchiv`, gegen den alten Stand gegengeprobt.
- **b9** – Nur noch Deutsch und Englisch: die Sprachdateien Español, Italiano, Magyar und
  Svenska (samt ihren ECO- und NAG-Übersetzungen) und die Hilfeverzeichnisse `es/`, `it/`,
  `hu/`, `sv/` sind entfernt, ebenso die Einträge in `localization.tcl` und die spanischen und
  italienischen Texte in `end.tcl`. Wer eine der vier Sprachen eingestellt hatte, landet beim
  Start still bei Englisch; `selectLang` plant den Aufruf nach Freiwilligen nur noch für
  wirklich unbekannte Sprachen ein. Prüfreihe auf zwei Sprachen umgestellt, neuer Lage-3-Fall
  samt Gegenprobe.
- **b8** – Unterstützung für ChessBase-Datenbanken entfernt. Die Codecs `src/db/cbh/` und
  `src/db/cbf/`, das Werkzeug `cbh2si4` samt Man-Page, die Formatwerte `format::ChessBase`/
  `ChessBaseDOS` und ihre Zweige in DB-Schicht, Brücke und `cdb2sci` sind weg, ebenso die
  Lage-2-Fälle `t_cbh_decoder`/`t_cbf_decoder`. In der Oberfläche fallen `.cbh`/`.cbf` aus
  Dateifiltern, Dateiauswahl, Drag-and-drop, Spieltabelle und MIME-Zuordnung; Einträge aus
  älteren Sitzungen werden beim Start und im Verlauf übergangen (`IsRemovedFormat`). Hilfe
  (Datenbankformate, Willkommen, Tipp des Tages, Schreibschutz), README/LIESMICH und die
  freedesktop-Dateien angepasst. Erhalten bleiben ChessBase-Bezüge im PGN (Exportformat,
  Ländercodes, Markierungen, Kommentar-NAGs), die ChessBase-Schriften und CTG-Eröffnungsbücher.
- **b7** – Stellungssuche in der Partienliste: eine Lupe neben dem Feld
  „Partiennummer" filtert die Liste auf Partien, deren Hauptvariante die Stellung
  der aktuellen Partie auf dem Brett enthält. Neue Suchklasse `db::SearchBoard`
  (`db_search.cpp`) mit dem Vorfilter des Zugbaums über die Signatur des
  Partieendes, Abfrage `board current` in `::scidc::view::search`. Die Liste
  schaltet dafür auf eine eigene Ansicht um – der Filter von Ansicht 0 bleibt
  unberührt, weil `MultiCursor::copyGames` ganze Datenbanken über ihn kopiert.
  Nur Hauptvariante: die Decoder brechen `findExactPosition` ab, sobald die
  Hauptvariante die Bauernstruktur verliert, und sehen Varianten dann nicht mehr
  an (deshalb ist auch die Variantensuche im Zugbaum abgeschaltet). CBF hat
  keinen Stellungsleser und meldet das. Lage 3: `TestStellungssuche` über alle
  vier Formate, mit Zugumstellung als Treffer.

- **b6** – Toter Code entfernt, gefunden per Skript: Verweise aus `namespace code`
  gegen die Befehlsliste einer laufenden Instanz geprüft, dazu Prozeduren, deren Name
  sonst nirgends vorkommt (Tcl, C++, Datendateien, `~/.scidc-beta`). Entfernt:
  - „Partie zusammenführen…“ im Kontextmenü der Partieübersicht (`if {0}`, „not working“).
  - Die Markierungs-Bindungen im Partietext (`m:mark`: der Tag wird nie vergeben;
    `OpenMarksPalette` gab es nicht, `LeaveMark` hatte ein Argument zu viel) samt
    `EnterMark`/`LeaveMark` und dem Tag `h:mark` in `pgn-setup.tcl`.
  - `::validate::entryUnsigned` (rief das fehlende `formatUnsigned` und
    `validateUnsigned` mit zu wenig Argumenten), die Bindung auf das fehlende
    `ComboboxSelected` in `entrybuttonbox.tcl`, `Activate`/`Deactivate` in
    `application.tcl` („TODO: unused“).
  - 32 nie aufgerufene Hilfsprozeduren (u.a. `lsubst`, `arrayListEqual`,
    `increaseSize`/`decreaseSize`, `drawSquare`, `dragTarget`, `RestoreLayout`,
    `CopyLayout`, `CheckLink`, `ExtendSelection`, `tooltip::x11DropShadow`).
    **Bleiben** trotz Einzelvorkommens: `addPreferences` (aufgerufen aus
    `textures/preferences.dat`), `ttk::spinbox::Spin` (ersetzt Tk-Bibliothekscode),
    `dialog::fsbox::setBookmarks` (fängt alte Konfigurationsdateien ab), die
    dynamisch gebildeten `Build*Frame`/`Select*Value`/`Move*` und tkdnds
    `registerWrapper`.
  - Die 31 verwaisten Sprachschlüssel aus `VERWAISTE_SCHLUESSEL` und das unbenutzte
    `::application::twm::mc::CopyLayoutFrom` – 47 Zeilen in sechs Sprachdateien; die
    Ausnahmeliste in `tests/test_sprachen.py` ist jetzt leer.
  - Zwei auskommentierte `if {0}`-Blöcke in `browser.tcl` und `help/make_html.tcl`.
- **b5** – *Private Spielerkarte* entfernt: der Menüeintrag stand seit Scidb hinter
  `if {0}`, der Dialog (`::playercard::setupPrivateCard`) war unfertig – seine vier
  Schaltflächen riefen Prozeduren, die es nicht gibt (`NewPlayer`, `DeletePlayer`,
  `SavePlayer`, `CloseSetup`). Entfernt sind Prozedur, Menüblock und der Schlüssel
  `::menu::mc::PrivatePlayerCard` in `menu.tcl` und allen sechs Sprachdateien. Die
  Spielerkarte aus den Spielerlisten (`::playercard::show`) bleibt unberührt.
- **b4** – Menüdialoge als schließbare Reiter im Hauptfenster, erster Schritt: *Über Scidc*,
  *Tip des Tages* und *Spielerlexikon* öffnen nicht mehr als eigenes Fenster, sondern als
  Reiter in `.application.nb` mit Schließen-Symbol (Klick aufs Symbol oder Mittelklick
  schließt, danach kehrt die Auswahl zum vorigen Reiter zurück). Neues Grundgerüst
  `::application::embedDialog` in `application.tcl`: der Dialog wird wie bisher als
  toplevel gebaut und dann per `wm forget` eingehängt – kein Dialog muss seinen Aufbau
  ändern; der frühere `WM_DELETE_WINDOW`-Befehl wird zum Schließbefehl, `-titlecmd` hält
  die Beschriftung beim Sprachwechsel nach. `::widget::dialogRaise` wählt bei einem
  eingehängten Dialog den Reiter. Ein Notebook nimmt nur Fenster seines eigenen toplevel
  auf – der Tip des Tages liegt deshalb jetzt unter `.application.tipoftheday`; scheitert
  das Einhängen, bleibt der Dialog Fenster. Ausgelassen: modale Dialoge (Engine-Verwaltung,
  PGN-Optionen – ihr grab sperrte die Reiterleiste), Hilfe und Protokoll (beide gehen auch
  aus modalen Dialogen auf) und die unfertige *Private Spielerkarte* (ihre Schaltflächen
  rufen nicht vorhandene Prozeduren). Lage 3: `test_menuedialoge_sind_reiter`.
- **b3** – Der Tipp des Tages steht auf der Startseite (Reiter *Information*) unter
  den bisherigen Texten, mit „Nächster Tip“ zum Weiterschalten; das Fenster beim
  Programmstart entfällt (Hilfemenü öffnet es weiterhin). Neue Schnittstelle
  `::tips::startPageTip ?next?` in `tip-of-the-day.tcl`: wählt einmal je Lauf über
  dieselbe Buchführung wie der Dialog, liest bei einem Sprachwechsel die Tippdatei
  der neuen Sprache neu (und verwirft dabei die alten Tipps – sonst bliebe ein Tipp,
  den die neue Sprache nicht führt, in der alten stehen) und liefert nichts bei
  „Nicht mehr anzeigen“. Verweise in Tipps („Game-Flags“, „Database-Switcher#DND“)
  werden zu `help:`-Verweisen und öffnen die Hilfe; Tastenkappen und Menüpunkte
  bekommen Farben, die auf dem dunklen Grund der Startseite lesbar sind. Geprüft
  am laufenden Programm in Deutsch und Englisch; Lage 3 hält es fest.
- **b2** – Hilfe zu SC7: neuer Abschnitt „SC7-Archiv“ in *Datenbankformate*
  (de/en, `.txt` und `.html`) – Inhalt, Öffnen durch Entpacken neben das Archiv,
  „Als SC7-Archiv speichern“, Grenzen (Ordner zählen nicht, fehlende Pflichtdatei,
  kein BZip2/Deflate/Verschlüsselung). Dazu Einträge im Stichwortverzeichnis
  (`Index.dat`, „SC7-Archiv“ und „Scidc2go“) und in *Was ist neu?*.
- **b1** – SC7-Archive (Scidc2go) lesen und schreiben. Eine `.sc7` ist ein
  gewöhnliches 7z-Archiv mit genau einer Datenbank (SI5, SI4, SI3, SCI oder PGN).
  Geöffnet wird sie wie ein `.scv`-Archiv: Datei → Öffnen (oder Ziehen, oder
  Kommandozeile) entpackt die Datenbank neben das Archiv – nach Rückfrage, falls dort
  schon Dateien gleichen Namens liegen – und öffnet sie von dort. Geschrieben wird
  über „Als SC7-Archiv speichern…“ im Kontextmenü einer Datenbank (sci/si3/si4/si5/pgn,
  nicht Clipbase, keine ungespeicherte PGN). Grundlage ist ein Auszug aus dem
  **LZMA SDK von 7-Zip 26.06** in `src/util/lzma` (nur gemeinfreie Dateien,
  einfädig gebaut); einen 7z-Schreiber hat das C-SDK nicht, den Container schreibt
  `util::sevenzip` (`src/util/u_sevenzip.cpp`) selbst: je Datei ein LZMA2-Block,
  Kopf unkomprimiert, Wörterbuch 16 MiB, das Archiv erst unter Zwischennamen.
  Leseregeln der Formatbeschreibung: Ordner zählen nicht, `..` führt nicht aus dem
  Zielordner, der erste von zwei gleichen Namen gilt, Hauptdatei in der Reihenfolge
  si5 si4 si3 sci pgn. Entpackt wird erst unter Zwischennamen und dann umbenannt –
  ein CRC-Fehler hinterlässt nichts. Eine schon geöffnete Datenbank wird nicht
  überschrieben. Geprüft: Lage 2 (`t_sevenzip.cpp`, 11 Fälle, u.a. die beiden
  Testdateien von Scidc2go byte-genau und präparierte Archive), Lage 3 (`TestSc7`:
  Umlauf jedes Formats durch ein Archiv mit Wiederöffnen, `openBase` auf eine `.sc7`);
  ein mit Scidc geschriebenes Archiv lesen **libarchive** und **Apache Commons
  Compress 1.28** (der Leser von Scidc2go) byte-gleich. Bekannte Grenze: ein Block
  wird beim Entpacken ganz im Speicher gehalten.

## 26.11.29

- **b6** – `build-appimage.sh` legt das fertige AppImage samt `.zsync` in `dist/` ab
  statt im Wurzelverzeichnis (überschreibbar mit `DIST_DIR`); `release.sh` sucht es
  dort. Gebaut wird weiterhin unter dem bloßen Namen und erst danach verschoben, weil
  appimagetool den übergebenen Namen als `Filename:` in die `.zsync` schreibt – ein Pfad
  dort ließe den Update-Verwalter eine Datei `dist/…` im Release suchen. Die Anhänge im
  Release heißen unverändert nur nach dem Dateinamen. `dist/` ist gitignored.
- **b5** – Arasan 26.0 → 26.1 im Engine-Katalog. 26.1 packt sein Archiv anders: alles
  liegt unter `26.1/`, während 26.0 flach war. Nur mit neu erzeugtem Katalog wäre der
  Download gescheitert – `tar` entpackt fehlerfrei, das Programm liegt aber nicht
  dort, wo `Unpack` es erwartet. Der Katalog nennt jetzt den Pfad im Archiv
  (`%VER%/arasanx-64-…`), und `Unpack` streift bei `Extract all` so viele
  Verzeichnisstufen ab (`--strip-components`), dass Programm und Netzdatei wie bisher
  flach im Engine-Verzeichnis liegen. Geprüft mit dem echten Archiv: alle fünf
  Varianten entpackt und ausführbar, `arasanx-64` meldet „Arasan v26.1“ und lädt
  sein Netz.
- **b4** – zlib 1.3.2 → 1.4 (`src/util/zlib`, unveränderte Kopie). Behoben sind u.a.
  ein Pufferüberlauf in `gzwrite()` (CVE-2026-85091), Schreibzugriffe hinter Puffer
  nach `inflateSync()`/`deflatePrime()` und in `inflateGetDictionary()` sowie
  Kopien uninitialisierten Speichers in `inflateBack()`. In `zconf.h` ist `z_off_t`
  jetzt `long` statt `long long` – auf x86_64 gleich breit, und kein eigener Code
  benutzt den Typ. Die `DEFINES` im Makefile bleiben. Vollständiger Neubau;
  `libz.a` führt jedes Symbol von `libz.so.1` (bis auf die Versionsknoten), und
  `libtcl9.0.so` (zipfs), libpng und freetype binden nachweislich an die Kopie im
  Baum. Tarball gegen `digest` und die GPG-Signatur von Mark Adler geprüft.
- **b3** – expat 2.9.0 → 2.11.0 (`src/util/expat`, `lib/` vollständig kopiert, neu ist
  `entities.h`). Dazwischen liegen sieben CVEs; für den Baum zählen vor allem
  CVE-2026-134703 (fehlerhaftes UTF-16 mit einzelnen hohen Surrogaten erreichte die
  Zeichendaten-Handler) und CVE-2026-115506 (Billion Laughs schneller erkannt). Die
  übrigen setzen `XML_SetUnknownEncodingHandler`, `XML_ParserReset`, das
  Kommandozeilenwerkzeug `xmlwf` oder 32 Bit voraus – nichts davon benutzt der Baum.
  Auf Empfehlung von upstream (#1495) baut `src/util/expat/Makefile` jetzt mit
  `-fno-strict-aliasing`. `expat_config.h` unverändert. Tarball gegen das
  `digest`-Feld und die GPG-Signatur von Sebastian Pipping geprüft.
- **b2** – `release.sh` liest den GitHub-Token jetzt zuerst aus
  `~/.config/github/token` (überschreibbar mit `GITHUB_TOKEN_FILE`), erst danach aus
  `~/.git-credentials` und `gh`. Ein Ort für den Token, getrennt von den
  Git-Zugangsdaten; die Meldungen nennen die Quelle, aus der er kam.
- **b1** – `release.sh` warnt, bevor der GitHub-Token abläuft. Der Push-Mirror nach
  GitHub läuft seit heute über einen SSH-Deploy-Key; der Fine-grained-Token wird nur
  noch für die Releases gebraucht (die REST-API kennt kein SSH) und wäre mit ihm
  zusammen bisher still ausgefallen. Das Skript liest jetzt den Kopf
  `github-authentication-token-expiration` und warnt unter 30 Tagen
  (`GH_TOKEN_WARN_DAYS`), meldet HTTP 401 als abgelehnten Token statt als
  unerreichbares Repo und bricht ab, wenn der Token Leerraum oder mehrere Zeilen
  enthält – ohne ihn auszugeben. Kopfkommentar zum Token berichtigt.

## 26.11.15

- **b6** – ein Tor unter `-fsanitize=undefined` (`make -C src check-ubsan`,
  `tools/check-ubsan.sh`) und die sechs Verstöße, die es gefunden hat. Das
  Skript baut in einen eigenen Objektbaum `build-ubsan/` (Verzeichnisse echt,
  Dateien verlinkt): in `src/` übersetzt würden instrumentierte Objekte beim
  nächsten `make` in `tkscidc-beta` wandern. Instrumentiert wird nur eigener
  Code; die Fremdbibliotheken kommen gebaut aus dem Baum. Gefunden und behoben:
  **`msb_index()` war für Byte- und Kurzwort-Breite für *jede* Eingabe falsch** –
  `clz()` zählt in 32 Bit, abgezogen wurde von 7 bzw. 15, `msb(uint8_t(1))`
  ergab −24. Einziger Nutzer sind die zwei Zeilen, die `IsOutside[]` füllen;
  durch die Maskierung des x86-Befehls blieb die Tabelle durchweg `0xff`, die
  Auswertung in `db_guess_eval.cpp:1976` lief also jahrelang ohne ihre Maske.
  **`ShiftL45[63]` stand auf 64** und schob damit im Zugerzeuger selbst
  (`db_board.cpp:254`) um die ganze Typbreite; h8 liegt auf einer
  h1a8-Diagonale der Länge 1, `L45Attacks[63][*]` ist für jeden Index 0 –
  nachgemessen vor und nach der Änderung. **`set1Bit(i - 1)` bei `i == 0`**
  setzte Bit 63 in `MaskProtectedPawn[*][0]`, einem Eintrag, den niemand liest.
  Dazu drei Stellen, an denen ein leerer Bereich mit einem Nullzeiger an
  `memcpy`/`memmove` ging (`m_string.cpp`, `m_uninitialized.ipp`) oder
  `m_finish + 1` eines unbelegten Stapels auf 0 zurückrechnete
  (`m_stack.ipp`). Zwei neue Fälle in Lage 2 halten `msb_index`/`lsb_index`
  über alle vier Breiten fest (21 Fehlschläge am alten Stand), vier in Lage 1
  das Tor selbst samt `.gitignore`-Eintrag.
- **b5** – der Rest von H3: vier Grenzen, die nur an `M_REQUIRE`/`M_ASSERT`
  hingen. **Tag-Bytes**: ein Byte aus dem Satz wird zu `tag::ID`, und damit
  greift `tag::toName` in `NameLookup[]` und `TagSet::set` in Felder der Größe
  `tag::ExtraTag` (127) – ein Byte reicht bis 255, also ein Schreibzugriff
  hinter `m_values[]`. Neu führt der Helfer `tagId` alle acht Leseschleifen der
  vier SCI-Decoder. **Namen der SCI-Namensbasis**: SCI speichert UTF-8, der
  Leser gab die Bytes aber ungeprüft an `insertPlayer` weiter; `checkName`
  weist sie jetzt ab (repariert wird nicht – die Bytes dienen dem nächsten
  Eintrag als Präfix). **SI5-Namen**: dort wird repariert
  (`forceValidUtf8`), aber ausdrücklich **nicht** umgewandelt – der Schreiber
  gibt `entry->name()` unverwandelt zurück, eine Umwandlung beim Lesen würde
  die eigenen Dateien doppelt kodieren. **`startVariation`**: eine Variante
  darf aufgehen, bevor in der umgebenden Linie ein Zug steht – das ist
  gültiges PGN (`1. e4 ((( 1. d4 ))) *`, dreifach geschachtelt kommt es durch
  den `nestedVar`-Abfang des Lesers), und der Rückzug wird jetzt ausgelassen
  statt vorausgesetzt. Dazu `country::fromString(char const*)`, das drei
  Zeichen vergleicht und kürzere überlas. Fünf neue Lage-3-Fälle, zwei neue
  Lage-2-Fälle.

- **b4** – H5 und H6 des Audits. **H5**, drei Stellen mit undefiniertem
  Verhalten: `rotate_left`/`rotate_right` schoben um `sizeof(T)*8 - shift` und
  damit bei `shift == 0` um die ganze Breite des Typs – der häufigste Fall
  überhaupt, denn die Aufrufer übergeben `count - 1`; gemessen mit
  `-fsanitize=undefined` als „shift exponent 64 is too large", der Wert selbst
  bleibt gleich (der x86-Befehl maskiert ohnehin, nachgeprüft – diese Zahlen
  stecken als Stellungsschlüssel in Datenbanken und Eröffnungsbüchern). In
  `Mark::decode` kamen Befehl, Typ und Farbe als rohe Casts aus der Datei: der
  Befehl wird jetzt abgewiesen, wenn er keiner ist (an ihm hängt die
  Satzlänge, und `Mark::skip` wirft dort längst), Typ und Farbe fallen auf
  `DefaultType`/`DefaultColor` zurück. Und `nsSMState` spannte seinen eigenen
  Wertebereich nicht auf, obwohl die Zustandstabellen beliebige Nummern führen
  – ein Grenzwert `eStateMax` deckt die 4-Bit-Tabellen ab. **H6**: das
  FIDE-Skript prüft den XML-Prolog, bevor `iterparse` ihn sieht, und weist
  Dokumenttyp- und Entity-Deklarationen ab (kein `defusedxml` nötig, keine
  zusätzliche Abhängigkeit im AppImage). Dazu zwei neue Lage-2-Dateien
  (`t_mark.cpp`, `t_bit_functions.cpp`) und fünf Lage-1-Fälle, die den
  Wächter wirklich fahren.

- **b3** – H3 des Audits, gezielt: die Grenzen von `BlockFile::get` hingen an
  `M_REQUIRE` und liefen dazu selbst über. Versatz und Länge eines
  Partiesatzes kommen aus der Datei – bei SI3/4/5 aus dem Indexsatz, bei SCI
  aus dem Satz selbst –, geprüft wurde beides nur mit
  `M_REQUIRE(offset + size <= this->size())`: mit `-DNREQ` fällt die Zeile weg,
  und die Summe läuft als `unsigned` über. Gemessen: Versatz `0xffff0011` mit
  Länge `0xffff` ergibt als 32-Bit-Summe 16, kam durch die Prüfung und
  scheiterte erst an der nächsten Zusicherung tiefer im Code
  (`blockNumber < m_sizeInfo.size()`); eine Satzlänge von 1 unterlief
  `size - 3` und lieferte eine **stillschweigend gelesene** Partie über einen
  4-GB-Strom. Jetzt prüft `get` ohne Summen und gibt den dafür vorgesehenen
  `IllegalOffset` zurück, aus dem `getGameRecord` längst „Game Corrupted"
  macht; die aus dem Satz gelesene Länge wird zusätzlich gegen `< 3`,
  `MaxSpanSize`, das Dateiende und die Zusage von `put()` geprüft (in einen
  Block passen oder auf einer Blockgrenze beginnen). Vier Fälle in Lage 3,
  darunter eine Gegenprobe über alle vier Formate, dass nichts Gesundes
  abgewiesen wird.

- **b2** – H2 des Audits: `decodeIndexSi5` folgte einem Null-Knoten. Der
  Lesepfad klemmt die aus der Datei gelesenen Namens-IDs nur nach oben; bei
  leerer Namensliste ist die Obergrenze aber 0 und nicht „keine", und
  `lookup(0)->entry` greift auf einen fehlenden Knoten zu. `::check()` kommt zu
  spät – es prüft den Eintrag, der Knoten ist da schon dereferenziert. Neu
  führt der Helfer `lookupNode` beide Lesepfade und prüft über `hasId()` die
  obere Grenze **und** die Lücke; gemessen: vorher
  `assertion failed: m_lookup[id]`, jetzt
  `%IO-Error% Index Corrupted {name id is out of range}`. Dieselbe Stelle im
  SI3/SI4-Lesepfad ist mitgefasst – dort ist die 20-Bit-ID aus der Indexdatei
  gar nicht geklemmt und las mit `-DNREQ` hinter den Vektor. Zwei Fälle in
  Lage 3.

- **b1** – **Befund H1 des Audits behoben: der erste Namensbasis-Eintrag einer SCI-Datei war
  ungeprüft.** `readNamebases` liest die Vektorgröße `nextId` **aus der Datei** und dimensioniert
  `m_lookup` darauf; die Folgeschleife jedes der vier Leser prüft dann brav
  `index >= lookup.size()` und wirft `IO_RAISE(Namebase, Corrupted, …)` – nur der **erste**
  Eintrag tat es nicht und schrieb `lookup[index] = 0` dorthin, wo die Datei es verlangte. Mit
  eingeschalteten Zusicherungen (das ausgelieferte Beta) endete das in einer
  *internen* Meldung aus `mstl::vector::operator[]`, mit `-DNREQ` (dem Vorgabeprofil von
  `./configure`) in einem **Heap-Overflow-Write** – nachgewiesen im Audit vom 08.11.2026 mit ASan
  und einem PoC. Die Prüfung steht jetzt in allen vier Lesern, als echte Fehlerprüfung und nicht
  als Zusicherung. **Dabei zwei weitere Stellen gefunden**, die der Bericht nicht nennt: in
  `readEventbase` wird der Ortsindex des Eintrags roh als Index in die Nachschlagetabelle
  benutzt (`m_lookup[Site][bstrm.uint24()]`), im ersten Eintrag *und* in der Schleife – bei einem
  `uint24` greift das bis zu 64 MB hinter den Vektor. `::getSite` prüft nur das *Ergebnis*, nicht
  den Index; beide gehen jetzt über den neuen Helfer `lookupAt`. Dazu ein Fall in Lage 3: er legt
  eine SCI-Datenbank an, verfälscht in der `.scn` den Index des ersten Spielers und verlangt die
  Meldung **des Codecs** – ohne den Fix scheitert das Laden mit dem leeren Tcl-Ergebnis „0" und
  schreibt `precondition violation: n < size()` ins Protokoll. Die Probe wird erzeugt, nicht als
  Datei mitgeführt. Stand: Lage 1+3 131 Fälle.

## 26.11.14

- **b6** – **Die Git-Haken sind jetzt im Repository** – vorher hatte ein frischer Klon keinen
  `pre-commit`, und damit fiel genau die Prüfung weg, die einen Commit mit auseinanderlaufenden
  Versionen oder roter Reihe abweist. `.git/hooks` ist nicht versioniert; die Vorlage liegt
  deshalb in `tools/hooks/pre-commit`, geholt wird sie mit `bash tools/install-hooks.sh`.
  Ohne `--force` ersetzt das Skript einen vorhandenen, **abweichenden** Haken nicht, sondern
  meldet es samt `diff`-Aufruf – ein von Hand angepasster Haken soll nicht stillschweigend
  verschwinden. Daraus folgt dieselbe Doppelpflege wie bei AppDir, und `tests/test_haken.py`
  hält sie fest: Vorlage und installierter Haken byteweise gleich, beide ausführbar, und die
  Vorlage fährt noch alle vier Schritte (Versionsgleichheit, Bundle-Version, Lage 2, Lage 1+3).
  Im frischen Klon wird der Vergleich übersprungen statt zu scheitern. Gegengeprobt: eine
  angehängte Zeile im installierten Haken rötet den Fall, `--force` macht ihn wieder grün.
  Stand: Lage 1+3 130 Fälle.

- **b5** – **Der Abgleich zwischen Hilfequelle und Hilfeseite ist jetzt geprüft** – und hat
  beim ersten Lauf zwei Stellen gefunden. `make` wird für `tcl/help` nicht aufgerufen, `.txt`
  und `.html` werden von Hand synchron gehalten, und genau das geht vergessen:
  `tests/test_hilfe.py::TestAbgleich` vergleicht darum über alle 149 Paare die
  Abschnittsüberschriften und inneren Verweise – nicht den Fließtext, der steht in der Quelle
  als Markup und im Erzeugnis gesetzt. **Gefunden:** in `es/Overview.txt` stand noch der
  Verweis auf die gelöschte Seite `Development-Roadmap.html` (Schritt 4 der
  Entfernen-Checkliste, nur für `es` vergessen), und in `es/Database-Formats.txt` hieß ein
  Abschnitt „formato antiguo", im ausgelieferten `.html` aber „formato anterior". Beides
  behoben. Heraus müssen beim Vergleich Kommentarblöcke, die Bereiche zwischen
  `EXCLUDE`/`EXCLUDE-END` (in `CQL-Position-List.txt` liegt ein ganzer darin) und Überschriften
  mit `%…%`-Platzhaltern; geprüft wird die Richtung Quelle → Erzeugnis, die Gegenrichtung ist so
  nicht messbar. **Nebenbei gemessen, wie der Baum zum Generator steht:** 79 der 149 `.html`
  sind byteweise das, was `make_html.tcl` aus ihrer Quelle macht, 31 nicht – ihr Kopf wurde von
  Hand modernisiert, während der Generator noch den Scidb-Stand mit sourceforge-Verweisen
  erzeugt; ein `make` in `tcl/help` würde diese Köpfe zurücksetzen. 36 Quellen führen keine
  `END`-Direktive und werden mit „Missing mandatory END" abgewiesen: die 18 in diesem Projekt
  neu geschriebenen Seiten, je in `de` und `en`. `TestErzeugbarkeit` hält diese Liste fest,
  damit eine **neue** Seite `END` bekommt statt stillschweigend in dieselbe Lage zu geraten.
  Ein Lauf des Generators über alle Seiten dauert gut 30 Sekunden – darum prüft die Reihe die
  Struktur und nicht die Bytes. Stand: Lage 1+3 124 Fälle.

- **b4** – **Die drei SI5-Regeln der Namensliste sind jetzt geprüft** – bisher standen sie nur
  in `CLAUDE.md`, nachdem sie einmal Daten verfälscht hatten. `db::si3::NameList` ist für
  SI3/SI4 entworfen, wo die ID eines Eintrags seine Position in der **sortierten** Liste ist;
  unter SI5 ist sie eine **Dateiposition**. Neu `src/tests/t_si5_name_list.cpp` (Lage 2, sechs
  Fälle): die Liste wird so aufgebaut wie in `readNamebasesSi5` – einfügen, über die sortierte
  Basis `append`, zusammengelegte Positionen mit `aliasId` nachtragen – und dann gemessen, was
  die Regeln behaupten. Ein doppelter Name macht die Liste **länger als die Namensbasis** (3
  gegen 2): ein Vektor nach `Namebase::size()` wäre zu kurz, genau Regel 2. Ein nach dem Öffnen
  angelegter Eintrag steht nicht in `m_lookup`, muss also aus der Basis kommen (Regel 3). Und
  `update()` übersteht eine Alias-Position nicht: es bricht mit `m_list.size() == size()` ab,
  der Zusicherung aus `adjustListSize()` (Regel 1) – während es an einer SI3-artigen Liste
  durchgeht, was als Gegenprobe dazugehört. Nebenbei herausgekommen: `readNamebasesSi5` zieht
  `Namebase::setNextId` nicht nach, anders als der SI3-Lesepfad; `update()` scheitert deshalb
  schon vorher in `buildList`. Folgen hat das derzeit keine – der Scid-Consumer holt neue IDs
  aus `NameList::nextId()` und nie aus `Namebase::nextFreeId()`; am laufenden Programm
  nachgemessen, eine wieder geöffnete SI5-Datenbank nimmt weitere Partien mit neuen Namen auf
  und führt danach alle Spieler. Dazu `TestNamensbasisSi5` in `tests/test_quellen.py`: ob der
  **Codec** sich noch an die Regeln hält (kein `update()` im SI5-Pfad, Vektorgröße aus
  `list->size()`, der Zweig für IDs ≥ `origN`, `aliasId` für alle vier Namensbasen) – das
  Verhalten ohne seinen Benutzer zu prüfen wäre halb. Stand: Lage 2 64 Fälle / 297 Prüfungen,
  Lage 1+3 122 Fälle.

- **b3** – **Lage 3 fragt jetzt auch Datenbanken ab.** `TestDatenbank` legt je Format
  (sci, si3, si4, si5) eine Datenbank im temporären `HOME` an, importiert zwei PGN-Partien,
  schließt, öffnet wieder und zählt – und zwar getrennt in beiden Richtungen: das Format als
  **Ziel** (für SI5 der nachträglich eingezogene Schreibpfad mit seinen `format::Scid5`-Gates)
  und als **Quelle** (dort sieht `cmdImport` die Endung an, und genau da fehlte `si5` bis
  26.09.14-b3). Gegengeprobt: mit entferntem `|| ext == "si5"` meldet der Quellfall
  „unsupported extension 'si5'“, die übrigen drei Formate bleiben grün – ein Fall, der auch
  ohne das Gate grün wäre, belegte nichts. Dazu der Lesemodus je Format (sci/si5 schreibend,
  si3/si4 nur lesend), am Rumpf von `openBase` in der laufenden Instanz gemessen statt
  provoziert: SI3 schreibend zu öffnen antwortet mit einer Zusicherungsverletzung, die in
  einem `NREQ`-Bau gar nicht entstünde. Beim Bauen des Prüfstands kostete dreierlei Zeit –
  ohne `::scidc::db::attach` landet nichts auf der Platte (`new` allein hält die Datenbank im
  Speicher, der Import meldet trotzdem zwei angenommene Partien), `::scidc::db::open` nimmt
  nur pgn/gz/zip, und eine geschriebene Datenbank wird mit `load … -readonly 0|1` geöffnet.
  Lage 3 zählt damit 14 Fälle.
  Beim Eintragen dieser Zeile fiel nebenbei auf, dass dieses Änderungsprotokoll fünf
  **doppelte Datumsüberschriften** trug (26.11.14, 26.10.26, 26.10.28 dreimal): die Suche
  von `release.sh` endet an der nächsten `## `-Zeile, der Text darunter zählte also nicht
  mehr zum Abschnitt – und die bisherige Prüfung „neueste zuerst“ stört ein doppeltes
  Datum nicht. Überschriften zusammengeführt, dazu zwei Fälle in `tests/test_version.py`:
  kein Datum mit zwei Abschnitten, und die Zähler eines Abschnitts absteigend und ohne
  Wiederholung. Der zweite fand zwei alte Einträge, die beide `b11` trugen (26.07.12).

- **b2** – Die zweite Sicherheits-Invariante der SCI-Decoder ist jetzt geprüft: **die
  Grenzen des Datenbereichs-Versatzes**. Der `uint24`-Versatz kommt aus der (möglicherweise
  präparierten) Datei und wird roh zu einem Zeiger verrechnet; `sectionPtr` prüft ihn gegen
  `capacity()`. Die neue Gruppe `SciSection` in `t_sci_decoder.cpp` hält für den aktuellen
  Decoder, `v92` und `v93` fest, dass ein Versatz genau am Satzende zulässig ist, einer ein
  Byte dahinter nicht, der größte `uint24` nicht – und dass das ebenfalls aus der Datei
  gelesene Längenfeld des Textbereichs mitgeprüft wird. **Gegengeprobt**: mit
  ausgeschaltetem Wächter liefern zwei der Fälle `EndOfStream` statt `Corrupted`, der
  Decoder liest also 16 MB hinter dem Satz weiter, ohne es zu merken. Beide Ausgänge stehen
  darum ausdrücklich im Fall – ein Test, der auch ohne Wächter grün wäre, belegt nichts.
  Stand: Lage 2 58 Fälle / 263 Prüfungen.

- **b1** – **Der Rekursionsdeckel ist jetzt in allen sechs Move-Decodern geprüft**, bis
  dahin in genau einem. `MaxVariationLevel = 300` ist die Zusicherung, die eine präparierte
  Datei davon abhält, den C-Stack zu sprengen – sie steckt in `si3_decoder.cpp`,
  `sci_decoder.cpp` samt `v91`/`v92`/`v93`, `cbf_decoder.cpp` und `cbh_game_decoder.cpp`,
  und ein versehentlich entferntes `depth + 1` fiel nur dort auf, wo auch gemessen wurde.
  Neu sind `src/tests/t_sci_decoder.cpp` (vier Decoder), `t_cbf_decoder.cpp` und
  `t_cbh_decoder.cpp`; jeder Fall unterscheidet ausdrücklich den zu kurzen Strom vom
  greifenden Deckel, sonst belegte er nur, dass irgendetwas geworfen wird. Die Ströme sind
  von Hand gebaut – genau das kann ein Angreifer auch. Dabei herausgekommen: `ByteStream`
  liest **großendig** (kleinendig geschrieben wird aus einem Versatz von 9 die Zahl 589824),
  `v92` liest ein übriggebliebenes Byte nach der Variante noch als Tag-Bereich, CBF
  verschleiert den Zugbereich und führt dessen Länge als 16-Bit-Zahl, und CBH verschiebt
  jedes Byte gegen den Zugzähler, während `push()` den Zug nicht zurücknimmt – dort braucht
  es Nullzüge. Stand: Lage 2 55 Fälle / 245 Prüfungen.

## 26.10.28

- **b4** – Drei Lücken der Prüfreihe geschlossen, alle drei von der Art „meldet grün,
  obwohl nichts gemessen wurde". **Erstens:** `tests/test_cpp.py` führte das vorhandene
  `src/dbtest` aus, ohne zu prüfen, ob es noch zu den Bibliotheken passt – ein Prüfstand
  gegen eine veraltete `libdb.a` lief damit grün durch, genau die Falle, die beim
  Patt-Fehler zweimal Zeit gekostet hat. Jetzt werden die Zeitstempel gegen die `.a` aus
  `$(LIBS)` verglichen (aus dem Makefile gelesen: ein Glob über alle `lib*.a` nennt auch
  `tcl/libtcl.a`, die keine Voraussetzung der `dbtest`-Regel ist, und wäre dauerhaft rot).
  **Zweitens:** der Pre-Commit-Hook ruft `make -C src check` jetzt selbst auf – Lage 2 hing
  bis dahin daran, dass jemand vorher gebaut hatte. Übersprungen, solange der Baum nie
  gebaut wurde. **Drittens:** `TestDoppelpflege` in `test_abbild.py` vergleicht AppDir
  byteweise gegen den Quellbaum – `lang/`, `themes/ttk/` (die einzige Stelle ohne
  Abgleich im Bauskript), `engines.dat`, die beiden Wertungsskripte und jede Hilfe-HTML
  samt `Contents.dat`. Bisher wurde nur geprüft, dass `build-appimage.sh` die Pfade
  *nennt*; eine nur in `tcl/` geänderte Datei wirkte beim Start nicht und man suchte den
  Fehler im Quelltext. Stand: 112 Prüfungen in Lage 1+3, 48 Fälle in Lage 2.

- **b3** – **Lage 3 der Prüfreihe: das laufende Programm.** `tests/test_laufend.py`
  startet eine eigene Instanz mit eigenem `HOME` und fragt sie über die
  Anwendungskennung `Scidc` aus (base64-Protokoll über einen `wish`-Treiber, Zeitgrenze
  statt Blockieren). Zehn Fälle, gut drei Sekunden; übersprungen ohne `DISPLAY`, ohne
  gebaute Erzeugnisse und **wenn schon eine Instanz läuft** – das Programm des Benutzers
  wird nie angefasst. Geprüft wird, was nur zur Laufzeit messbar ist: Version der
  antwortenden Instanz, Trennung vom Benutzerbestand, Start ohne Ausnahme, alle sechs
  Sprachen, die dokumentierten Widgetpfade, die Ziehbarkeit der Elo-Spalten (Rückfallprobe
  zu 26.09.18-b5), die Farbauflösung im Nachtmodus, das SCV-Archiv ohne SI5 (26.10.26-b1)
  und die C++-Brücke.

  Dabei herausgekommen: **beim Zurückschalten auf Englisch blieben 18 Texte in der
  vorigen Sprache stehen.** `::mc::selectLang` setzt nur, was in der gewählten Sprachdatei
  steht, und stellt die eingebauten englischen Vorgaben nie wieder her – fehlt ein
  Schlüssel in `english.tcl`, bleibt der Text, wie er war. Betroffen waren `::debug::*`
  (8), `::playerdict::*` (7), `::info::AIAssistance`/`ScidcDevelopment` und
  `FeatureDetail(antichess)`; alle 18 sind nun in `english.tcl` eingetragen.
  `tests/test_sprachen.py::TestEnglischAlsRueckfall` hält die Invariante fest und führt
  die 31 verwaisten Schlüssel, zu denen der Quelltext keine Vorgabe mehr hat
  (umbenannte oder entfernte Features), als benannte Menge mit Grund.

- **b2** – `tests/test_quellen.py`: vier Eigenschaften des Quellbaums, die sich still
  verlieren (92 Tests in Lage 1). Geprüft werden die **SI5-Format-Gates** (jede Stelle,
  die `format::Scid4` nennt, ohne `Scid5` im Umfeld – die vier verbleibenden sind benannt
  und je mit Grund belegt, darunter das absichtliche `useConsumer`-Verhalten für ein
  SI5-Ziel), die **Latin-1-C++-Quellen**, die `SOURCES`-Liste von `tcl/Makefile` (Eintrag
  ohne Datei, Datei ohne Eintrag) und der **Engine-Katalog** (Pflichtfelder, SHA-256 und
  Größe je Build – ohne Prüfsumme fällt die Prüfung vor dem Ausführbarmachen lautlos weg).
  Dabei herausgekommen: **nicht eine, sondern vier C++-Quellen sind Latin-1**
  (`cbh_codec.cpp`, `db_site.cpp`, `sys_utf8_codec.cpp`, `u_emoticons.cpp`) – die drei
  letzten waren nicht dokumentiert und hätten beim nächsten Edit still Schaden genommen.
  Umgekehrt sind sechs Dateien mit Nicht-ASCII-Bytes gültiges UTF-8 und unbedenklich.
  Nebenbei der veraltete Kommentar in `Database::copyGames` berichtigt (der `else`-Zweig
  führt SI5 mit).

- **b1** – Lage 2 abgeschlossen und an Lage 1 angeschlossen. Neu `tests/test_cpp.py`:
  fährt `src/dbtest` mit, wenn es gebaut ist (sonst übersprungen), und prüft von außen,
  was nur dort zu sehen ist – jede `src/tests/t_*.cpp` muß in `TEST_SRC` stehen (sonst
  läuft sie stillschweigend nie mit), keine Sondierungsdatei und keine `DEBUG`-Spur darf
  liegenbleiben, und jede `TEST`-Gruppe muß sich im Lauf melden. Zusammen 85 Tests
  (Lage 1) und 48 Fälle / 215 Prüfungen (Lage 2).
  Der in b2 als offen vermerkte Verdacht gegen `Signature::isReachable` hat sich
  **nicht** bestätigt: `Qxd4` war in der Testzugfolge gar kein legaler Zug (die Dame
  stand auf f3). Die Folge läuft jetzt über 20 Halbzüge samt beidseitiger Rochade und
  einer Linie mit drei schwarzen Bauern – der Vorfilter hält an jedem Halbzug. Die
  Fehlermeldung unterscheidet „ungültiger Zug“ jetzt von „nicht erreichbar“.

## 26.10.26

- **b2** – Prüfreihe Lage 2 erweitert (`t_date`, `t_board`, `t_signature`; 48 Fälle,
  211 Prüfungen) – und dabei **zwei echte Fehler** gefunden und behoben:
  - `Date::julianDay` rechnete für Januar und Februar um knapp zwei Jahre zu hoch:
    im märzbasierten Kalender gehören beide Monate ins **Vorjahr**, im Code stand
    `++y` statt `--y` (`db_date.cpp`). Gemessen waren 25 059 von 154 423 Tagen
    (1800–2222) falsch, und die Tageszahl sprang an den Grenzen Dez→Jan und
    Feb→Mär um etwa ±730. Betroffen: `addDays` (CQL-Datumsbereiche in
    `cql_match.cpp`) und `::scidc::misc::julianDay` – der Tipp des Tages blieb
    dadurch bis zu zwei Jahre aus. Dort jetzt zusätzlich ein Riegel gegen einen
    gespeicherten Tag aus der Zukunft.
  - `Board::checkState` konnte im Normalschach **nie** Patt melden: die
    Kurzschlussauswertung in `if (!(state & Check) || findAnyLegalMove(variant))`
    sprang ohne Schach über die Zugsuche hinweg, womit der Stalemate-Zweig
    darunter toter Code war (`db_board.cpp`). Das Bit wird an mehreren Stellen
    ausgewertet: Partie-Beendigung (`db_game.cpp`), PGN-Leser, CQL-Bedingung
    `stalemate`, Engine-Anzeige, `gameIsOver` – und `Probe::probe` meldete ein
    Patt als `Illegal_Position`. Einsetzschach bleibt ausgenommen, dort
    entscheiden die Figuren in der Hand.

- **b1** – SCV-Archiv wieder auf die Formate von Scidb zurückgebaut: SI5 ist kein
  Archivformat mehr. `.si5` wurde an vier Stellen des Archivpfads geführt – beim Erkennen
  der Datenbanken im Archiv (`app-database.tcl`), in der Archiv-Vorschau des Dateidialogs
  (`fileselectionbox.tcl`), bei der Partienzählung und am Archiv-Knopf des Öffnen-Dialogs
  (`menu.tcl`). Ein so erzeugtes Archiv wäre für Scidb leer gewesen. Jetzt: der
  Menüeintrag „Archiv erstellen“ ist für SI5-Bestände ausgegraut, `dbCreateArchive`
  weist SI5 ab, und ein Archiv mit `.si5` wird beim Öffnen nicht mehr als Datenbank
  erkannt. SI5 als Datenbankformat bleibt unberührt – `mapExtension` und die
  Öffnen-Dialoge führen `.si5` weiter.

## 26.10.18

- **b2** – Prüfreihe Lage 2: C++-Unittests gegen `libdb.a` (`make -C src check`).
  Eigener, rahmenloser Prüfstand in `src/tests/` (`t_assert.h`, `t_main.cpp`); 17 Fälle,
  40 Prüfungen. Geprüft werden `util::ByteStream` (Grenzüberläufe, basisrelative
  `capacity()`, Fensterströme) und der Rekursionsdeckel `MaxVariationLevel` des
  SI3-Decoders – flache Verschachtelung muß am Stromende scheitern, tiefe am Deckel,
  sonst belegt der Test nichts.
- **b1** – **Prüfreihe Lage 1: 80 Tests auf Text, und acht Funde beim ersten Lauf.**

  Das Projekt hat keine Test-Suite; geprüft wurde bisher am laufenden Programm. Der Aufbau ist vom
  Verteilerly-Projekt übernommen (reines `unittest`, kein pytest, kein Linter): `tests/` prüft
  Versionen, Sprachdateien, Hilfe, Spiegel-Wächter, Bestand und Abbild. Die Reihe braucht **0,6 s**,
  läuft in einem frischen Klon, schreibt nichts und geht nicht ins Netz; was ein gebautes Erzeugnis
  braucht, wird übersprungen statt zu scheitern.

      python3 -m unittest discover -s tests -t .

  Beim ersten Lauf gefunden und behoben – alles bisher stillschweigende Fehler, denn die
  Sprachdateien werden **zeilenweise** gelesen (`set [lindex $line 0] [lindex $line 1]`) und melden
  nichts:

  | Fund | Wirkung |
  |---|---|
  | `deutsch.tcl` schrieb `set ::playerdict::mc::WebSource …` | der Leser setzte eine Variable namens `set`; die deutsche „Webquelle" kam nie an |
  | `Option(pgn,use_strict_pgn_standard` ohne `)` in en/es/hu/sv | der Eintrag wurde nie gesetzt, die Beschriftung blieb auf der Vorgabe |
  | `ChooseAnother{Piece,Square}Style` hieß in en/es/it/hu/sv noch `CannotUse…WorkingSet` | der zweite Satz überschrieb den ersten: der Dialog zeigte den Hinweis zweimal und die eigentliche Meldung nie |
  | `Reason(Unterminated)` in it/hu/sv doppelt, die erste Zeile mit **spanischem** Text | Überrest einer Kopie |
  | `ImportingFile(pgn)` in sv doppelt, die zweite meinte die Datenbank | → `ImportingFile(db)` |
  | drei Zeilen mit nicht vorangestelltem `#` (es, hu, sv) | wurden nicht übersprungen, sondern als Zuweisung ausgeführt |
  | `hu/Contents.dat` hatte eine Klammer zu viel | `catch { source … }` schluckte es: das ungarische Inhaltsverzeichnis war **leer** |
  | `sv/Welcome.html` und `sv/Overview.html` fehlten | schwedische Nutzer bekamen die englische Begrüßungsseite, obwohl die Übersetzung vorlag |

  Die beiden schwedischen Seiten sind mit `make_html.tcl` aus den vorhandenen `.txt` erzeugt,
  `hu/Contents.dat` mit `make_contents.tcl` neu – die Handfassung hatte eine Gruppe geöffnet und
  nicht geschlossen.

  Noch offen und darum als benannte Altlast im Wächter eingetragen: **drei Commits vom 23.09.2026
  tragen eine persönliche Mailadresse** statt der noreply-Adresse. Sie entstanden auf einem anderen
  Rechner, bevor die Identität global gesetzt war, und liegen seitdem im öffentlichen Spiegel; zu
  ändern wäre das nur durch Umschreiben der Historie und einen Force-Push.

## 26.10.05

- **b1** – **expat auf 2.9.0 gezogen (drei CVEs) und den einen offenen XML-Pfad geschlossen.**

  Die Abhängigkeitsprüfung meldete expat 2.8.4 → 2.9.0. Die Meldung verschwieg, dass auch **2.8.5** dazwischenliegt, und damit das Wesentliche: zwischen Baumstand und 2.9.0 liegen **drei CVEs**. Aus dem Original-Changelog, nicht aus einer Zusammenfassung:

  | CVE | aus | betrifft Scidc |
  |---|---|---|
  | **CVE-2026-93990** – fehlerhaftes UTF-16 wird durchgereicht statt abgewiesen, **CVSS 9.8** | 2.8.5 | nur über den SVG-Pfad, siehe unten |
  | CVE-2026-102633 – Integer-Überlauf in `expat_realloc` **auf 32 Bit** | 2.9.0 | nein, das AppImage ist x86_64 |
  | CVE-2026-77214 – `len`-Prüfung in `XML_ParseBuffer` | 2.9.0 | nein, der Baum ruft `XML_ParseBuffer` nirgends auf |

  **Der Austausch war nicht nur ein Kopiervorgang.** 2.9.0 ändert die Dateiliste von `lib/`: `hash_table.h` ist neu, und aus dem bloß eingebundenen `xcsinc.c` wurde eine **eigene Übersetzungseinheit** `xcs.c` (+ `xcs.h`) – sie steht in expats `libexpat_la_SOURCES`. Ohne `xcs.o` in `LIBOBJS` fehlten beim Binden die XCS-Symbole. Die von Hand gepflegte `expat_config.h` blieb unberührt; die dort entfallenen Schalter `XML_ATTR_INFO` und `XML_MIN_SIZE` waren nie gesetzt. Von den in 2.9.0 entfernten bzw. veralteten Funktionen benutzt der Baum nur zwei, beide bloß veraltet: `XML_GetCurrentByteIndex` (`u_html.cpp`) und `XML_GetCurrentLineNumber` (`svg_parser.cpp`) – auf die nicht überlaufenden `…64`-Fassungen umgestellt, bei `u_html.cpp` mit ausdrücklicher Verengung, weil `addPosition` `unsigned` nimmt und `-Werror=narrowing` scharf steht.

  **`svg_parser.cpp:341` erzwingt jetzt die Kodierung.** Von den vier expat-Nutzern war es der einzige mit `XML_ParserCreate(NULL)` – damit erkennt expat die Kodierung aus BOM oder Deklaration und betritt auch den UTF-16-Decoder, also genau den Pfad von CVE-2026-93990. Die übrigen drei (`u_html.cpp`, `db_comment.cpp` ×2, `tcl_misc.cpp`) übergaben längst eine Kodierung. Erreichbar war das nur schmal: das zur Laufzeit geparste SVG kommt aus fest eingebauten Tcl-Vorlagen (`board-piece.tcl`, `board-stuff.tcl`), in die nur Farben eingesetzt werden, und **keine der 35 ausgelieferten `.dat`** enthält einen `svg_`-Block. Ein fremder Figurensatz in `~/.scidc-beta/themes/` darf aber einen mitbringen (`board-pieceset.tcl`). Die Vorgabe kostet nichts und nimmt den Pfad heraus.

  **Geprüft.** Tarball gegen das `digest`-Feld der API (`sha256:1e637186…`), Dateiliste identisch zu `lib/` ohne die vier Fremdbausystem-Dateien. Im Binary steht `expat_2.9.0`, `XML_GetAttributeInfo` fehlt in `libexpat.a` (2.9.0 hat es entfernt), beide `…64`-Funktionen sind gebunden. Bau ohne Warnung. Alle **vier** expat-Nutzer am laufenden Programm durchgespielt: Start ohne Ausnahme (dabei läuft der SVG-Parser für das Brett), `::scidc::misc::xml tokenize` mit Umlaut und Entität, `::scidc::misc::html search` mit vier nachgerechnet byte-exakten Trefferpositionen (57/71/93/116 bei 155 Zeichen – das belegt die Verengung), und ein Kommentar-Rundlauf durch die Datenbank: Umlaut (`&#x00f6;`), Gedankenstrich (`&#x2014;`), `&` und maskierte spitze Klammern kommen unverfälscht zurück.

  **Tcl/Tk bleibt auf 9.0.4.** Die Prüfung meldet 9.1.0, aber das ist kein Patch, sondern ein Reihenwechsel – erschienen am 30.09., laut Ankündigung „the first stable release of Tcl 9.1". `src/tk/` übersetzt gegen **interne** Tk-Header, und genau die ändern sich über eine Feature-Reihe. Das gehört in eine eigene Sitzung mit `migration.txt`, nicht in die Abhängigkeitspflege. 9.0.4 ist der neueste Stand der 9.0-Reihe.

  Unverändert aktuell: zlib 1.3.2, minizip-ng 4.2.2, libharu, zziplib 0.13.80 und alle sechs Engines.

## 26.09.25

- *(ohne Versionserhöhung)* **TLS-Prüfung in `release.sh`, `tools/forgejo_release.py` entfernt.**

  `release.sh` lief mit fest verdrahtetem `curl -sS -k` – die Zertifikatsprüfung war bei *jedem* Aufruf aus, auch beim Hochladen des Anhangs. Jetzt wird geprüft: liegt `~/.config/scidc/forgejo-ca.pem` (oder `$FORGEJO_CAFILE`), wird dagegen geprüft; `--insecure` schaltet es bewusst ab. Schlägt die Verbindung ohne beides fehl, erklärt die Meldung den Fall und nennt die zwei Wege, statt „API nicht erreichbar" zu melden und damit in die falsche Richtung zu schicken. Dafür musste das `curl`-Ergebnis mit `|| true` abgefangen werden – `set -euo pipefail` brach sonst schon am Rückgabewert ab, bevor die Erklärung erreicht wurde.

  **`tools/forgejo_release.py` ist wieder raus.** Es führte Host, Port und Eigentümer der Forgejo-Instanz als Vorgabewerte im Klartext (`API_HOST`, `OWNER`) – in einer git-getrackten Datei, die der Push-Mirror seit dem 23.09. öffentlich auf GitHub führt. Genau das schließt die Projektregel aus; `release.sh` leitet die Werte deshalb aus `git remote origin` ab, das in `.git/config` bleibt. Unabhängig davon deckte es nur zwei der fünf Schritte ab: kein Tag, **kein `.zsync`-Anhang** (womit die Update-Erkennung der Verwalter ins Leere liefe), keine Gegenprobe und kein GitHub-Release. Seine TLS-Behandlung war der bessere Teil – die ist jetzt in `release.sh`.

  Die zwei Tage öffentlicher Instanzdaten bleiben in der Historie; ein erneutes Umschreiben wurde bewusst nicht gemacht.

- **b2** – **FIDE-Schnellschachwertung wird jetzt mit übernommen** – und dabei ein Altfehler behoben, der jede siebte Zeile unbrauchbar machte.

  Bisher las `update-fide-players.py` aus der FIDE-XML **nur `<rating>`** (Standard). `<rapid_rating>` und `<blitz_rating>` kamen im Skript kein einziges Mal vor, und ein `if rating <= 0: continue` verwarf jeden Spieler ohne Standardwertung **vollständig**. Gemessen an der heutigen Liste: von 1 922 983 Einträgen haben 566 829 eine Standardwertung, 473 538 eine Rapid- und 314 680 eine Blitzwertung; 219 156 Spieler haben Rapid oder Blitz, aber keinen Standardwert – die waren im Lexikon nicht auffindbar.

  **Rapid ist jetzt dabei, Blitz bewusst nicht.** `rating::Rapid` existiert in `db_common.h`, `Player` hat dafür ein eigenes Fach, und Sortierung wie Filter sind in `db_selector.cpp` längst verdrahtet – gefüllt wurde es bisher nur aus PGN-Tags (`WhiteRapid`/`BlackRapid`), von keiner Wertungsliste. Für Blitz gibt es **keinen** `rating::Type`, und die ersten sieben Werte des Enums stimmen mit Scids Nummerierung überein; das wäre eine Formatänderung, keine Zeile.

  Umgesetzt: zwei Spalten **hinten angehängt** (`[73:78]` Rapid, `[78:84]` Rapid-Partien), damit die ersten 72 Spalten ihre Bedeutung behalten und eine ältere Liste weiter lesbar bleibt. `parseFideRating` liest ab Spalte 73 nur, wenn die Zeile lang genug ist, und legt den Wert über `setLatestRating(rating::Rapid, …)` ab. Die Mindestwertung prüft nun den **besseren** der beiden Werte, sonst fielen Rapid-only-Spieler direkt wieder heraus.

  **Dabei gefunden: 9-stellige FIDE-IDs zerschossen das Format.** Das ID-Feld war als `f"{fideid:8d}  "` geschrieben – 8 Ziffern plus zwei Leerzeichen. FIDE vergibt längst 9-stellige IDs (`5xxxxxxxx`); bei denen lief die ID über und schob **jede** folgende Spalte um eins nach rechts. Der Parser las die Wertung dann an der falschen Stelle, fand dort ein Leerzeichen und verwarf den Spieler über die Mindestwertung. Betroffen waren **104 962 von 743 045 Zeilen (14 %)** – ein stiller Datenverlust, der nichts mit dieser Änderung zu tun hat, sie aber für jeden siebten Spieler wirkungslos gemacht hätte. Das Feld ist jetzt auf 10 Zeichen aufgefüllt statt auf 8 gerechnet; der Name beginnt damit unabhängig von der ID-Länge bei Spalte 10.

  **Geprüft mit echtem Download:** 743 045 Spieler (vorher 566 829), davon **566 829 mit Standard und 473 538 mit Rapid** – beides deckt sich aufs Stück mit der Zählung direkt aus der XML. **Null fehlausgerichtete Zeilen** (vorher 104 962). Am laufenden Programm über `::scidc::player::info … -ratings {Elo Rapid}` gegengeprüft: `Nepomniachtchi, Ian` liefert `Elo=2719 Rapid=2729` wie in der Datei; `Adarlo, Michael` (nur Rapid) ist mit `Elo=0 Rapid=2230` jetzt überhaupt erst vorhanden; `Absalon, Adam` (9-stellige ID) liefert `2003 / 1989` statt wie bisher verworfen zu werden. Das Lexikon zählt 780 912 Einträge, keine Ausnahme beim Laden.

  Das Archiv wächst dadurch von 11,6 auf 16,7 MB. Im Spielerlexikon lässt sich die zweite Wertungsspalte (`rating2:type`, Vorgabe DWZ) auf `Rapid` stellen.

- **b1** – **DWZ-Quelle im Spielerlexikon war tot.** `update-dwz-players.py` lud von
  `dwz.svw.info/services/files/export/csv/LV-0-csv_v2.zip`. Der Host antwortet zwar noch, der
  Export-Pfad liefert aber **404** – der Fehler sah deshalb nach einer Netzstörung aus, nicht nach
  einer verschobenen Datei. Ersetzt durch die offizielle Adresse, die die Download-Seite des
  **Deutschen Schachbundes** selbst verlinkt:

  ```
  https://www.schachbund.de/files/wertungsportal/downloads/export/csv/LV-0-csv.zip
  ```

  Sie wird täglich um 04:15 neu erzeugt (das geladene Archiv trug genau diesen Zeitstempel), liegt
  ohne Weiterleitung direkt auf `schachbund.de` und enthält dieselben drei CSV-Dateien plus eine
  `README.txt` mit der Formatbeschreibung.

  **Zwei Dinge mussten mit:**

  1. **Drei Spalten heißen anders** – `VKZ` → `ZPS`, `Mgl-Nr` → `Mitgliedsnummer`,
     `Spielername` → `Name,Vorname` (die Kopfzeile enthält das Komma selbst und ist deshalb
     gequotet). Das Skript löst die Namen jetzt über eine Aliastabelle auf und akzeptiert beide
     Schreibweisen, damit ein erneuter Wechsel es nicht wieder bricht; fehlt eine Spalte, nennt die
     Fehlermeldung die tatsächlich vorhandenen.
  2. **Die Kodierung ist windows-1252, nicht Latin-1.** Die Datei nutzt den cp1252-exklusiven
     Bereich 0x80–0x9F tatsächlich – 22 Bytes, überwiegend `š`/`Š` und das typografische Apostroph.
     Als Latin-1 gelesen wurden daraus **Steuerzeichen mitten im Namen**: `Timošenko` wurde zu
     `Timo<9A>enko`, `Šakota` zu `<8A>akota`. Gelesen wird jetzt cp1252; geschrieben weiterhin
     Latin-1, weil `Player::parseDwzRating` (`db_player.cpp:2508`) einen
     `sys::utf8::Codec::latin1()` davorhängt. Die 27 Zeichen, die Latin-1 nicht kennt, werden über
     eine Tabelle sinnvoll ersetzt (`š`→`s`, `’`→`'`, …) statt zu `?` zu verfallen.

  Mitgezogen: der Bestätigungstext des Dialogs nannte `dwz.svw.info` (jetzt `schachbund.de`), und
  die Quellenliste im Aktualisierungsfenster zeigte die tote URL.

  **Geprüft mit echtem Download:** 73 987 Spieler in 0,6 s – die vorhandene Liste von Juni hatte
  73 943 Zeilen, es ist also dieselbe Datenbasis. Die Ausgabe erfüllt jede Bedingung von
  `parseDwzRating`: keine Zeile kürzer als 33, Position 28 stets eine Ziffer, Position 0 stets
  `0-9`/`A-L`, **null Steuerzeichen**, gültiges Latin-1. `::scidc::app::load dwz` liest sie ohne
  Ausnahme ein. Die FIDE-Quelle wurde bei der Gelegenheit mitgeprüft und ist unverändert
  erreichbar (50 MB, HTTP 200) – wichtig, weil `UpdatePlayerData` bei einem fehlenden Skript den
  **gesamten** Update abbricht, auch FIDE.

  **Kein Fehler, nur zur Klarstellung:** der Filter `A`–`L` auf das erste Zeichen der ZPS
  (im Skript *und* in `db_player.cpp`) schließt 226 Einträge mit Landesverband `M` aus. Das ist
  „Die Schwalbe", die Vereinigung für Schachkomposition – keine Spielgemeinschaft, und ihr
  Ausschluss aus einer DWZ-Spielerliste ist richtig.

## 26.09.18

- **b5** – **Elo-Spalten in der Partienliste ließen sich nicht verbreitern** – und mit ihnen fünf weitere. `tcl/widgets/table.tcl` entschied über die Ziehbarkeit einer Spalte mit einer Zeile:

  ```tcl
  if {$opts(-minwidth) == $opts(-maxwidth)} { set resizable no } else { set resizable yes }
  ```

  Das Paar `(0, 0)` heißt in den Spaltentabellen aber **„keine Schranken"**, nicht „feste Breite" – die Zeile direkt darunter liest `maxwidth <= 0` ausdrücklich als unbegrenzt. So deklarierte Spalten wurden trotzdem als fest eingestuft, bekamen `-resize no`, und ein Zweig weiter unten zog zusätzlich `minwidth` auf die Breite hoch: sie waren exakt festgenagelt. Am laufenden Programm gemessen hatte `whiteRating1` `-resize 0` bei `-width 42` und `-minwidth 48`.

  Betroffen waren in `gametable.tcl` alle ohne Grenzen deklarierten **Textspalten**: beide Elo-Spalten je Farbe, die Wertungsart, Titel, FIDE-ID, IDN und Stellung. Fest bleibt eine Spalte jetzt nur noch, wenn eine echte Obergrenze angegeben ist und mit der Untergrenze zusammenfällt (`result` mit 5/5), oder wenn die Breite in **Pixeln** steht und keine Schranken gesetzt sind – das sind durchweg die Symbolspalten (14px/18px/30px: Geschlecht, Typ, Kennzeichen, Beendigungsart …), bei denen eine Breitenänderung nichts zu zeigen hätte.

  **Geprüft am laufenden Programm**, vorher/nachher über `column cget`: die sechs Textspalten stehen nun auf `-resize 1` mit `-minwidth 0`, und `whiteRating1` nimmt eine Breite von 30 an, die die frühere Untergrenze von 48 hochgeklemmt hätte. `result`, `whiteType`, `whiteSex` und `deleted` behalten `-resize 0`; `flags`, `number`, `whiteCountry` und `white` sind unverändert ziehbar. Die Spielerliste zeigt weiterhin 9 von 12 Spalten ziehbar. **Nicht geprüft:** ein tatsächlicher Mausvorgang an der Spaltenkante – nachgewiesen ist der Optionszustand, den TkTreeCtrl für den Ziehgriff auswertet.

- *(ohne Versionserhöhung)* `release.sh`: der neue zsync-Upload rief `http_body` als Pipe auf statt mit Argument (`http_body() { sed '$d' <<<"$1"; }`) – der erste Lauf brach nach dem AppImage-Anhang mit „`$1` ist nicht gesetzt" ab. Beide Stellen holen die Antwort jetzt wie der übrige Code erst in `RESP`. Das Release **b4** wurde danach mit `--force` vervollständigt.

- **b4** – **AppImage meldet jetzt selbst, wo es Aktualisierungen gibt.** Gear Lever fand keine – aus drei voneinander unabhängigen Gründen, alle am installierten Paket und an der GitHub-Schnittstelle nachgemessen:

  1. Der ELF-Abschnitt **`.upd_info` war leer**. Gear Lever liest ausschließlich diesen Abschnitt oder eine von Hand eingetragene Quelle (`UpdateManagerChecker.check_app_embedded_url` ruft dafür `readelf --string-dump=.upd_info` auf). Am Dateinamen oder an der Dateigröße erkennt es nichts. Ohne den Abschnitt gibt es schlicht keine Quelle.
  2. **`/releases/latest` antwortet mit „Not Found"**, weil hier jedes Release als Vorabversion veröffentlicht wird – es sind Betas. Genau diese Adresse fragt ein Verwalter beim Standardfeld `latest` ab, und sie lässt Vorabversionen aus. Deshalb steht im eingebetteten Text **`latest-pre`** statt `latest`: dann listet Gear Lever alle Releases auf und nimmt die neueste (`GithubUpdater.does_allow_prereleases`). Das ist eine Erweiterung von Gear Lever, keine AppImage-Spezifikation – verloren geht dadurch nichts, denn mit durchweg als Vorabversion markierten Releases fände auch das spezifikationstreue `latest` nichts.
  3. Es gab **keinen `.zsync`-Anhang**. Der eingebettete Suchausdruck endet darauf, der Verwalter sucht in den Anhängen danach, streicht die Endung und lädt das so benannte AppImage. Ohne diesen Anhang findet er nichts – auch wenn das AppImage selbst im Release liegt.

  `build-appimage.sh` ruft `appimagetool` nun mit `-u` auf; `zsyncmake` dafür liegt im appimagetool-Bundle und muss nicht im System stehen. Über `APPIMAGE_UPDATE_INFO` lässt sich der Text überschreiben, mit leerem Wert das Einbetten abschalten. `release.sh` lädt die erzeugte `.zsync` als zweiten Anhang hoch – auf **beiden** Seiten, mit derselben `--force`-Behandlung wie beim AppImage; fehlt sie (ältere Stände), läuft das Skript weiter und meldet es.

  **Was das für bereits installierte Kopien heißt:** Gear Lever liest `.upd_info` aus der *installierten* Datei. Ein vor b4 installierter Stand bleibt deshalb ohne Quelle – er muss einmal von Hand durch b4 ersetzt werden (oder die Quelle einmalig in Gear Levers Update-Einstellungen eingetragen: Github, `odomiel/Scidc`, Muster `Scidc-*-x86_64.AppImage`, Haken bei den Vorabversionen). Ab b4 geht es von allein.

  **Nebenbei geklärt:** b2 und b3 waren auf das Byte gleich groß (33 408 192). Das ist kein Fehler und war auch nicht der Grund für die ausbleibende Aktualisierung – squashfs füllt das Abbild auf ein Vielfaches von 4 KiB auf, und beide Stände lagen im selben Block (Nutzdaten 33 210 934 gegenüber 33 211 922 Bytes).

- **b3** – **Import in eine Scid-Datenbank war auf zwei Wegen unmöglich** – aus den beiden Protokollen in `fehler/`. Beide Male ging es um dieselbe Zieldatei `persDatenbank_02042023.si5`.

  **`.sci` → `.si5` brach hart ab:** `precondition violation: illegalRejected || !isScidFormat(format())` (`db_database.cpp:1696`). `import.tcl` setzt `-illegal 1` (mit einem `# TODO`, das Ankreuzfeld gibt es nie gegeben), und `cmdImport` machte daraus `illegalPtr = nullptr`. Ohne Zähler exportiert `Database::exportGames` aber *alles*, auch Partien mit illegalen Zügen – und genau die können die Scid-Formate nicht darstellen, weshalb `importGames`/`copyGames` für ein Scid-Ziel den Zähler zur Vorbedingung machen. Bei einem Scid-Ziel wird der Wunsch jetzt übergangen: aussortieren und zählen ist dort die einzig mögliche Behandlung. Steht das Ziel noch nicht offen, wird der Zähler vorsichtshalber ebenfalls übergeben.

  **`.si5` → `.si5` meldete `unsupported extension ''`** – gleich drei Fehler auf einmal:

  1. In der Erweiterungsliste von `cmdImport` stand `sci || si3 || si4`, **`si5` fehlte** – der bekannte SI5-Nachrüstfall.
  2. `si3::Codec::doOpenProgressive` war von den vier Öffnungswegen der **einzige ohne `m_isVersion5`-Zweig**. SI5 führt weder Magic in Index- und Namensdatei noch einen Index-Kopf, und seine Namensbasis hat ein eigenes Format; der Aufruf scheiterte also schon beim Öffnen. Ergänzt wurden der Zweig, die Partienzahl aus der Dateigröße (`Dateigröße / m_indexEntrySize`, wie in `decodeIndex`) und `gameInfoList().resize(1)` – im progressiven Betrieb hält die Liste genau einen wiederverwendeten Eintrag, was sonst `readIndexHeader` erledigt. Ebenso addierte `readIndexProgressive` den Kopf-Versatz bedingungslos, während `writeIndexEntry` und `updateIndex` längst `(m_isVersion5 ? 0u : m_headerSize + 8u)` rechnen.
  3. Der Optionsparser von `cmdImport` war ein `if` statt einer Schleife und wertete nur das *letzte* Optionspaar aus – `-encoding` blieb wirkungslos. Dem zweiten `if` fehlte zudem das `else`, sodass `-encoding` als letzte Option „unexpected option '-encoding'" gemeldet hätte. Nur die Reihenfolge in `import.tcl` verdeckte das.

  **Warum die Meldung leer war – und warum das weit über den Import hinausgeht:** `tcl::appendResult` (`tcl_base.cpp:535`) rief `Tcl_ObjPrintf(format, args)` auf. `Tcl_ObjPrintf` ist **variadisch und nimmt keine `va_list`** entgegen; übergeben wurde damit die `va_list`-Struktur selbst als erstes Formatargument. Jedes `%s` las daraus das `gp_offset`-Feld als Zeichenkette – ein einzelnes Byte `0x08`. Am laufenden Programm nachgemessen: die Bytes der Meldung waren `27 08 27`, also `'` `\b` `'`. Das betraf **jede formatierte Meldung der C++/Tcl-Brücke**, nicht nur den Import: „cannot open file ''", „unexpected option ''", „unsupported extension ''" – 18 Aufrufstellen in zwei Dateien nannten nie den Wert, um den es ging. Es gibt keine öffentliche `va_list`-Fassung von `Tcl_ObjPrintf`, also wird jetzt mit `vsnprintf` selbst formatiert (Stapelpuffer, bei Bedarf Heap statt Abschneiden).

  **Geprüft am laufenden Programm**, beide Fälle aus `fehler/` mit den echten Dateien (Arbeitskopien, Originale unberührt): `.si5` → `.si5` bringt die Zieldatenbank von 177 auf 186 Partien, `.sci` → `.si5` weiter auf 194 – keine Ausnahme im Protokoll. Frisch geöffnet meldet die Zieldatei 194 Partien, 117 Spieler, 113 Veranstaltungen, 20 Orte, Codec `si5`; Index und Namensbasis sind also konsistent zurückgelesen. Als Regressionsprobe ein `.si5` → `.sci`-Import (8 → 17 Partien), damit `-illegal 1` dort weiterhin greift. Die Meldungen nennen jetzt ihren Wert (`unsupported extension 'quatsch'`, `cannot open file '/x/foo.pgn'`).

  **Nicht behoben:** `cmdImport` fängt das Öffnen der Quelle mit `catch (...)` ab und ersetzt jeden Grund durch „cannot open file". Genau das verbarg hier den eigentlichen Codec-Fehler. Und `::memset(rejected, 0, sizeof(accepted))` in derselben Funktion ist ein Übertragungsfehler – folgenlos, weil beide Felder gleich groß sind.

- **b2** – **Falsche Fehlermeldung beim Speichern/Ersetzen einer Partie.** Wies der Dialog einen Feldeintrag zurück, nannte er als Grund die Turnierdatums-Regel („Die Differenz zwischen dem Partiejahr und dem Turnierjahr muss kleiner als 4 sein") – ganz gleich, welches Feld es tatsächlich war. Im ausgelösten Fall stand die Meldung unter „in Sektion 'Schwarz'", also beim Geschlecht/Typ des Schwarzspielers, wo ein Turnierdatum nichts zu suchen hat.

  Zwei Zweige in `CheckFields` (`tcl/save-replace.tcl`) bauten die richtige Meldung – `Feld '<Name>': '<Wert>' ist kein gültiger Eintrag.` – und **überschrieben sie in der nächsten Zeile** mit `mc::InvalidEventDate`, statt sie an `MakeMessage` weiterzureichen. Zwei Zeilen darüber steht das korrekte Muster; es war offenbar beim Kopieren nicht mit angepasst worden. Betroffen waren neun Tags: `Result`, `WhiteSex`, `BlackSex` sowie `EventCountry`, `EventType`, `Termination`, `Mode`, `TimeMode`, `ECO`. Die Sektionsangabe war die ganze Zeit richtig – `MakeMessage` leitet sie aus dem Feldnamen ab (`black-sex` → `Section(black)` → „Schwarz") –, nur der Meldungstext war der falsche. Genau diese Diskrepanz machte den Fehler sichtbar.

  `mc::InvalidEventDate` wird jetzt nur noch an der einen Stelle benutzt, an der es hingehört: der echten Prüfung `abs($dy - $ey) > 3`.

  **Geprüft:** Quelle und erzeugtes Bundle stimmen überein (4 korrekte Zuweisungen, 1 verbliebene Turnierdatums-Meldung), die Sektionsableitung wurde bis in `deutsch.tcl` nachvollzogen. **Nicht geprüft:** der Dialog selbst wurde nicht erneut am laufenden Programm durchgespielt – nachvollzogen ist der Codepfad, nicht die Interaktion.

  **Nicht behoben, aber dabei aufgefallen:** Das Geschlechtsfeld (`tcl/widgets/genderbox.tcl:93`) nimmt jede Eingabe an. Sein `-validatecommand` lautet `[string is alpha %P] || [regexp {[-]*} %P]`, und der zweite Teil trifft wegen `*` auf **jede** Zeichenkette zu, auch die leere – die Prüfung ist damit wirkungslos. So gelangt beliebiger Text in das Feld, den `valid?` anschließend zurückweist. Das erklärt, wie der ungültige Eintrag überhaupt entstehen konnte. Eine Korrektur würde Tastatureingaben blockieren, die heute durchgehen, und ist deshalb eine eigene Entscheidung. Ebenfalls offen: `genderbox::Setup` löscht die Auswahlliste vor dem Neubefüllen nicht, sodass sie bei jedem `<<LanguageChanged>>` um vier Einträge wächst.

- *(ohne Versionserhöhung)* `release.sh`: **Wettlauf mit dem Mirror endgültig entschärft.** Die Korrektur aus 26.09.17 sah nach, ob der Tag schon auf GitHub ist — aber `sync_on_commit` arbeitet **asynchron**, und beim Release von b1 war er noch unterwegs. Also wurde doch ein zweiter Abgleich angestoßen, GitHub wies den Tag ab („reference already exists"), und der Mirror trug wieder einen Fehler ein. Schritt 5 wartet jetzt bis zu 40 Sekunden auf den Mirror und stößt nur an, wenn er diese Frist verstreichen lässt.

- **b1** – **41 Texturen entfernt (67 Dateien, 3,8 MB)** — und zwar die, die nur über den Texturbrowser erreichbar waren: von keinem Brett-Thema genannt und in keiner Paarung in `preferences.dat`. Damit gehen genau die Dateien mit der schwächsten Herkunft: die Flickr-Datei, die beiden hash-benannten, die „thumbnail" heißt, und drei der CGTextures-Dateien. **Kein Thema ändert sich dadurch.** Das AppImage schrumpft von 35 auf **31,9 MB**.

  **Eine Korrektur vorweg, weil ich zuerst falsch lag:** ich hatte berichtet, 46 Texturen seien „nirgends referenziert" und damit tote Fracht. Das war falsch — `tcl/board-texture.tcl:401` durchsucht das Verzeichnis sehr wohl (`glob -directory $dir`), und meine Suche nach `glob.*texture` fand das nicht, weil die Variable schlicht `$dir` heißt. Außerdem hatte ich 24 Themendateien unter `tcl/themes/piece/` übersehen. **Tote Texturen gibt es nicht** — alle sind dem Benutzer zugänglich, und Löschen ist eine Produktentscheidung, keine Aufräumarbeit. Entfernt ist deshalb nur, was keine vorkonfigurierte Ansicht kostet.

  **Was wir jetzt über die Texturen wissen**, steht in `COPYRIGHT`: die Dateinamen weisen auf eine im Netz zusammengetragene Sammlung — CGTextures (`WoodFine0001_S.jpg`, deren `_S`-Kleinformat, 13 Dateien), Flickr (`2274499870_9617a0512f_b.jpg`), Inhaltshashes, Stockfoto-Vorschauen (`_std`), Produktcodes von Boden- und Steinhändlern. Von 151 JPEGs tragen 58 Adobe-Blöcke, 41 IPTC und 25 XMP — aber **kein einziges gefülltes Urheber- oder Copyright-Feld**, nur Werkzeugspuren.

  **`build-appimage.sh` gleicht Texturen jetzt mit Löschen ab.** Bloßes Kopieren hätte die entfernten Dateien im Paket stehen lassen, und weil der Browser das Verzeichnis durchsucht, wären sie weiter sichtbar gewesen — dieselbe Falle wie bei Logo und Flaggen, nur diesmal andersherum.

  Nebenbei aufgefallen: `preferences.dat` verweist auf `OKP810.png`, eine Datei, die **nie** im Repository war. Ein Verweis ins Leere aus dem Scidb-Erbe, nicht von dieser Änderung verursacht.

  Am laufenden Programm geprüft: der Browser listet 78 + 84 + 58 Texturen, die entfernte `patterncooler-01.png` ist weg, die von `Kitsch.dat` benötigte `patterncooler-25.png` ist da, keine Fehler beim Start.

## 26.09.17

- **b8** – **Die Flaggen sind ausgetauscht.** 275 der 289 Dateien in `tcl/flags/` und 153 der 156 eingebetteten quadratischen Symbole stammen jetzt aus **gemeinfreien Vorlagen von Wikimedia Commons** — 271 Public Domain oder CC0, vier mit Namensnennung. Die alten kamen laut `tcl/flags/readme` von `addgadget.com`, einer Seite ohne Lizenzangabe, die es nicht mehr gibt.

  **Die 16×11-Flaggen der Oberfläche blieben unangetastet** — sie sind nachweislich der famfamfam-Satz und gemeinfrei. Sie zu ersetzen wäre Selbstzweck gewesen und hätte ihre feine Schattierung gekostet.

  **Der Plakettenstil ist nachgebaut, nicht aufgegeben.** Die alten 72×72er sind runde Glasplaketten mit Glanzverlauf und dunklem Ring — ein schlichtes Rechteck hätte den Bruch sichtbar gemacht. Da weder Pillow noch ImageMagick im Baum sind, habe ich einen kleinen PNG-Codec geschrieben (`tools/png.py`) und die Plakette in `tools/make-flags.py` nachgerechnet: Flagge füllend einpassen, Glanz oben, Abdunklung unten, Ring außen, weiche Kante.

  Vier Dinge, die unterwegs auffielen und ohne Gegenprobe durchgegangen wären:

  - **Tks SVG-Leser kennt `<use>` nicht.** Chinas Flagge verlor dadurch vier ihrer fünf Sterne. Gelöst, indem nicht die SVG selbst gerastert wird, sondern die **von Wikimedia gerenderten PNGs** geholt werden — deren Rasterer macht es richtig.
  - **Nepals Wimpelform** hat durchsichtige Ecken, die im Kreis schwarz wurden. Flaggen mit nennenswerter Transparenz werden jetzt *eingepasst* statt füllend beschnitten, und Durchsichtiges wird auf Weiß gelegt.
  - **Wikimedias Vorschaubilder sind 2-Bit-Paletten**, mein Codec kann 8 Bit — Tk normalisiert sie in einem Zwischenschritt.
  - **Python wartete 30 Sekunden pro Abruf auf IPv6**, bevor es auf IPv4 zurückfiel: 266 Dateien hätten über zwei Stunden gebraucht. Mit `curl -4 --parallel` sind es **0,7 Sekunden**. Das steht so in `tools/flag-fetch.sh`, damit es niemand erneut herausfinden muss.

  **Und die Sync-Falle schlug wieder zu**: `build-appimage.sh` glich `tcl/flags/` nicht ab, das AppImage hätte die alten Flaggen behalten. Ergänzt, wie zuvor für `images/`.

  **Nicht ersetzt: 14 Dateien.** Zwölf sind Platzhalter ohne reale Flagge (`At Sea`, `Aboard Aircraft`, `Unknown`, `Mixed Team` …), zwei sind Verbandszeichen — `ASE` ist das ASEAN-, `FID` das FIDE-Emblem. Beides unterliegt dem Markenrecht, nicht der Gemeinfreiheit von Hoheitszeichen. In `COPYRIGHT` steht das jetzt namentlich, ebenso die vier Flaggen mit Auflagen.

  Am laufenden Programm geprüft: die Symbole aus `::country::icon::16x16/22x22/32x32` herausgeschrieben und angesehen. `tcl/flags/` schrumpft von 2,7 auf 1,9 MB.

- **b7** – **Der Widerspruch bei den Flaggen war keiner.** `tcl/flags/readme` nannte `addgadget.com`, der Über-Dialog famfamfam — beide hatten recht, sie beschreiben **verschiedene Sätze**. Aufgefallen ist es an den Maßen: die Dateien in `tcl/flags/` sind **72×72** und nach IOC-Codes benannt, der famfamfam-Satz dagegen 16×11 nach ISO-Codes. Genau 16×11 haben die **eingebetteten** Flaggen in `tcl/utils/countries.tcl`.

  **Nachgewiesen statt vermutet:** famfamfam.com existiert nicht mehr, aber über einen Spiegel ließen sich fünf Flaggen (de, fr, it, jp, us) herunterladen — alle fünf sind **byteweise identisch** mit unseren eingebetteten. Die Lizenz des Satzes lautet: *„These icons are public domain, and as such are free for any use (attribution appreciated but not required)."* Die erbetene Nennung leistet der Über-Dialog mit Mark James bereits.

  Dabei kam eine **dritte** Quelle zum Vorschein, die ich vorher übersehen hatte: `countries.tcl` ist durch Kommentarmarken in Abschnitte geteilt — 34 Flaggen ohne Quellenangabe, **248 von famfamfam**, und **156 von iconfinder.com**. Letzteres ist eine Sammelseite mit unterschiedlichen Bedingungen je Satz; die Nennung allein sagt also nichts über die Lizenz.

  Stand danach: von den Flaggen sind **248 geklärt** (gemeinfrei, belegt), 156 + 34 eingebettete und die 289 Dateien aus `tcl/flags/` bleiben offen. `COPYRIGHT` führt das jetzt so auf, samt der Feststellung, dass `addgadget.com` nicht mehr existiert.

- *(ohne Versionserhöhung)* `release.sh`: **Wettlauf mit dem Mirror behoben.** Beim Veröffentlichen von b6 meldete Schritt 5 „Mirror-Abgleich nicht anstossbar (HTTP 500)". Ursache: seit der Mirror auf `sync_on_commit` steht, schiebt Forgejo den Tag schon beim Push aus Schritt 1 nach GitHub. Der danach zusätzlich angestoßene Abgleich versuchte denselben Tag ein zweites Mal — GitHub wies ihn ab („reference already exists"), und Forgejo vermerkte einen **fehlgeschlagenen Abgleich**. Für die Veröffentlichung folgenlos, aber der Fehlereintrag hätte später ein echtes Problem verdeckt. Schritt 5 sieht jetzt erst nach, ob der Tag drüben schon da ist, und stößt nur dann einen Abgleich an, wenn nicht.

- **b6** – **`COPYRIGHT` dokumentiert jetzt auch die Bilddaten** – und zwar einschließlich dessen, was *nicht* bekannt ist. Die Datei führte bislang 18 Einträge, allesamt Code, während rund 700 Bilddateien und 1306 base64-eingebettete Bilder ohne jede Angabe mitgingen. Der neue Abschnitt ist ein Statusbericht, keine Unbedenklichkeitserklärung.

  Beim Zusammentragen stellte sich heraus, dass **die Lage deutlich besser ist als der erste Befund vermuten ließ** – ich hatte die vorhandene Dokumentation unterschätzt. Die 35 Figurensätze tragen alle einen GPL-Kopf von Gregor Cramer, und 20 davon nennen die Schriftvorlage, der sie folgen (Marroquin, Bentzen, Burnett, Brown, Leschemelle, Scott, Poisson). Der Über-Dialog würdigt Brett-Designs, Flaggen, Figurensätze und Schriften mit Namen und Quell-URL. Schriftdateien werden gar keine ausgeliefert.

  **Wirklich undokumentiert sind vier Blöcke:** die Texturen (287 Dateien, 22 MB – der größte und am schlechtesten belegte Posten), die rund 1300 Oberflächensymbole (kein Gestalter genannt; die Überschrift „Icon design" ist definiert, wird aber nie gerendert), die dekorativen „Motive"-Bilder und die Mauszeiger. Dazu der ungelöste Widerspruch bei den Flaggen: `tcl/flags/readme` nennt `addgadget.com` plus vierzehn „found in the internet" und sechs selbst erstellte, der Dialog dagegen famfamfam – **eine der beiden Angaben ist falsch**, und die Flaggen liegen doppelt vor (Dateien *und* eingebettet in `countries.tcl`).

  Festgehalten ist außerdem, **wo die Bilddaten überhaupt liegen**: sieben Verzeichnisse als Dateien, dazu 1306 eingebettete in 47 Tcl-Dateien, die in keinem Dateisuchlauf auftauchen – genau der Grund, warum der Logotausch dreimal nachfassen musste. Alle Zahlen im Text sind nachgezählt, nicht geschätzt.

  Die Datei wird als `usr/share/scidc-beta/licenses/scidc-COPYRIGHT.txt` mit ausgeliefert, der Statusbericht liegt also im AppImage.

- **b5** – **Die letzte eigene Kopie des alten Logos: das Normalschach-Symbol.** In b4 hatte ich fünf `::icon::NNxNN::logo`-Blöcke ersetzt und angenommen, `variant(Normal)` hänge überall als Alias daran. In **22×22 ist es aber eine eigene eingebettete Fassung** — und genau die nutzt `makeToolbarIcon`, das für die Werkzeugleiste die Größen 22, 16 und 32 heranzieht. Im Datenbankmodul blieb deshalb das alte Motiv stehen.

  Statt weiter einzeln zu suchen, habe ich die Struktur **aus dem Code heraus** ausgewertet statt aus den Pixeln: je Größen-Namensraum aufgelistet, was `logo`, `sci` und `variant(Normal)` sind — eigene Kopie oder Alias. Ergebnis: sechs eigene Kopien, alles andere hängt daran. Ein erster Versuch über Bilderkennung (dunkle *und* blaue Anteile) hatte 50 Fehlalarme geliefert — Flaggen und Eröffnungssymbole haben beides auch.

  **`tools/render-icons.tcl` erneuert die eingebetteten Fassungen jetzt mit.** Das war der eigentliche Fehler: ein Werkzeug, das nur die PNG-*Dateien* pflegt, lässt bei einem Logowechsel genau das stehen, was der Benutzer zu sehen bekommt. Der Lauf ist wiederholbar — zweimal hintereinander ausgeführt ändert sich keine Datei mehr —, und er erzeugte die von Hand gepatchte `icons.tcl` byteweise identisch nach.

  **Am laufenden Programm geprüft**, nicht nur an der Quelle: das Symbol aus `::icon::22x22::variant(Normal)` der laufenden Instanz herausgeschrieben und angesehen. Dabei fast in die dokumentierte Falle getappt — eine noch laufende b4-Instanz fing `send Scidc` ab und meldete die alte Version; erst nach dem Beenden aller Instanzen war die Messung gültig.

- **b4** – **Das alte Logo steckte auch base64-eingebettet im Tcl-Code.** Der Tausch in b2/b3 hatte nur die PNG-*Dateien* erfasst; zwei weitere Fundstellen blieben sichtbar — das Startbild und, wie gemeldet, das Symbol neben einer Scid-Datenbank im Willkommensfenster. Die Prüfsummensuche über das entpackte AppImage konnte sie nicht finden, weil es dort gar keine Bilddateien sind.

  **`tcl/icons.tcl` führt `::icon::NNxNN::logo` in fünf Größen** (16 bis 64) als eingebettetes PNG. Daran hängen mehr Stellen als der Name vermuten lässt: `set sci $logo` macht es zum Dateisymbol für `.sci`, `set variant(Normal) $logo` zum Symbol der Normalvariante, und `app-db-icons.tcl` setzt `Unspecific(16x16)` bis `(48x48)` darauf — genau das erscheint bei einer Datenbank ohne eigenen Typ, also bei einer Scid-Datei. Alle fünf Blobs sind ersetzt; die Aliasse ziehen automatisch mit.

  **Das Startbild ist neu gezeichnet statt geflickt.** Es lag als 570×428-JPEG in `tcl/splash.tcl` — mit dem alten Logo in der Ecke, aber auch Hintergrund, Kurven und Schriftzug sind Scidb-Artwork mit derselben ungeklärten Herkunft wie die übrigen Bilddaten. Ein Übermalen nur des Logos hätte den Rest stehen lassen. Neu ist `icons/scidc-splash.svg`: blauer Verlauf, drei ruhige Bögen, der Springer und der Schriftzug „Scidc". **Der Schriftzug ist als Strichpfade gezeichnet**, weil der SVG-Rasterer von Tk (nanosvg) keine Schrift darstellt.

  `tools/render-icons.tcl` erzeugt jetzt auch das Startbild und bettet es ein — als **PNG statt JPEG**, denn stock-`wish` kann JPEG nicht lesen; der Decoder steckt im geforkten Tk des Programms. Nebenbei schrumpft `tcl/splash.tcl` dadurch von 60 auf 28 KB.

  **Nachgemessen:** die sechs alten Bilddaten aus dem letzten Commit — fünf Logo-Größen und das Startbild — sind im ausgelieferten Bundle nicht mehr auffindbar, die neuen sind es. Geprüft wurde gegen die tatsächlichen Blobs aus `git show HEAD:`, nicht gegen Base64-Anfänge: `iVBORw0KGgoAAAANSUhEUgAAAEAAAABACAYAAACqaXHe` kodiert lediglich „PNG, 64×64, RGBA" und passt auf jedes solche Bild — ein Fehlalarm, der die Suche beinahe entwertet hätte.

- **b3** – Logo überarbeitet: **der Springer ist jetzt eine Figur, kein Tierkopf.** Die erste Fassung zeigte nur einen Kopf und wirkte dadurch organisch statt geschnitzt. Neu sind die Merkmale, die ein Schachstück ausmachen: ein **gestufter Sockel** aus unterer Platte und Ring darüber, darauf Hals und Kopf. Auge und Maul bleiben.

  Die Rücklinie bleibt bewusst **glatt und ohne Mähnenkerben**. Eine facettierte Fassung mit gestufter Mähne sah groß am ehesten nach Holzschnitzerei aus, sägte bei 16 Pixeln aber sichtbar aus und machte die Silhouette unruhig — bei einem Symbol, das überwiegend klein erscheint, gewinnt die ruhige Form. Geprüft wurde an vergrößerten Rastern in 16, 22, 24 und 32 Pixeln, nicht nach Augenmaß am 128er.

  Geändert ist allein `icons/scidc-logo.svg`; `tools/render-icons.tcl` hat daraus wieder alle 17 Dateien erzeugt, und die vier 128er-Fassungen im Baum tragen nachweislich dieselbe Prüfsumme.

- **b2** – **Neues Logo, weil das alte eine GPL-unverträgliche Lizenznotiz trug.** In `icons/` lag „Read Me.rtf" mit dem Satz, die Symbole seien *„free for personal non-commercial use"*. Eine Nicht-kommerziell-Klausel lässt sich nicht in ein GPL-Werk aufnehmen und nicht mit einem öffentlich verbreiteten AppImage ausliefern. Ob sich die Notiz tatsächlich auf die dort liegenden Dateien bezog oder als Überbleibsel aus Scidb liegengeblieben war, ließ sich nicht mehr klären — und genau deshalb ist das Motiv jetzt ersetzt statt weiterverbreitet.

  Das neue Logo ist ein **Springerkopf auf blauer Kachel**, gezeichnet als SVG und damit eigenes Werk unter derselben Lizenz wie das Programm. Der Kopf statt der ganzen Figur ist Absicht: er bleibt bei 16 Pixeln lesbar und setzt sich zugleich vom Scidb-Logo ab. Quelle sind `icons/scidc-logo.svg` (mit Rand) und `icons/scidc-logo-cropped.svg` (randlos für die kleinen Größen, wo die zwei Randpixel spürbar fehlen).

  **Gerastert wird mit der eigenen Abhängigkeit:** Tk 9 liest SVG selbst und schreibt PNG, also kommt der Baum dafür ohne ImageMagick, Inkscape oder Pillow aus — `tools/render-icons.tcl` erzeugt alle **17** Zieldateien in einem Lauf. Denn es war nie *ein* Logo: dieselbe Zeichnung lag in vier Verzeichnissen (`icons/`, `freedesktop.org/`, `tcl/images/`, `tcl/help/images/`), teils als „cropped"-Variante. Die Dateinamen behalten ihr „Scidb"/„scidb" — sie sind Schnittstelle zu `build-appimage.sh`, `freedesktop.org/Makefile`, den Hilfeseiten und dem Tcl-Code; Umbenennen wäre eine eigene Änderung.

  **Dabei ist die dokumentierte Sync-Falle zugeschlagen:** `build-appimage.sh` befüllt `SHAREDIR` nur beim Erstbau und glich bisher nur `lang`, `engines` und `help/*.html` ab — `images/` gar nicht. Nach dem ersten Neubau trug das Desktop-Symbol das neue Logo, während im Programm und in der Hilfe **weiterhin das alte** steckte. Der Abgleich für `tcl/images/` und `tcl/help/images/` ist ergänzt.

  **Am fertigen Paket nachgesehen, nicht am AppDir:** das entpackte AppImage enthält **keine** der elf Prüfsummen des alten Motivs mehr, dafür dreimal das neue. `icons/Read Me.rtf` ist gelöscht; an seiner Stelle steht `icons/README` mit Lizenz, Erzeugungsbefehl und dem Hinweis, wo das Logo überall liegt. Nicht betroffen sind die Dateityp-Symbole (`freedesktop.org/*-ft-*.png`) — die zeigen ein Brettquadrat auf einem Blatt, nicht den Springer.

- **b1** – Lizenzpflege: **die Lizenztexte der mitgelieferten Bibliotheken liegen jetzt im AppImage, statt nur verlinkt zu sein.** Anlass war eine Durchsicht, ob die Auflagen für das AppImage eingehalten sind. Ergebnis vorweg: auf der Code-Seite ja. Scidc ist durchgängig **GPL-2.0-or-later** – von 1239 Dateien mit Versionsangabe trägt jede die „or later"-Klausel, es gibt keine v2-only-Datei. Alle 24 mitgelieferten Bibliotheken sind damit verträglich; `libstdc++` fällt unter die **GCC Runtime Library Exception 3.1**, die das Mitliefern ausdrücklich erlaubt, `libuuid` ist BSD-3-clause (nicht GPL, wie die Debian-Paketdatei auf den ersten Blick nahelegt). Auch der Fremdcode im Baum passt: **AGG 2.5 ist GPL-2+** – das bindet das Programm echt an die GPL, ist aber kein Verstoß –, zziplib und libhyphenate LGPL, der Rest permissiv. `src/tk/jpeg` ist übrigens kein IJG-libjpeg, sondern ein eigener Decoder.

  **Die Lücke lag woanders.** Der Abhängigkeits-Reiter führte für zehn Komponenten den vollen Lizenztext, für die per `ldd` ins Paket gelegten Systembibliotheken aber nur eine Liste von **Projekt-URLs**. MIT, BSD, zlib, libpng und die FreeType-Lizenz verlangen alle, dass Copyright- und Erlaubnisvermerk der **Binär**weitergabe beiliegen – ein Link erfüllt das nicht. Neu ist deshalb `licenses/`, erzeugt von `tools/collect-licenses.py` und von `build-appimage.sh` nach `usr/share/scidc-beta/licenses/` kopiert: 22 Lizenzdateien plus `scidc-COPYING.txt` und `scidc-COPYRIGHT.txt`, zusammen 244 KB. **Jede der 24 Bibliotheken im Paket ist abgedeckt** – maschinell geprüft, nicht angenommen.

  Quelle sind die `copyright`-Dateien des **Bausystems**, also die Fassungen, die zu genau den ausgelieferten Bibliotheken gehören – nicht das, was die Projekte heute führen. Wo ein Paket DEP-5 benutzt, wird der Lizenzabsatz herausgelöst; wo nicht (die X.Org-Familie und `libstdc++`), wird die `copyright`-Datei vollständig übernommen, denn sie **ist** der Vermerk. expat, zlib und Tcl/Tk kommen aus dem Baum selbst. `build-appimage.sh` ruft bei jedem Bau `--check` auf und warnt, wenn das Bausystem inzwischen andere Fassungen führt.

  **Zwei Richtigstellungen im Abhängigkeits-Reiter:** `libbsd` und `libmd` standen in der Tabelle, werden aber längst nicht mehr ausgeliefert. Und der Schlussabschnitt hält jetzt fest, dass expat und zlib **doppelt** vorkommen – als `libexpat.so.1`/`libz.so.1`, die fontconfig und Tcl/Tk brauchen, und einkompiliert aus `src/util/`. Am fertigen AppImage nachgesehen: die 24 Dateien sind im squashfs, und der Reiter rendert den neuen Text.

  In `COPYRIGHT` ist der Stockfish-Eintrag klargestellt – die Engine wird nur von `make -C engines` gebaut und ist **nicht** Teil des AppImage; Engines kommen über den Bezugsdialog von den Originalprojekten.

  **Offen und ausdrücklich nicht behoben:** die 688 ausgelieferten Bilddateien (Texturen, Flaggen, Figurensätze, Zeiger, Motive) haben **keine dokumentierte Herkunft** – `COPYRIGHT` führt 18 Einträge, alle Code. `tcl/flags/readme` nennt `addgadget.com` und bei vierzehn Flaggen „found in the internet", während der Über-Dialog für dieselbe Kategorie famfamfam angibt; eine der beiden Angaben ist falsch. Die 22 MB Texturen haben gar keine Angabe. Dazu trägt `icons/Read Me.rtf` die GPL-unverträgliche Klausel „free for personal non-commercial use" – das Verzeichnis enthält heute allerdings nur Scidb-Logos und wird von keinem Bauskript angefasst. Aus demselben Grund bleibt `mc::IconDesign` ungerendert: einen Urheber zu erfinden wäre schlimmer als die Lücke.

## 26.09.09

- **b1** – Vorbereitung der Veröffentlichung: **das Repository trägt keine Angaben mehr zur eigenen Person oder zur eigenen Infrastruktur.** Anlass ist der geplante Push-Mirror nach GitHub – der überträgt Refs wortwörtlich, es gibt danach also keine Stufe mehr, an der sich etwas zurückhalten ließe.

  Drei Fundstellen aus einer Durchsicht von Arbeitsbaum **und** allen 445 Commits (kein privater Schlüssel, kein Token, keine Zugangsdaten – gesucht wurde nach `BEGIN … PRIVATE KEY`, den Tokenformen von GitHub/GitLab/AWS/Slack, `benutzer:geheim@host`-URLs und den üblichen Dateinamen):

  1. **`src/tk/tk_compat.h` trug im Kopf einen Klarnamen**, während das ganze übrige Projekt unter „Mirik" firmiert (`tcl/info.tcl`, `COPYRIGHT`, Git-Autor). Die Datei ist projekteigen, angelegt am 12.07.2026 – die Zeile hätte Pseudonym und bürgerlichen Namen dauerhaft verknüpft. Jetzt „Mirik", wie überall sonst.

  2. **`release.sh` hatte Instanz, Port und Eigentümer fest verdrahtet.** Beides steht jetzt nirgends mehr im Repository: Host, Eigentümer und Repository kommen aus der URL von `git remote origin` – die liegt in `.git/config` und wird nicht mitveröffentlicht. Nur der Port der REST-API lässt sich daraus nicht ableiten (er ist ein anderer als der des SSH-Zugangs) und steht als Vorgabe in `$FORGEJO_API_PORT`. Alle vier Werte sind einzeln überschreibbar (`$FORGEJO_HOST`, `$FORGEJO_API_PORT`, `$FORGEJO_OWNER`, `$FORGEJO_REPO`). Die Ableitung versteht beide Schreibweisen von Forgejo/Gitea – `ssh://git@host:port/eig/repo.git` und `git@host:eig/repo.git` – und ist gegen alle vier gängigen URL-Formen geprüft; der erste Anlauf verschluckte bei Portangabe den Eigentümer, was ohne diese Probe durchgegangen wäre. `--dry-run` gegen die echte Instanz läuft unverändert durch.

  3. **Der CHANGELOG-Eintrag zu b7 nannte Rechnername und private Adresse im Klartext.** Die technische Aussage bleibt (selbstsigniertes Zertifikat, deshalb der zweite Anlauf ohne Zertifikatsprüfung; Integrität hängt an den festgeschriebenen SHA-256-Prüfsummen), die Anschrift ist raus.

  **Und ein fünfter Schritt in `release.sh`: dasselbe Release auch auf GitHub.** Ein Push-Mirror überträgt ausschließlich Refs — Releases, Anhänge, Issues und Wiki bleiben außen vor; das ist keine Einstellungssache, das Push-Mirror-Objekt von Forgejo 15.0.7 kennt schlicht kein solches Feld. Der neue Schritt stößt erst den Mirror-Abgleich an (`push_mirrors-sync`, sonst wartet man bis zum nächsten Intervall), **wartet dann nachweislich darauf, dass der Tag drüben angekommen ist** statt es anzunehmen, legt das Release an, lädt das AppImage nach `uploads.github.com` und macht dieselbe Gegenprobe wie für Forgejo: zurückladen, SHA-256 vergleichen. Der Programmstart wird nicht wiederholt — es ist dieselbe Datei, und die Prüfsumme belegt das.

  Wohin veröffentlicht wird, steht **nicht** im Skript: es liest die Adresse aus dem Push-Mirror des Forgejo-Repositorys (`$GITHUB_REPO` überschreibt sie). Der Token kommt aus `$GITHUB_TOKEN`, der github.com-Zeile in `~/.git-credentials` oder `gh auth token` und geht wie schon das Forgejo-Geheimnis über `--config` an `curl`, nie als Argument. Fehlt er, wird der Schritt übersprungen **und das gemeldet** — das Forgejo-Release ist zu dem Zeitpunkt schon veröffentlicht und bleibt es; mit `--github` wird stattdessen abgebrochen, mit `--no-github` gar nicht erst versucht. Ein `[ … ] && echo` als letzte Zeile hätte das Skript unter `set -e` mit Rückgabewert 1 enden lassen, obwohl alles geklappt hat; das ist jetzt ein `if`. Festgehalten ist außerdem, dass die Rückladung `curl` ab 7.76 voraussetzt: die API-URL leitet auf S3 um, das einen mitgeschickten `Authorization`-Kopf mit HTTP 400 abweist — ältere Fassungen entfernen ihn beim Wirtswechsel nicht von selbst.

  Nicht angetastet, aber der Vollständigkeit halber festgehalten: `src/data/players_list.zip` ist die FIDE-Wertungsliste von 03/2012 aus dem Scidb-Original – personenbezogene Massendaten Dritter, die mitveröffentlicht werden. `/home/gregor/…` in `tcl/export.tcl` und `/home/chris/…` in den Hilfeseiten stammen ebenfalls aus dem Original.

## 26.09.05

- **b5** – **Dasselbe für zlib: 1.3.2 aus dem Baum, statisch gebunden.** Der zweite offene Punkt aus b3. Ausgeliefert wurde `1.3.1` vom Bausystem, obwohl `src/util/zlib` seit `80344be` **1.3.2** enthält – die Fassung, die die Befunde des 7ASecurity-Audits abräumt. Anders als bei expat ist die Kopie hier **vollständig und byteweise identisch mit dem Upstream-Tarball** (`zlib-1.3.2.tar.xz`, SHA-256 gegen das `digest`-Feld der GitHub-API geprüft, alle 26 Dateien `cmp`-gleich); übersetzen ließ sie sich trotzdem nicht.

  **Denn ohne zlibs eigenes `configure` fehlt das erzeugte `zconf.h`.** Die Kopie trägt die Vorlage, in der `Z_HAVE_UNISTD_H` nicht gesetzt ist – `gzlib.c` sieht `<unistd.h>` also nie und bricht bei `lseek` mit „implicit declaration" ab. Statt die Kopie anzufassen stehen die beiden Schalter jetzt im Makefile, so wie zlibs `configure` sie auf Linux setzen würde: `Z_HAVE_UNISTD_H` und `_LARGEFILE64_SOURCE=1`. Das zweite ist nicht Beiwerk: es erzeugt `gzopen64`, `gzseek64`, `gztell64`, `gzoffset64` und die `*_combine64`, die die Systembibliothek führt. Ohne sie könnte eine mitgelieferte Bibliothek eine `gzFile` bei `libz.so.1` öffnen und bei dieser Kopie weiterreichen – zwei zlib-Zustände auf einer Datei. **Als Abnahmekriterium gegengelesen:** die statische Kopie führt jedes der 88 Symbole, die `libz.so.1` ausführt, und 20 weitere (zlib-interne sowie die in 1.3.2 hinzugekommenen `compress_z`, `deflateUsed`, `gz_intmax`). Kein Nutzer kann also auf ein fehlendes Symbol laufen.

  **Die Tragweite ist größer als bei expat, deshalb wurde vollständig neu gebaut** (Objektbestand geleert, nicht `make clean` – das löscht getrackte Dateien). Da das Programm die zlib-Symbole selbst ausführt, bindet der Lader **alle** mitgelieferten Bibliotheken daran: mit `LD_DEBUG=bindings` nachgesehen, holen sich `libpng16` (`deflate`, `inflate`, `crc32`), `libfreetype` (`inflate`) und `libtcl9.0` (`zlibVersion`, `inflate`) ihre Aufrufe aus dem Programm. Das ist genau die Stelle, an der ein Fehler teuer wäre – Tcl 9 hält seine **komplette Skript-Bibliothek als zipfs in `libtcl9.0.so`**, ein kaputtes `inflate` hieße: startet nicht.

  **Nachgemessen:** übersetzt warnungsfrei, kein `DT_NEEDED` auf `libz` mehr, `zlibVersion` im Programm meldet 1.3.2. Die Anwendung startet (also arbeitet Tcls zipfs), dekodiert 1597 Bilder (`libpng` → unser `inflate`) und liest beim Start die **FIDE-Wertungsliste aus `players_list.zip`** – echtes Archiv, echter Umfang, über zziplib/minizip. Ein Rundlauf über Tcls `zlib`-Befehl in der laufenden Anwendung liefert `compress`/`decompress` und `gzip`/`gunzip` unverändert zurück, und `adler32`/`crc32` stimmen **auf den Zahlenwert genau** mit Pythons `zlib` überein (4045231954 und 2983286994, Deflate-Länge 73 wie dort).

  `configure` steht auf `--force-bundled-zlib=yes` (abschaltbar mit `=no`), `Makefile.in` trägt `ZLIB_INC`/`ZLIB_LIB` auf den Baum und `util/zlib` in `LIB_SUBDIRS`. `tools/check-updates.py` liest zlib aus `src/util/zlib/zlib.h`; damit ist **kein Eintrag mehr ein Systemfund** – der `(System)`-Zweig und der Aufruf von `pkg-config` sind entfallen, an ihre Stelle tritt ein Hinweis, wie eine Bibliothekskopie nachgezogen wird. Ergebnis der Prüfung: **alle zwölf Einträge aktuell.** `INSTALL`, `README` und `LIESMICH` führen weder expat noch zlib als Bauabhängigkeit; `libexpat1-dev` und `zlib1g-dev` sind aus der Paketliste raus.

- **b4** – Sicherheit: **expat wird nicht mehr vom Bausystem geholt, sondern aus dem Baum gebaut und statisch gebunden – auf dem Stand 2.8.4.** In b3 stand als Ergebnis der Abhängigkeitsprüfung, dass die ausgelieferte `expat 2.7.4` fünf geschlossene Schwachstellen hinterherhinkt (CVE-2026-72522 in 2.8.3, vier weitere in 2.8.4), und dass das im Baum nicht zu beheben sei. Das war nur solange richtig, wie die Kopie in `src/util/expat` unbenutzbar blieb.

  **Denn die war es – und der Bau war dabei schlimmer beieinander, als die Prüfung zeigen konnte.** Die Kopie stammt aus `80344be` und trug einen Kopf von 2.8.2, aber es fehlten `expat_external.h`, `internal.h`, `siphash.h`, `expat_config.h`, `xcsinc.c` und sämtliche `random_*.c`; übersetzen ließ sie sich also nie. Übersehen wurde das, weil sie gar nicht übersetzt wurde. **Eingebunden wurde sie trotzdem:** `src/db`, `src/util`, `src/tcl` und `src/tk/svg` tragen seit jeher `-I../util/expat` in ihrem `INCLUDE`, also gewann bei `#include <expat.h>` die Datei aus dem Baum. Deren unbedingtes `#include "expat_external.h"` fand im Verzeichnis nichts und fiel auf `/usr/include/expat_external.h` durch. Übersetzt wurde demnach gegen einen **2.8.2-Kopf mit 2.7.4-Beiwerk**, gebunden gegen `libexpat.so.1` 2.7.4. Dass das lief, lag an expats stabiler Schnittstelle, nicht an Absicht.

  **Jetzt ist die Kopie vollständig und wird gebaut.** `src/util/expat` enthält `lib/` aus expat 2.8.4 unverändert (Tarball `expat-2.8.4.tar.xz`, SHA-256 gegen das `digest`-Feld der GitHub-API geprüft) – **auch die Dateien, die auf diesem System nicht übersetzt werden** (`random_arc4random*.c`, `random_getentropy.c`, `random_rand_s.c`, `winconfig.h`). Genau die Teilkopie hat den letzten Anlauf scheitern lassen; wer das nächste Mal nachzieht, kopiert `lib/` und ist fertig. Die beiden Karteileichen `xmldef.h` und `xmlparse.h` aus expat 1.x sind entfallen (die `make depend`-Zeilen der vier Verzeichnisse zeigen jetzt auf `expat.h`).

  Von Hand gepflegt ist allein **`expat_config.h`**, und sie weicht bewusst von dem ab, was expats `configure` hier erzeugen würde: Entropie über den **Systemaufruf** `getrandom` statt über `arc4random_buf`/`getentropy`. Die Bibliotheksfunktionen verlangen glibc ≥ 2.36 bzw. ≥ 2.25; der Systemaufruf läuft auf jedem Linux ab 3.17 und hebt damit die glibc-Untergrenze des AppImage nicht an. `XML_DEV_URANDOM` bleibt als Rückfallweg – ohne ihn fiele expat auf Zeit und Prozessnummer zurück, und der Hashschutz gegen präparierte Eingaben wäre dahin. `XML_DTD`/`XML_NS`/`XML_GE`/`XML_CONTEXT_BYTES` wie bei den Distributionen. `configure` steht jetzt auf `--force-bundled-expat=yes` (abschaltbar mit `=no`), der doppelte Zuweisungsblock ist zu `UseBundledExpat` zusammengefasst; `Makefile.in` trägt `EXPAT_INC`/`EXPAT_LIB` auf den Baum und `util/expat` in `LIB_SUBDIRS`.

  **Nachgemessen, nicht angenommen:** die Bibliothek übersetzt warnungsfrei; das Programm hat kein `DT_NEEDED` auf `libexpat` mehr und trägt 71 `XML_*`-Symbole selbst; kein `XML_*` bleibt undefiniert. Die laufende Anwendung zerlegt 1597 SVG-Bilder (`svg_parser.cpp`) und stellt die Hilfeseiten dar (`u_html.cpp`) – beides über eben diese Kopie. Für den dritten Nutzer, `db_comment.cpp`, prüft ein eigenes Testprogramm gegen `libexpat.a` genau dessen Aufrufe: `XML_ParserCreate("UTF-8")` und `XML_ParserCreate("ISO-8859-1")` mit Auszeichnung, Entität und Umlaut, dazu `XML_ParserCreateNS`; ein defektes Dokument wird abgewiesen. `EXPAT_ENTROPY_DEBUG=1` belegt, dass die Entropie tatsächlich von `getrandom` kommt und nicht vom schwachen Rückfall.

  Zwei Feinheiten, die man kennen sollte: `libexpat.so.1` **bleibt im AppImage**, weil `libfontconfig` ein `DT_NEEDED` darauf hat. Sie wird aber nicht mehr gefragt – da das Programm die `XML_*`-Symbole selbst ausführt, bindet der Lader sogar fontconfigs `XML_ParserCreate` an das Programm (mit `LD_DEBUG=bindings` im laufenden AppImage nachgesehen). Im Paket parst damit alles über 2.8.4.

  `tools/check-updates.py` liest expat jetzt aus `src/util/expat/expat.h` statt aus `pkg-config` und meldet es als aktuell. Übrig bleibt **zlib**: `1.3.1` vom Bausystem gegen `1.3.2` upstream, das die Befunde des 7ASecurity-Audits abräumt – im Baum liegt bereits 1.3.2, gebaut wird es aber nach wie vor nicht. `INSTALL`, `README` und `LIESMICH` führen expat nicht mehr als Bauabhängigkeit.

- **b3** – Neu: **der Bezugsdialog sagt jetzt, wenn ein installierter Motor veraltet ist.** Bisher kannte er nur „installiert“ und „nicht installiert“ – welche Fassung dalag, wusste er nicht, und eine im Katalog nachgezogene Version blieb unbemerkt. Wer Stockfish 18 hatte, sah nach dem Katalogwechsel weiter „installiert“ und musste zum Umstieg erst „Entfernen“ und dann „Beziehen“ drücken. Die Beschriftung `mc::Newer` („Aktualisierung verfügbar“) lag seit b21 unbenutzt herum; sie ist jetzt in Gebrauch. Der Zustand kennt vier Stufen: **nicht installiert**, **installiert**, **Aktualisierung verfügbar** (Knopf „Aktualisieren“, lädt und legt die neue Datei über die alte, der vorhandene Konfigurationseintrag wird aufgefrischt statt verdoppelt) und **installiert (Version unbekannt)**.

  Festgehalten wird der installierte Katalogstand in `~/.scidc-beta/engines/installed.dat` (Id → Tag) – bewusst **nicht** in `engines.dat`: die Motorenliste führt auch von Hand eingerichtete Engines, die zu gar keinem Katalogeintrag gehören. Für Installationen aus früheren Fassungen gibt es keinen Vermerk; dort greift `Identify`: bei `Archive plain` **ist** der Anhang die Programmdatei, ihre SHA-256 lässt sich also gegen die Ausgaben des Katalogeintrags halten, und bei einem Treffer steht der Stand fest und wird nachgetragen. Passt keine, bleibt es bei „Version unbekannt“ – die Datei könnte älter sein oder eine fremde Ausgabe, und eine falsche Behauptung wäre schlimmer als keine Aussage. Bei `tar`/`zip` geht das grundsätzlich nicht, weil die Prüfsumme dort die des **Archivs** ist. Drei neue Texte (`Unknown`, `Update`, `Updated`) in `deutsch.tcl` und `english.tcl`, wie die 31 vorhandenen des Dialogs.

  **Verifiziert an der laufenden AppImage** über Tk-`send`, am echten Dialog: mit einem auf `sf_18` gesetzten Vermerk zeigt die Zeile „Aktualisierung verfügbar“ und der Knopf „Aktualisieren“; ein Druck darauf lädt, ersetzt, meldet „Stockfish wurde auf 19 aktualisiert“, und danach steht dort wieder „installiert“ / „Entfernen“ – bei unveränderter Zahl der Einträge, der Eintrag wurde also aufgefrischt und nicht verdoppelt. Ohne jeden Vermerk (Datei gelöscht, wie bei einem Bestandsnutzer) erkennt `Identify` Fairy-Stockfish über die Prüfsumme als `fairy_sf_14` und trägt es nach, während Stockfish korrekt „unbekannt“ bleibt – dessen Archiv ist `tar.gz`.

  **Engines auf Aktualität geprüft:** alle sechs stehen auf der neuesten anwendbaren Veröffentlichung (Stockfish `sf_19`, RubiChess `20240817`, Stormphrax `v8.0.0`, Viridithas `v20.0.0`, Arasan `v26.0`, Fairy-Stockfish `fairy_sf_14`). Zwei Feinheiten: Stockfishs neuerer `stockfish-dev-*` ist eine Vorabversion und zählt nicht; und Fairy-Stockfish hat mit `fairy_sf_14_0_1_xq` zwar eine spätere Ausgabe, die aber ausdrücklich nur die eingebauten NNUE-Netze für Xiangqi und Janggi mitbringt – 25 MB statt 2,5 MB je Datei, für alles andere empfiehlt das Projekt selbst die kleine Standardausgabe. GitHub führt konsequenterweise `fairy_sf_14` als „latest“.

  **Abhängigkeiten auf Aktualität geprüft, und dabei eine Lücke in der Prüfung selbst gefunden.** `tools/check-updates.py` sah bisher nur die Engines, Tcl/Tk und minizip-ng – vier weitere Bestandteile liefen ungeprüft mit. Es prüft jetzt zwölf statt acht Einträge, zusätzlich **libharu**, **zziplib** (das Projekt veröffentlicht keine Releases, nur Tags – dafür ein eigener Zweig) sowie **expat** und **zlib**. Ergebnis: alles aus dem Baum ist aktuell (Tcl/Tk 9.0.4, minizip-ng 4.2.2, libharu 2.4.6, zziplib 0.13.80, miniLZO 2.10 – letzteres steht seit 2017 unverändert). **Nicht aktuell ist, was tatsächlich ausgeliefert wird:** `expat 2.7.4` gegenüber `2.8.4` und `zlib 1.3.1` gegenüber `1.3.2`.

  Dahinter steckt eine Falle, die vorher niemand sehen konnte: `src/util/expat` (2.8.2) und `src/util/zlib` (1.3.2) liegen zwar im Baum, werden aber **gar nicht gebaut** – `configure` setzt `EXPAT_LIB = -lexpat` und `ZLIB_LIB = -lz`, `LIB_SUBDIRS` enthält nur `util/zzip`. Gebunden und von `build-appimage.sh` ins Paket gelegt wird die Bibliothek des **Bausystems**; die Versionsnummern der Quellen im Baum sagen über das Ausgelieferte nichts aus. Die Prüfung liest für diese beiden deshalb `pkg-config --modversion` und kennzeichnet sie mit `(System)`, und der Bericht sagt dazu, dass eine neuere Fassung nur über die Pakete des Bausystems zu haben ist. **Das ist keine Kosmetik:** zwischen 2.7.4 und 2.8.4 hat expat fünf Schwachstellen geschlossen (CVE-2026-72522 in 2.8.3, vier weitere in 2.8.4), und expat verarbeitet über `db_comment.cpp` Kommentare aus **fremden Datenbankdateien**, über `svg_parser.cpp` SVG und über `u_html.cpp` die Hilfeseiten. Behoben ist das damit **nicht** – es braucht entweder ein aktuelles Systempaket oder ein Umschwenken des Baus auf eine mitgelieferte, nachgezogene Quelle; beides gehört nicht in diesen Eintrag.

  Nebenbei zwei Korrekturen in `CLAUDE.md`: die Überschrift nannte weiterhin „Minizip-ng 4.2.1“, im Baum liegt 4.2.2; und der Abschnitt zur Versionsprüfung beschreibt jetzt den erweiterten Umfang samt der expat/zlib-Falle.

- **b2** – Katalog: **Stockfish 19 im Bezugsdialog.** Das Projekt hat mit `sf_19` (veröffentlicht am 5. September 2026) auf **universelle Programmdateien** umgestellt: statt sechs Anhängen je Prozessorvariante (`avx512icl` … `generic`) gibt es je Plattform nur noch einen, der die Merkmale des Prozessors beim Start selbst erkennt und den passenden Code wählt. Der Katalogeintrag hat deshalb nur noch **eine** Variante ohne geforderte Merkmale, und das Archivformat wechselt von `.tar` auf `.tar.gz` (`stockfish-linux-x86-64-universal.tar.gz`, 81 MB statt 114 MB, im Archiv unter `stockfish/stockfish-linux-x86-64-universal`). Geändert wurde die Engine-Tabelle in `tools/make-engine-catalog.py`; `tcl/engines/downloads.dat` ist damit neu erzeugt, nicht von Hand bearbeitet.

  **Dabei fiel auf, dass Arasan seit dem 5. August nicht mehr zu beziehen war.** Das Projekt hat den Anhang `arasan-linux-binaries-26.0.tar.gz` **unter demselben Tag `v26.0` ausgetauscht** – gleicher Name, neue Datei (28.249.053 → 28.281.986 Bytes, neue SHA-256). Der im Katalog festgeschriebene Wert stammte von der alten Datei, die Prüfung schlug also zwangsläufig fehl und der Bezug brach mit „Die Prüfsumme der geladenen Datei stimmt nicht“ ab. Weil `checkForUpdates` nur **Tags** vergleicht und der Tag unverändert blieb, hätte auch die Versionssuche nichts gemeldet. Der neue Wert kommt aus GitHubs `digest`-Feld und ist durch eine echte Installation belegt.

  **Und ein Fehler, der sich erst beim Prüfen zeigte: pro Programmstart ließ sich nur eine einzige Engine beziehen.** Sobald eine Engine gelaufen ist, fängt die Prozessverwaltung der Anwendung `SIGCHLD` ab; Tcls `exec` kann sein Kind dann nicht mehr einsammeln und meldet „child process lost“, **obwohl das Hilfsprogramm sauber durchgelaufen ist**. Für Programme mit Ergebnisdatei fing `Run` das längst ab – `Sha256` und `Downloader` prüften ihre Werkzeuge aber mit blankem `exec … --version` und schlossen aus dem Fehler, das Werkzeug fehle. Der zweite Bezug endete deshalb mit der irreführenden Meldung „Es wurde kein Programm für SHA-256-Prüfsummen gefunden“, obwohl `sha256sum` vorhanden war und seine Ausgabe sogar mitgeliefert hatte. Das traf auch das **Willkommensfenster**, das mehrere ausgewählte Engines nacheinander lädt: die erste kam an, jede weitere nicht. Neuer Helfer `Capture` – das Gegenstück zu `Run` für Programme, deren Ausgabe gebraucht wird: liegt Ausgabe vor, gilt das Programm als gelaufen, die angehängte Klage wird abgeschnitten. Steht die Meldung dagegen in der ersten Zeile, gab es keine Ausgabe und der Fehler bleibt ein Fehler.

  **Verifiziert an der laufenden AppImage** über Tk-`send`, jeweils am echten Bezugspfad: Stockfish 18 entfernt (Datei weg, Eintrag weg), Stockfish 19 geladen, entpackt, geprüft und eingetragen – die Anwendung liest die UCI-Kennung **`Stockfish 19`**, die Datei ist 103.153.472 Bytes groß und rechnet (Tiefe 20, 1.017.000 Knoten/s, `bestmove e2e4`). Für den Bezugsfehler die entscheidende Gegenüberstellung in **derselben** Sitzung, nachdem Engines gelaufen waren: `exec sha256sum --version` meldet `rc=1` mit „child process lost“, `Capture sha256sum --version` liefert `rc=0` und die Versionszeile – und der dritte Bezug der Sitzung läuft durch („Stormphrax wurde installiert“). Arasan in derselben Sitzung als zweite Engine geladen, was zugleich die berichtigte Prüfsumme bestätigt. Die beiden Prüf-Installationen anschließend wieder entfernt; übrig bleiben Stockfish 19 und Fairy-Stockfish, unverändert über ein Beenden hinweg.

  **Offen und bewusst nicht angefasst:** der Dialog erkennt keine **veraltete** Installation. `installed?` weiß nur, ob Datei und Konfigurationseintrag da sind, nicht welche Version dort liegt; wer Stockfish 18 installiert hat, sieht deshalb „installiert“ und muss zum Umstieg erst „Entfernen“ und dann „Beziehen“ drücken. Die Beschriftung `mc::Newer` („Aktualisierung verfügbar“) liegt seit b21 unbenutzt herum – der Zustand ließe sich also anzeigen, sobald die installierte Version irgendwo festgehalten wird.

- **b1** – Fix: **eine über den Bezugsdialog geladene Engine war nach dem nächsten Start wieder verschwunden.** Der Bezug selbst lief korrekt durch – die Datei lag unter `~/.scidc-beta/engines/`, `ProbeNewEngine` startete sie, las Kennung und Optionen aus und hängte den Eintrag an `::engine::Engines` –, aber **nur im Arbeitsspeicher**. Geschrieben wird `engines.dat` an genau zwei Stellen: sofort durch `engine::SaveEngineList` (Knopf „Speichern“ der Motorenverwaltung) und beim Beenden durch `options::saveOptionsFile`. Letzteres schreibt aber **ausschließlich Dateien, für die ein Schreiber angemeldet ist** (`options::hookWriter`) – und der Bezugspfad meldete keinen an. Am Zustand einer betroffenen Installation ist das ablesbar: `engines/bin/stockfish` vom Tag des Bezugs, `config/options.dat` aus derselben Minute (das Beenden war also sauber), `config/engines.dat` dagegen fünf Wochen alt und mit `set ::engine::Engines {}` leer. `download::Register` speichert jetzt sofort. Wer die Engine nach dem Einrichten noch **benutzt** hatte, merkte nichts: `startCommand` meldet einen Schreiber an, weil es `LastUsed` und `Frequency` fortschreibt – daher trat der Verlust nur auf, wenn man nach dem Bezug nichts weiter tat.

  **Zwei Folgen desselben Fehlers gleich mit behoben.** (1) `download::remove` löschte nur die Datei und ließ den Konfigurationseintrag stehen; sobald das Speichern greift, führte die Motorenverwaltung damit einen Eintrag auf eine gelöschte Datei. Das neue Gegenstück `download::Unregister` nimmt ihn heraus und speichert. (2) `installed?` fragte allein die Datei ab. Eine Engine, deren Datei aus einer betroffenen Fassung übrig ist, deren Eintrag aber fehlt, galt damit als installiert: der Dialog bot „Entfernen“ an, während in der Analyse keine Engine auftauchte – der Zustand war ohne den Umweg über Entfernen und erneutes Beziehen nicht zu reparieren. Jetzt zählt beides, Datei **und** Eintrag (neuer Helfer `registered?`); solche Überbleibsel erscheinen wieder als „nicht installiert“, und ein Klick auf „Beziehen“ bringt sie in Ordnung. Dasselbe gilt für einen Bezug, der zwischen Entpacken und Eintragen abgebrochen ist.

  **Die Ende-zu-Ende-Probe an der laufenden Anwendung förderte dann einen zweiten, älteren Fehler zutage, der das Speichern gleich wieder aufhob.** `options::unhookWriter` entfernte den Rückruf zwar aus der Liste, ließ aber den **Feldeintrag mit leerer Liste** stehen. `options::saveOptionsFile` geht beim Beenden über `[array names WriteCallbacks]`, legt für jeden Namen die Datei **neu** an, schreibt den Kopf und ruft dann die Rückrufe – bei leerer Liste also keinen. Ergebnis: eine `engines.dat` aus **nur drei Kopfzeilen** (80 Bytes), die gerade geschriebene Motorenliste gelöscht. Das trifft nicht nur den Bezugspfad: `SaveEngineList` ist genau die Prozedur hinter dem Knopf „Speichern“ der Motorenverwaltung, und sie ruft `unhookWriter` seit jeher – wer dort speicherte und danach die Anwendung beendete, verlor seine Motorenliste ebenso. Das erklärt vermutlich auch, wie die leere `engines.dat` auf der betroffenen Installation überhaupt entstanden ist. `unhookWriter` entfernt den Feldeintrag jetzt, sobald kein Schreiber mehr übrig ist; `options.dat` ist nicht betroffen, dort bleibt `WriteOptions` dauerhaft angemeldet.

  `SaveEngineList` ist dabei gehärtet worden, weil es nun auch aus dem Willkommensfenster des Erststarts gerufen wird: das Öffnen der Datei liegt jetzt **innerhalb** des `catch` (vorher wäre ein nicht beschreibbares Verzeichnis als Ausnahme durchgeschlagen), der Fehlerdialog nimmt `.` als Elternfenster, solange es `.application` noch nicht gibt, und die Prozedur meldet Erfolg oder Misserfolg zurück. **Verifiziert** mit dem echten Quelltext der geänderten Prozeduren in einem eigenen `tclsh`: zwei Einträge geschrieben und die Datei als Tcl-Skript wieder eingelesen, `Unregister` entfernt genau den benannten Eintrag und lässt einen unbekannten Pfad unangetastet, ein schreibgeschütztes Verzeichnis liefert Misserfolg statt einer Ausnahme, ruft den Fehlerdialog genau einmal und lässt keine `.tmp`-Reste zurück. Dazu ein Vollbau und die **Probe an der laufenden AppImage** über Tk-`send`: Ausgangslage war die betroffene Installation selbst – eine verwaiste `engines/bin/stockfish` und `::engine::Engines` leer –, und `installed?` meldete dafür wie gewollt „nicht installiert“. Nach `Register` stand die Engine sofort in `engines.dat` (1336 Bytes, Eintrag `Stockfish`), `installed?` meldete 1. Anwendung beendet, neu gestartet: die Engine ist **noch da** und ihre Datei ausführbar; ein zweiter Beenden-Starten-Zyklus lässt die Datei unverändert. `Unregister` nimmt den Eintrag heraus und speichert, ohne die Programmdatei anzurühren. Der erste Durchlauf dieser Probe war es auch, der den `unhookWriter`-Fehler sichtbar machte – nach der Korrektur überstehen beide Zyklen die 1336 Bytes unversehrt.

  **Zwei Fallen am Bauwerkzeug, die dabei auffielen.** `Makefile.in` zeigte auf ein Tcl/Tk-Präfix `~/tcl9`, das es nicht mehr gibt – der Bau brach an `tcl.h` ab. Neu konfiguriert gegen das mitgelieferte `deps/tcltk` (`./configure --with-tcl=$PWD/deps/tcltk/lib`); dessen `tclsh9.0` ist bewusst **ohne rpath** gebaut, weil die AppImage die Pfade selbst setzt – `make` braucht dort also `LD_LIBRARY_PATH=$PWD/deps/tcltk/lib`, sonst scheitert die Erzeugung von `htmldefaultstyle.c` und hinterlässt eine **0 Byte große** Datei, die der nächste Lauf für aktuell hält. Dieselbe Falle steckt in `tcl/help/*/Makefile`: die Regel lautet `$$TCL_SHELL ../make_html.tcl $< > $@`, die Umleitung leert also die Zieldatei **vor** dem Lauf – ohne gesetztes `TCL_SHELL` greift der system-`tclsh` (8.6), `package require Tcl 9` schlägt fehl, und zurück bleibt eine leere `.html`. Die beiden `Whats-New`-Dateien sind deshalb in `.txt` und `.html` von Hand nachgezogen und die Handarbeit gegen den Generator geprüft: mit `TCL_SHELL` auf `deps/tcltk/bin/tclsh9.0` erzeugt er für `de` und `en` genau dieselbe Datei. Bei `es`, `it` und `hu` würde er darüber hinaus die Überschriften ändern, die dort seit Längerem von der `.txt`-Quelle abweichen – deshalb blieb es auch dort bei der Einzelzeile. Wortlaut nach der Übersetzungspolitik: Deutsch in `de`, Englisch in `en`, `es`, `it`, `hu`; Kodierungen unangetastet (`de/Whats-New.txt` bleibt Latin-1, die `.html` sind UTF-8).

## 26.08.02

- **b8** – Werkzeuge: **drei Handgriffe des Bau- und Veröffentlichungsablaufs sind jetzt Skripte** – keine Änderung am Programm selbst, der Quellbaum der Anwendung ist gegenüber b7 unverändert. **(1) `build-appimage.sh` synchronisiert `tcl/themes/ttk/*.tcl` nach `AppDir/usr/share/scidc-beta/themes/ttk/`.** Das schließt die in `CLAUDE.md` vermerkte Doppelpflege-Falle: ttk-Themen stecken **nicht** im `scidc-beta`-Bündel, sondern werden zur Laufzeit per `glob` aus `$::scidc::dir::share/themes/ttk/` gesourct – wer nur die Git-Quelle änderte, sah seine Änderung weder unter `run-scidb.sh` noch in der AppImage. Anders als `lang/`, `engines/` und `help/` wurde dieses Verzeichnis bisher als einziges nicht abgeglichen. **(2) `bump-version.sh` und `make bump-version`** erhöhen den Tageszähler und schreiben ihn in alle Versionsdateien; ein `pre-commit`-Hook weist Commits mit auseinanderlaufenden Versionen ab. Der Hook liegt in `.git/hooks/` und ist damit **nicht Teil des Klons** – in einem frischen Klon muß er von Hand eingerichtet werden. **(3) `release.sh` veröffentlicht ein gebautes AppImage** in den vier Schritten, die bisher von Hand liefen: Tag setzen und pushen (SSH, Port 2222), Release anlegen und Anhang hochladen (REST-API, Port 3053, selbstsigniertes Zertifikat), und als vierten Schritt die **Gegenprobe** – den Anhang zurückladen, die SHA-256 gegen die gebaute Datei prüfen und die heruntergeladene Datei mit `--version` starten. Vor jedem Schreibzugriff prüft es die drei Versionsdateien auf Übereinstimmung; `--dry-run` bricht danach ab. Der Release-Text kommt per Vorgabe aus dem CHANGELOG-Eintrag zu diesem Build, wobei die Suche auf den Abschnitt `## JJ.MM.TT` der Version begrenzt ist – der Zähler fängt an jedem Tag wieder bei `b1` an, ein einfaches Suchen nach `- **b8**` fand daher den Eintrag eines früheren Tages. Das Geheimnis wird nie ausgegeben und nie als Befehlszeilenargument übergeben: `curl` liest es über `--config` von einer Pipe, damit es nicht in der Prozessliste steht. **Verifiziert** an einem vollständigen Durchlauf als Entwurf: Release angelegt, AppImage (36.881.600 Bytes) hochgeladen, zurückgeladen mit **identischer SHA-256**, die zurückgeladene Datei meldet `Scidc version 26.08.02 b8 Beta`; anschließend Entwurf gelöscht. Der Tag-Zweig getrennt mit einem Wegwerf-Tag geprüft (anlegen, pushen, nachweisen, entfernen). Dabei zwei eigene Fehler gefunden und behoben: die CHANGELOG-Suche über Tagesgrenzen hinweg, und `git rev-parse <tag>`, das bei einem annotierten Tag das Tag-Objekt statt des Commits liefert – jetzt `git rev-list -n1`, dazu ein Hinweis, wenn ein vorhandenes Tag nicht auf `HEAD` zeigt. Die beiden untauglichen Vorläufer `release-upload.sh` (API auf dem SSH-Port 2222 statt 3053, kein `-k` für das selbstsignierte Zertifikat) und `release-upload-ssh.sh` (`scp` in ein geratenes Serververzeichnis – Forgejo verwaltet Anhänge über die API) sind entfallen
- **b7** – Lizenzbereinigung: **vier Bestandteile entfernt, die mit keiner GPL-Fassung vereinbar waren.** Eine Durchsicht des Baums auf GPLv3- **und** GPLv2-Tauglichkeit förderte vier Posten zutage. **(1) `src/tk/tk_clock.cpp`** – unfertiges Widget für eine analoge Schachuhr, dessen Rumpf komplett in `#if 0 // THIS CODE IS STLL UNUSED` steht; `tk::clockInit` wurde nie aufgerufen. Zwei Klassen darin stammen aus Chris Scaifes agg6explore und sind **GPL v3 ohne „or later"** – für ein GPLv2-Werk unzulässig. **(2) `src/tk/svg/agg/gpc.c`/`gpc.h`** (+ `agg_conv_gpc.h`) – der Generic Polygon Clipper der University of Manchester: „free for **non-commercial use** … not … in support of any commercial product". Eine Nicht-kommerziell-Klausel widerspricht **jeder** GPL-Fassung. **(3) Drei Schriften** `ScidbChess{Zurich,Segoe,Fritz}` – „(c)2012 www.cr8software.net **DEMO - not for commercial use**". **(4) Die zugehörigen Figurensätze** `tcl/pieces/{zurich,segoe,fritz}.tcl` – sie enthalten die **aus diesen Schriften gewonnenen Umrisse** als SVG-Pfade und wurden mit der AppImage ausgeliefert (272 KB); ein Löschen nur der Schriften hätte die Beschränkung nicht beseitigt. Figurensätze 38 → 35. **Beruhigend beim Nachmessen:** weder `gpc` noch `tk_clock` landeten je im Binary – beide `.o` lagen zwar in ihrer Bibliothek, aber niemand verwies auf ihre Symbole, sodass der Linker sie nicht heranzog (`nm` bestätigt: `gpc_polygon_clip`, `tk::clockInit` fehlen). Betroffen war also der **Quellbaum**, den jeder Klon mitnimmt, nicht das ausgelieferte Programm. **Folgearbeit an zwei Brett-Themen:** `themes/Fritz.dat` und `themes/Blackjack.dat` benannten die entfernten Sätze und zeigen jetzt auf `Merida` (den Standard). Bestehende Profile behalten allerdings ihre eigenen Kopien unter `~/.scidc-beta/themes/` – `themes::update` läuft nur, wenn dort Dateien **fehlen**. Deshalb zusätzlich ein Sicherheitsnetz an der Wurzel: der neue Helfer `board::pieceset::LookupPieceSet` fällt bei einem unbekannten Figurensatz auf `theme::Default(piece-set)` zurück, statt eine leere Liste zu liefern. Ohne ihn scheiterte das Anwenden eines solchen Themas mit `can't read "font(wk)": no such variable` – nachgestellt und behoben: vorher `rc=1` mit Fehler, danach `rc=0` und die Meldung `unknown piece set 'Segoe', using 'Merida' instead` im Log. Verifiziert: Vollbau ohne Fehler, Anwendung startet, 35 Figurensätze, beide betroffenen Themen lassen sich fehlerfrei anwenden und zurückschalten; Schlusskontrolle findet im Baum **kein** „not for commercial" und **keinen** GPLv3-only-Code mehr. **Offen bleibt** `icons/Read Me.rtf`: es weist Symbole von Eugen Buzuk (IconDrawer) als „free for personal non-commercial use" aus. Ob das Programmlogo – es ist der AppImage-Programmsymbol, byteweise identisch mit `freedesktop.org/scidb-128.png` – daraus abgeleitet ist, geht aus dem Baum nicht hervor und lässt sich nicht durch Löschen klären
- **b6** – Neu: **Reiter „Fremdlizenzen" in Über Scidc, neben „Lizenz".** Der bisherige Lizenz-Reiter zeigt nur die GPL für Scidc selbst; die Lizenzen der rund 25 fremden Bestandteile waren im Programm nirgends einsehbar. Der neue Reiter bringt zuerst eine Übersicht (Komponente, Version, Lizenz) und darunter elf Abschnitte mit den vollständigen Texten. Die kurzen freizügigen Lizenzen stehen im Wortlaut und sind **aus den Dateien im Quellbaum übernommen**, nicht aus dem Gedächtnis geschrieben: `src/tk/license.terms`, `src/tk/treectrl/license.terms`, `src/tk/tkdnd/license.terms`, `src/tk/html/COPYRIGHT`, `src/util/expat/COPYING` und `src/util/zzip/COPYING.ZLIB`. Für LGPL, MPL und die gebündelten Systembibliotheken steht die Lizenzbezeichnung mit Verweis auf den Volltext (Datei im Quellbaum bzw. URL) – die vollständigen Texte hätten den Reiter um mehrere tausend Zeilen aufgebläht. Die Zuordnung ist am Baum überprüft, nicht geraten: gebaut werden laut `src/Makefile` unter anderem `tk/treectrl`, `tk/html`, `tk/text`, `tk/tkdnd`, `tk/svg/agg`, `tk/jpeg`, `util/minizip`, `util/libTeXt`, `util/libharu`, `util/universalchardet`, `util/libhyphenate`, `util/zzip`; die gebündelten `.so` stammen aus `AppDir/usr/lib` und `ldd`. Die Tcl/Tk-Version wird zur Laufzeit aus `info patchlevel` eingesetzt. **Nebenbei zwei Kleinigkeiten:** die deutsche Beschriftung des Nachbarreiters hieß „Lizens" und heißt jetzt „Lizenz"; und die neue Beschriftung steht in **allen sechs** Sprachdateien (deutsch „Fremdlizenzen", sonst englisch) – stünde sie nur in einer, bliebe beim Sprachwechsel die zuletzt gesetzte hängen, dieselbe Falle wie in b23. Verifiziert an der laufenden Anwendung: Reiterleiste zeigt „Über Scidc | Beteiligte | System | Lizenz | Fremdlizenzen", der Wechsel de ↔ en benennt sie live um und zurück, der Reiter enthält 329 Zeilen mit allen elf Abschnitten, und die Spalten stehen bündig (die Tcl/Tk-Version wird auf die Spaltenbreite formatiert)
- **b5** – Fix: **die Hilfesuche meldete Parserfehler und übersprang dabei stillschweigend 23 Seiten.** Ursache ist eine Eigenheit, die man leicht übersieht: die Anzeige benutzt Tkhtml (nachsichtig), die **Suche** in `util::html::Search::parse` aber **expat** – einen strengen XML-Parser. Was Tkhtml klaglos darstellt, lehnt expat als „mismatched tag" ab; `::scidc::misc::html search` gibt dann `rc=0` zurück, `help.tcl` protokolliert `ParserError` und die Seite wird **nicht durchsucht**. Betroffen waren 12 von 58 deutschen, 10 von 58 englischen und 1 ungarische Seite. **Hauptursache war ein Fehler im Generator:** `make_html.tcl` erzeugte für `<cql>`-Verweise `<nobr>…<a>…</nobr>…</a>` – `<a>` und `<nobr>` überkreuzten sich, was nach der Abbildung `<span …><a …>…</span></a>` ergab. Das erklärt **1388 der Fundstellen** in 16 Dateien. Der Generator setzt den Verweis jetzt innerhalb des `<nobr>` (bzw. bei der Variante mit Abschnittszusatz das `<nobr>` innerhalb des Verweises); die bereits erzeugten HTML-Dateien sind entsprechend nachgezogen. **Dazu kamen 18 handgeschriebene Einzelfehler** in den `.txt`-Quellen, die unverändert durchgereicht wurden: fehlende `</tr>`, `</a>`, `</li>`, `</nobr>`, `</expr>` und `</p>`, ein fehlendes `<tr>`, zwei doppelte `</td>`, ein doppeltes `</tr>`, `<keyword>` zweimal geöffnet statt geschlossen, die Tippfehler `</cwl>` statt `</cql>` und `<epxr>` statt `<expr>`, ein verwaistes `</n>` sowie ein Anker `#match:ratingdifference:` mit einem Doppelpunkt zuviel. Die Indextabelle in `CQL-Match-List.html` war in der englischen Fassung gegenüber der gemeinsamen Quelle verrutscht und wurde aus `CQL-Match-List-Index.txt` frisch eingesetzt. **Vorgehen:** ein erster, regelbasierter Versuch wurde verworfen – die Probe auf einer Kopie zeigte, dass er vier zuvor fehlerfreie `Overview.html` beschädigt hätte. Stattdessen jede Stelle als exakte Ersetzung mit Zusicherung über die Trefferzahl; eine davon schlug an und deckte eine zweite Fundstelle auf, die sonst durchgerutscht wäre. Verifiziert an der laufenden Anwendung: **147 von 147 Hilfe-HTML-Dateien wohlgeformt** (vorher 124), die Suche meldet in Deutsch wie Englisch **0 Parserfehler** über je 57 Seiten und findet 5219 bzw. 4685 Treffer; Begriffe, die nur auf zuvor stummen Seiten stehen, sind wieder auffindbar (`Excelsior`, `stoppable`, `ratingdifference`). Kodierungen unangetastet: 58 deutsche, 4 englische, 2 spanische und 1 italienische `.txt` bleiben Latin-1, alle `.html` UTF-8
- **b4** – Beteiligte: **Mistral im Kasten „KI-gestützte Entwicklung" ergänzt.** Der Kasten in Über Scidc → Beteiligte nannte bisher nur `Claude · Anthropic` in einem einzelnen `<p>`; er steht jetzt als Tabellenzeile nebeneinander mit `Mistral · Mistral AI`, im selben Aufbau wie der bereits vorhandene „Testen"-Kasten (`<td>` … `\u2000\u2000` … `<td>`). Der Abstandshalter ist bewusst die Escape-Folge `\u2000\u2000` und kein echtes U+2000-Zeichen – so hält es der Rest von `info.tcl`, und gewöhnliche Leerzeichen würde die HTML-Darstellung zusammenfallen lassen. Verifiziert an der laufenden Anwendung: Dialog geöffnet, Reiter „Beteiligte" gewählt und den **gerenderten Text** des html-Widgets abgefragt – dort steht unter „KI-gestützte Entwicklung" jetzt `Claude · Anthropic` und `Mistral · Mistral AI`. `info.tcl` bleibt gültiges UTF-8 (Nicht-ASCII-Bytes 20 → 22, genau das neue `·`)
- **b3** – Hilfe: **die nutzerseitige Dokumentation auf den Stand der letzten zwölf Ausgaben gebracht.** Eine Durchsicht des gesamten Hilfebaums gegen alle Commits seit dem letzten Hilfe-Commit ergab zwei betroffene Seiten – das Themen-Menü war nie dokumentiert, es gibt keinen Treffer auf `clearlooks`, `scidblue` oder „Menüstil". **`Whats-New`** (de, en, es, it, hu) enthielt zwei falsch gewordene Einträge: „Stockfish 18 und Fairy-Stockfish 14 ersetzen den bisherigen Sjeng-Motor" (überholt seit b21/b22 – sechs Motoren direkt von den Originalprojekten, mitgelieferte `engines.dat` leer) und „Erster-Start-Sprachauswahl-Dialog korrigiert" (den Dialog gibt es seit b23 nicht mehr). Beide ersetzt bzw. gestrichen, dazu die Motorenverwaltung mit Bezugsdialog, das Willkommensfenster und – unter „Entfernte Funktionen" – der Wegfall des Themen-Menüs ergänzt; die Zeile zum Nachtmodus sprach von einem „neuen TTK-Theme", was seit b2 in die Irre führt. **`Engine-Management`** (de, en) beschrieb nur noch den Erststart-Download; jetzt steht dort der dauerhafte Knopf „Motoren herunterladen" mit Version, Größe, Zustand, Fortschrittsanzeige, SHA-256-Prüfung und Versionssuche. **Übersetzungspolitik:** gepflegt werden nur noch Deutsch und Englisch; `es`, `it`, `hu`, `sv` erhalten bei neuen oder geänderten Texten den englischen Wortlaut, bestehende Übersetzungen bleiben stehen – gemischtsprachige Seiten sind damit gewollt. In `CLAUDE.md` festgehalten, zusammen mit einer Korrektur: die dortige Angabe, außer `de` seien alle Hilfe-`.txt` UTF-8, **stimmt nicht** – sieben weitere sind Latin-1 (`en`: `CQL-Examples`, `CQL-File-Format`, `ECO-Code`, `Tip-of-the-Day`; `es`: `File-Selection-Dialog`, `Overview`; `it`: `Clipbase`) und hätten das Edit-Tool nicht überlebt. Verifiziert an der laufenden Anwendung: alle sieben `.txt`/`.html`-Paare zeilenweise deckungsgleich, Kodierung je Datei geprüft (Nicht-ASCII-Bytezahl passt zu den eingefügten Zeichen, `de/Whats-New.txt` bleibt Latin-1 bei UTF-8-HTML daneben), und die Seiten im Hilfefenster geöffnet und ihren **gerenderten Text** abgefragt: die neuen Absätze erscheinen in de/en/hu, die überholten Sätze sind verschwunden, alle HTML-Entitäten lösen korrekt auf
- **b2** – Aufräumen: **das Menü „Thema" ist entfernt, das ttk-Thema folgt jetzt dem Farbschema.** Es ließ jedes der sechs ttk-Themen frei wählen, auch sinnlose Mischungen wie helles Farbschema mit dunklem Thema. Sinnvoll waren ohnehin nur zwei Zuordnungen, und die stehen jetzt fest in der neuen `menu::themeForScheme`: **Nachtmodus → `darkmode`** (Pflicht, denn nur dieses Thema setzt `strongTtk`, wodurch auch die klassischen Nicht-ttk-Widgets dunkle Hintergründe bekommen), **beide hellen Schemata → `clam`**. Damit entfällt eine Unklarheit: bisher bekam ein frisches Profil `default` (`menu.tcl`), aber `clam`, sobald man einmal im Nachtmodus war (`end.tcl`) – welches Thema man sah, hing an der Vorgeschichte. **Die beiden nicht mehr erreichbaren Themen sind gelöscht:** `clearlooks.tcl` (61 KB) und `scidblue.tcl` (71 KB), zusammen 132 KB und 175 eingebettete Pixmaps, dazu der COPYRIGHT-Eintrag für scidblue. Übrig bleibt `darkmode.tcl`; Tks eingebaute `default`/`alt`/`clam` sind ohnehin nicht löschbar. Mit dem Menü fielen auch die beiden Einträge „Scidc's Menüstil"/„Standard-Menüstil" weg – der Scidc-Stil liegt jetzt fest (`useCustomStyleMenuEntries` bleibt als Variable, ihre `else`-Zweige in `theme.tcl` und `browser.tcl` sind damit toter Code und stehen vorerst noch). **Wichtig für den Umstieg:** `::menu::Theme` und `::theme::useCustomStyleMenuEntries` werden **nicht mehr gespeichert**. Das ist kein Schönheitsfehler, sondern nötig – eine bestehende `options.dat` mit `set ::menu::Theme scidblue` hätte sonst beim Start `ttk::setTheme` auf ein nicht mehr vorhandenes Thema laufen lassen, und ein gespeichertes `useCustomStyleMenuEntries 0` wäre ohne Menü nicht mehr umzustellen gewesen. Drei Zeilen der Sprachdateien (`::menu::mc::Theme`, `CustomStyleMenu`, `DefaultStyleMenu`) sind in allen sechs Sprachen entfernt; `::mc::Theme` (Brett-Themen) und `::load::mc::Theme` (Startbildschirm) bleiben. Verifiziert an der laufenden Anwendung: Start ohne jede Meldung, `ttk::style theme names` liefert nur noch `alt clam classic darkmode default`, das Einstellungsmenü zeigt „Farbschema" ohne vorangehendes „Thema", das Farbschema-Untermenü hat unverändert seine drei Einträge mit den Werten `dark`/`lite`/`night`, `themeForScheme` liefert `darkmode`/`clam`/`clam`, und ein vollständiger Start-Beenden-Zyklus zeigt die Migration: die beiden veralteten Schlüssel verschwinden aus `options.dat`, `::colors::Scheme night` bleibt erhalten und das Thema ist beim nächsten Start wieder `darkmode`
- **b1** – Beschriftung: **die beiden hellen Farbschemata sagen jetzt, dass sie hell sind.** Im Menü Farbschema stehen drei Einträge; nur der dritte trug mit „Nachtmodus (Dunkel)“ einen Hinweis auf seine Helligkeit. Die beiden anderen heißen „Gewöhnlicher Monitor“ und „Hochwertiger Monitor“ und lassen offen, dass sie **beide hell** sind – zumal ihr interner Wert `dark` bzw. `lite` lautet und `dark` hier gerade *kein* Dunkelmodus ist, sondern das helle Schema mit 41 kräftiger gesetzten Blasstönen für Bildschirme mit schwachem Kontrast. Beide tragen jetzt den Zusatz „(Hell)“, analog zum bestehenden „(Dunkel)“. **Nebenbei die Übersetzungen nachgezogen:** in `espanol`, `magyar` und `svenska` standen für diese zwei Einträge noch die englischen Platzhalter mit `;# NEW`, während der Nachtmodus daneben übersetzt war; sie sind jetzt in allen sechs Sprachen gesetzt. Verifiziert: die Sprachdateien wurden mit Binär-I/O in ihrer jeweiligen Kodierung bearbeitet (Nicht-ASCII-Bytezählung vorher/nachher stimmt mit den neu eingefügten Zeichen überein, `deutsch.tcl` bleibt ISO-8859-1), und der zeilenweise Lademechanismus der Sprachdateien wurde nachgestellt – alle 18 Einträge lösen in allen sechs Sprachen korrekt auf, die Klammern zerlegen die Tcl-Liste nicht

## 26.08.01

- **b28** – Fix: **Rückzieher auf einen Fehler aus b25 – der Export in Scid-Formate war zerstört.** In b25 hatte ich in `Database::exportGames` die Bedingung `M_REQUIRE(!illegalRejected || !isScidFormat(…))` zu `M_REQUIRE(illegalRejected || …)` umgedreht, weil sie der Zusicherung in `copyGames` widersprach. Der Widerspruch bestand, die Auflösung war falsch: die innere `exportGames` ist der **gemeinsame Arbeiter zweier Pfade**. Der Dateiexport (`::scidc::view::export`) reicht je nach Ankreuzfeld „illegale Partien ausschließen" einen Zähler **oder `nullptr`** durch — und genau der `nullptr`-Fall, der Normalfall also, scheiterte seit b25 an meiner Bedingung. Betroffen war jedes Scid-Ziel, nicht nur SI5; es blieben 0-Byte-Dateien zurück. Richtig ist **gar keine** Bedingung: die Schleife schreibt `if (!illegalRejected || !…containsIllegalMoves())` und kommt mit beiden Fällen zurecht — der `else`-Zweig mit `++*illegalRejected` ist ohne Zähler unerreichbar. Die Regel „ein Scid-Ziel braucht einen Ablehnungszähler" gilt für den Datenbank-zu-Datenbank-Pfad und steht dort, wo sie hingehört: in `copyGames` und `importGames`. **Damit ist der SI5-Schreibpfad endlich Ende-zu-Ende belegt**, was in b25 nicht gelang: `twic1642.pgn` → `.si5` schreibt 7119 Partien (1,5 MB `.sg5`, 399 KB `.si5`, 42 KB `.sn5`) ohne eine Warnung; die Datei lädt mit Codec `si5` zurück, und ein Abgleich **aller 7119 Partien** gegen die Quelle ergibt in Weiß, Schwarz, Ergebnis, Datum und Länge **null Abweichungen**. Beide Zweige geprüft (mit und ohne Ausschluss illegaler Partien, je 7119/0). Der Ausschlusszweig selbst bleibt ungeprüft — diese PGN enthält keine illegalen Partien
- **b27** – Fix: **sechs Fehler, die der Compiler seit jeher gemeldet hatte**, sowie ein Sicherheitsnetz gegen Rückfälle. Der Bau gab 58 Warnungen aus, die niemand las; durchgesehen ergaben sie: (1) **`db_pgn_reader.cpp` – ein Strichpunkt hinter `if (…);`** machte das folgende `return` bedingungslos. Damit waren **neun** Auswertungen von PGN-Schlusskommentaren toter Code – „wins on time", „wins by checkmate", „wins by adjudication", „wins by stalemate" u. a. wurden allesamt als *Unterminated* eingestuft statt als *Normal*. (2) **`db_board.cpp` – `assert(m_kbnk.m_hash = KBNK_Hash)`**, Zuweisung statt Vergleich, in einer Reihe von sonst korrekten `==`-Prüfungen: zwei Selbstprüfungen der Zobrist-Hashes konnten nie fehlschlagen und überschrieben den geprüften Wert. (3) **`app_application.cpp` – `format::Scid5` fehlte im `switch` von `recode`**: eine SI5-Datenbank fiel komplett durch und wurde **stillschweigend nicht umkodiert**, während die Oberfläche Erfolg meldete (erneut die in `CLAUDE.md` vermerkte SI5-Nachrüstfalle). (4) **`tcl_sort.cpp` – `%d` für ein `Tcl_Size`** (seit Tcl 9 ein `long`). (5) **`tk_session_manager.cpp`** – zwei stillschweigende `Tcl_Size`→`int`-Verengungen, jetzt ausgeschrieben. (6) **`jpeg_decoder.cpp` – `if (m_quantValues[i] == 0)`** prüfte den Zerfallszeiger eines Feldes, der nie 0 ist: die Erkennung einer nie definierten Quantisierungstabelle lief ins Leere, ein solches Bild wurde mit einer Nulltabelle als Schrott dekodiert statt abgewiesen.
  **Statt eines pauschalen `-Werror`** – das im Fremdcode (Tk-Text, TkTreeCtrl, Tkhtml, zlib) und bei den verbliebenen Fehlalarmen ganze Kategorien stummschalten müsste – sind gezielt **13 Kategorien zu Fehlern erklärt**, die in diesem Baum ausnahmslos echte Treffer hatten: `parentheses`, `misleading-indentation`, `switch`, `format`, `address`, `shift-count-overflow` (fand b25), `return-type`, `narrowing`, `sizeof-pointer-memaccess`, `memset-transposed-args`, `logical-not-parentheses`, `bool-compare`, `nonnull`. Zusätzlich löst **`-fstack-protector-strong`** das bisherige, ausdrückliche `-fno-stack-protector` ab – bei einem Programm, das fremde Datenbank-, PGN- und Bilddateien liest, ist ein abgeschaltetes Sicherheitsnetz die falsche Sparsamkeit (AppImage +104 KB). Alles auch in `configure`, damit es einen Neulauf überlebt.
  Verifiziert: vollständiger Neubau ohne Fehler, die sechs Kategorien auf null; Gegenprobe mit wieder eingebautem `=` **bricht den Bau ab** (`error: … [-Werror=parentheses]`); `__stack_chk_fail` ist im Binary; die reparierten Zusicherungen halten zur Laufzeit; die vier Testpartien liefern jetzt *Normal, Normal, Normal, Unterminated* – unter dem alten Code wären die letzten drei zwangsläufig alle *Unterminated* gewesen; ein gültiges JPEG dekodiert (200×113), eines mit zerstörtem DQT-Segment wird mit „undefined quantization table (0)" abgewiesen. **Nicht geprüft:** der SI5-Zweig in `recode` (rein additiv). Verbleibend und bewusst belassen: 50 Warnungen aus Fremdcode und Fehlalarmen (`class-memaccess` bei nachgerechnet korrekter Byte-Arithmetik, `unused-function` aus Vorlageninstanzen, `overloaded-virtual` bei absichtlichem `using file::size;`)
- **b26** – Aufräumen: **4,3 MB Ballast aus dem AppImage**. Die Install-Regel `install-data` schob mit `data/*.*` das gesamte Datenverzeichnis mit – auch reine Bau-Eingaben (`eco.orig`, 1,4 MB, nur von `make_eco_bin.sh` gebraucht), die drei Konvertierskripte und sieben historische Ratinglisten von 2011–2013, die **kein** Codepfad mehr öffnet (darunter `ratings_utf8.ssp.zip` mit 3,5 MB). Nachgezählt: `load.tcl` lädt genau vier Dateien – `eco.bin`, `engines.txt`, `players_list.zip`, `cities.txt`; die Regel installiert jetzt nur noch diese (neue Variable `RUNTIME_DATA`, `uninstall-data` mitgezogen). Die Quelldateien bleiben im Baum. **Dabei fiel eine irreführende Anzeige auf:** `data/dwz-ratings.txt` wird laut Kommentar in `load.tcl` **bewusst nicht** geladen (Altformat), erschien im Dialog „Datenquellen" aber als vorhandene DWZ-Quelle samt Größe und Datum – der Dialog behauptete also Wertungszahlen, die das Programm nie einliest. Der Rückfall auf die mitgelieferte Datei ist entfallen; fehlt die Benutzerdatei, steht dort jetzt korrekt „nicht gefunden" in Rot. Verifiziert an der laufenden AppImage: **41,16 MB → 36,90 MB**, Start ohne Meldung, ECO-Nachschlag liefert für B90/C42/D30 die richtigen Eröffnungsnamen, das Spielerlexikon 557.542 Einträge, und der Dialog zeigt bei absichtlich entfernter DWZ-Datei die rote Fehlanzeige
- **b25** – Fix: **drei Fehler im Scid-Schreibpfad**, gefunden bei einer Durchsicht der Compilerwarnungen. (1) **SI5-Index enthielt falsche Offset-Bits**: `encodeIndexSi5` berechnete `(uint32_t)(item.m_gameOffset >> 32)`, obwohl `m_gameOffset` nur 32 Bit breit ist – ein Rechtsschieben um die volle Breite ist undefiniert, x86 rechnet modulo 32 und lieferte damit die **unteren** 15 Bit statt Null. Scidc las seine eigenen Dateien trotzdem korrekt, weil der Lesepfad den zusammengesetzten Wert wieder auf 32 Bit kürzte; ein fremder SI5-Leser hätte einen völlig falschen Offset berechnet. Der hohe Anteil wird jetzt als echte Null geschrieben, und der Lesepfad meldet einen Offset jenseits von 4 GB als Fehler, statt ihn stillschweigend auf eine falsche Stelle zu kürzen. Der Compiler hatte das als `-Wshift-count-overflow` gemeldet. (2) **Kopieren in eine SI3/SI4/SI5-Datenbank war unmöglich**: zwei Zusicherungen in `Database::exportGames` schlossen sich gegenseitig aus – die äußere Überladung *verlangt* den Zähler `illegalRejected` für Scid-Ziele und reicht ihn an die innere durch, die ihn *verbot*. Die innere Bedingung war invertiert. (3) Im selben Pfad erhöhte `++illegalRejected` den **Zeiger** statt des Zählers; der Zweig war durch (2) nie erreichbar, wäre nach dessen Behebung aber aus dem Ziel gelaufen. **Nicht Ende-zu-Ende verifiziert:** ein Schreibtest scheiterte daran, dass `::scidc::db::new` eine reine Speicherdatenbank anlegt, die sich über die Fernsteuerung nicht an eine Datei binden ließ. Die Korrekturen sind durch Quelltextanalyse belegt (Breite von `m_gameOffset`, die widersprüchlichen Zusicherungen, der Zeigertyp) und die Warnung ist verschwunden
- **b24** – Aufräumen: zwei Altlasten aus dem Ursprungsimport. (1) **Verlorene Profilaktualisierung bei XBoard-Engines**: in `ProbeNewEngine` stand `set e(Profiles:WB [UpdateProfile …]` – die schließende Klammer des Feldnamens fehlte. Anders als zunächst angenommen ist das **kein Syntaxfehler**: Tcl trennt am Leerzeichen, `set` bekommt zwei Argumente und legt klaglos eine skalare Variable mit dem Namen `e(Profiles:WB` an, während das Feld `e(Profiles:WB)` **unverändert** bleibt. Die Aktualisierung ging also lautlos verloren; beim erneuten Abtasten einer XBoard-Engine wurden ihre Optionsprofile nicht übernommen. Nachgestellt und beide Formen gegenübergestellt: alt lässt den Wert stehen und erzeugt eine Streuvariable, neu setzt ihn korrekt. (2) **`checkForNewEngines` entfernt** (80 Zeilen) – die Erkennung systemweit installierter Engines wurde nie aufgerufen und war nicht lauffähig: `} else if {` statt `} elseif {`, undefinierte Variablen (`$fp`, `$parent`), ein `set detected 0` mitten in der Sammelschleife und offene TODOs. Die nur dort benutzte Variable `Plugins` ist mit entfallen. Verifiziert: Anwendung startet, `ProbeNewEngine` bleibt erhalten und richtet eine Engine fehlerfrei ein
- **b23** – Neu: **Ein Willkommensfenster statt zweier Dialoge beim Erststart.** Bisher kam erst die Sprachabfrage, danach die Frage nach den Engines. Beides steht jetzt in einem Fenster: oben die Sprachwahl, darunter die sechs Engines als Auswahlkästchen mit Version und Größe (Stockfish vorausgewählt), unten „Ausgewählte herunterladen" und „Später" samt Fortschrittsanzeige. **Die Sprachwahl schließt den Dialog nicht mehr**, sondern schaltet die Beschriftungen sofort um – geprüft für Deutsch ↔ Englisch. `ChooseLanguage` und `OfferEngineDownload` sind entfallen. **Dabei fiel eine Lücke der bisherigen Übersetzungen auf:** die 31 Texte des Bezugsdialogs aus b21 standen nur in `deutsch.tcl`. Da die Sprachdateien die im Quelltext gesetzten Vorgaben überschreiben und nur die eigene Sprache zurücksetzen, wären sie beim Wechsel auf Englisch deutsch geblieben; sie stehen jetzt samt den 7 neuen Texten auch in `english.tcl`. Verifiziert: Fenster öffnet mit allen sechs Engines, Sprachwechsel benennt Überschrift, Beschriftungen und Knöpfe live um und zurück, Auswahl zweier Engines lädt beide herunter, richtet sie ein und schließt das Fenster
- **b22** – Fix: **RubiChess spielte ohne Netz.** Die Engine lädt ihre Netzdatei `nn-*.nnue` aus dem Verzeichnis des Programms; der Katalog holte aber nur die Programmdatei aus dem Archiv, und die 21 MB große Netzdatei blieb liegen. Die Engine startete trotzdem und antwortete auf UCI – deshalb lief die Einrichtung durch –, meldete aber `Cannot open file nn-bc638d5ec9-20240730.nnue` und spielte ohne Bewertungsnetz. Neues Katalogfeld **`Extra`** für Beidateien, die neben das Programm gehören; `UnpackExtra` legt sie flach dorthin. **Nachgezogen: alle sechs Engines wurden daraufhin nicht nur gestartet, sondern rechnen lassen** – Stockfish e2e4 (949 000 Knoten/s), Fairy-Stockfish e2e4 (709 000), RubiChess g1f3 (1 919 000), Stormphrax e2e4 (940 000), Viridithas e2e4 (759 000), Arasan d2d4. Alle laden ihr Netz, keine vermisst eine Datei. Der Katalog wurde vom Generator gegen die echte GitHub-API neu erzeugt; außer dem neuen Feld hat sich nichts geändert – gleiche Versionen, Größen und Prüfsummen, was den Generator zugleich als reproduzierbar bestätigt
- **b21** – Neu: **Motorenverwaltung mit Bezugsdialog.** Unter Einstellungen → Motoren gibt es den Knopf „Motoren herunterladen": eine Zeile je Engine mit Version, Größe, Zustand sowie den Knöpfen „Herunterladen"/„Entfernen" und „Projektseite", dazu „Nach neueren Versionen suchen" und eine Statuszeile, die den Fortschritt (Laden → Prüfsumme → Entpacken → Eintragen) mitschreibt. Der Erststart-Dialog fragt jetzt nur noch, ob die verfügbaren Motoren gezeigt werden sollen, und öffnet denselben Dialog – der frühere Direktdownload aus dem eigenen Repository samt fest verdrahteter URL und Prüfsummen ist entfallen (171 Zeilen in `application.tcl` durch 19 ersetzt). **Alteinträge entfernt:** die mitgelieferte `engines.dat` verwies auf `stockfish-scidc` und `fairy-stockfish-scidc` aus dem alten Repository; sie ist jetzt leer, Motoren kommen ausschließlich über den Katalog. 31 deutsche Übersetzungen ergänzt. Verifiziert an der laufenden Anwendung: Dialog öffnet aus der Motorenverwaltung heraus, zeigt alle sechs Engines mit Größe und Zustand, der Knopf lädt Fairy-Stockfish herunter und der Zustand springt auf „installiert"/„Entfernen", die Versionssuche meldet für alle sechs den Katalogstand als aktuell
- **b20** – Neu: **Engines kommen direkt von den Originalprojekten** (Unterbau; die Oberfläche folgt). Der Weg über das lokale Repository entfällt. Neuer Katalog `engines/downloads.dat` mit **sechs** Engines und 24 CPU-Varianten: Stockfish 18, Fairy-Stockfish 14, RubiChess 20240817, Stormphrax 8.0.0, Viridithas 20.0.0, Arasan 26.0 – jeweils mit fester Version, URL, Größe und **SHA-256**. Die Prüfsummen stammen aus GitHubs `digest`-Feld bzw. wurden beim Erstellen berechnet; jede geladene Datei wird dagegen geprüft, bevor sie ausführbar gemacht wird. Neues Modul `engine-download.tcl`: liest die Prozessormerkmale aus `/proc/cpuinfo` und wählt die schnellste passende Variante (auf dieser Maschine avx2/bmi2, avx512 wird korrekt übersprungen), lädt, prüft, entpackt und trägt die Engine über `ProbeNewEngine` ein. Vier Archivformen werden unterstützt: nacktes Programm, `.tar` mit Pfad im Archiv, `.zip` mit Datei aus einem Unterordner und `.tar.gz` mit Vollentpackung (Arasan braucht seine Netzdatei daneben). **Zwei Fallen dabei:** (1) Sobald eine Engine läuft, fängt die Prozessverwaltung SIGCHLD ab – Tcls `exec` meldet dann `child process lost`, obwohl das Hilfsprogramm sauber durchlief; nachgemessen an einem 30-MB-Download und beim Entpacken. Ein gemeinsamer Helfer schluckt den Fehler, wenn das erwartete Ergebnis vorliegt – über die Unversehrtheit entscheidet ohnehin die Prüfsumme. (2) `ProbeNewEngine` leitet den Namen aus der UCI-Kennung ab und hängt bei Gleichheit eine Nummer an; aus Stockfish wurde „Stockfish (2)", aus Fairy-Stockfish „Stockfish (3)". Für Katalogeinträge wird der Name jetzt nachträglich gesetzt. Verifiziert: alle sechs Engines heruntergeladen, Prüfsumme bestanden, entpackt, eingetragen – sie melden ihre echten UCI-Kennungen (u.a. „RubiChess 20240817 (bmi2)", „Arasan v26.0-1-gd8613ac")
- **b19** – Fix: **Das Mausrad war unter Tk 9 überall wirkungslos.** Unter X11 lieferte Tk 8.6 Radbewegungen als `<Button-4>`/`<Button-5>`; **Tk 9 setzt die X11-Knöpfe 4–7 selbst in `<MouseWheel>` mit `%D` = ±120 um** (`tkEvent.c`, `Tk_HandleEvent`) und stellt dafür kein ButtonPress mehr zu. Sämtliche `if {[tk windowingsystem] eq "x11"}`-Zweige mit Radbindungen waren damit tot – in **neun** Dateien: Partien- und Namenslisten (`scrolledtable.tcl`, `table.tcl`), Auswahllisten (`tlistbox.tcl`), Rollrahmen (`scrolledframe.tcl`), der zentrale Helfer `::widget::bindMouseWheel` (`misc.tcl`), die Fensterverwaltung (`twm.tcl`), Schachbrett (`app-board.tcl`), Partiediagramme (`app-pgn.tcl`), Partiebrowser (`browser.tcl`) und Stellungseingabe (`setup-board.tcl`). Alle binden jetzt `<MouseWheel>` und leiten die Richtung aus `%D > 0` ab (entspricht dem früheren `Button-4`, Rad nach oben). **Dabei zeigte der Test einen zweiten, älteren Mangel:** die vorhandenen Nicht-X11-Zweige übergaben den Richtungsausdruck als geklammertes *Listenelement* (`{[expr …]}`) oder ließen `[expr …]` bereits beim Binden laufen – beides kommt nie zur Auswertung. Die Bindungen werden deshalb jetzt durchweg mit `format` als **Skript** zusammengesetzt, sodass `%D` beim Ereignis ersetzt und der Ausdruck dann ausgewertet wird; gleiches gilt für `$number`/`$units` in `bindMouseWheel`, die in geschweiften Klammern zur Ereigniszeit gar nicht existierten. Verifiziert an der laufenden Anwendung mit erzeugten Radereignissen: Rad abwärts schiebt die Partienliste 0 → 10 → 20 → 30, aufwärts wieder 30 → 20 → 10 – richtige Richtung, 10 Zeilen je Rastung wie vorher, keine Fehlermeldung
- **b18** – Fix: **Partienliste brach beim Blättern ab** – `positive integer expected as 2. argument to ::scidc::db::get`, ausgelöst durch `::scidc::db::get gameInfo **180.0** …`. Der Zeilenindex `(start)` der `scrolledtable` war ein **Fließkommawert**. Er entsteht in Ausdrücken der Form `max(0, min($start, $(size) - $(height)))` – in Tcl genügt dort ein einziger Fließkomma-Operand, damit das ganze Ergebnis einer wird, und unter Tk 9 liefern etliche Maß- und Geometrieabfragen skalierbare Bildschirmdistanzen statt Ganzzahlen. `(start)` ist aber per Definition ein Zeilenindex. Er wird jetzt an **allen vier** Zuweisungsstellen ganzzahlig gehalten: beim Wiederherstellen nach einem Datenbankwechsel, in `see`, im zentralen Trichter `Scroll` und am Eingang von `SetStart` (dessen ±1-Schnellpfade ohnehin ganzzahlig vergleichen). **Offen geblieben:** welcher konkrete Bedienschritt den Fließkommawert erzeugt hat – über Skala, Rollbalken, `moveto`, Seiten- und Zeilenschritte ließ er sich nicht nachstellen. Die Absicherung greift unabhängig davon an der Stelle, an der der Wert seine Bedeutung bekommt. Zusätzlich in derselben Prozedur behoben: ein **Syntaxfehler aus dem Ursprungsimport**, bei dem ein `else` innerhalb des `if`-Rumpfes stand und damit als Befehl ausgeführt wurde (`invalid command name else`) – er schlug zu, sobald die Tabelle leer war und eine Auswahl bestand
- **b17** – Fix: **Kreuztabelle brach bei manchen Turnieren ab** – `assertion failed: parity < m_parity` in `db_tournament_table.cpp:1357`, gefunden beim Durchtesten der in b16 wiederhergestellten Kreuztabelle (8 von 10 Stichproben liefen, zwei nicht). `m_parity` – die größte Zahl Partien gegen denselben Gegner – wird in `computePerformance` über den Vergleich der **Spielerzeiger** ermittelt. `emitCrossTable` zählt dagegen über die **Spaltennummer**, und zwar *nach* der Faltung `oppId -= groupSize`, mit der ein fälschlich als Scheveningen erkanntes Turnier auf eine Gruppe zusammengelegt wird. Dabei fallen zwei verschiedene Gegner auf dieselbe Spalte, die Wiederholungszahl wird größer als `m_parity`, und `resultList[oppId][parity]` schreibt **hinter das Zeilenende** – im Release-Build ohne Assertions ein Stapelüberlauf. Per Diagnoseausgabe belegt: `size 18`, `groupSize 9`, `parity` erreichte 10 bei `m_parity` 10. Der Zugriff ist jetzt auf `m_parity` begrenzt; die Ausgabeschleife liest ohnehin nur `j < m_parity`, mehr wäre also gar nicht darstellbar. Verifiziert an `twic1642.si5`: alle zehn Stichproben öffnen fehlerfrei (vorher acht), null Assertions; die zuvor abstürzende Tabelle „Chess.com Open Playoffs" rendert 2070×638 Pixel ohne Protokolleintrag. **Nicht behoben:** dass dieses Turnier überhaupt als Scheveningen eingestuft wird – die Faltung ist erklärtermaßen ein Notbehelf für genau diese Fehleinstufung, und Partien jenseits von `m_parity` bleiben in einer gefalteten Spalte unsichtbar
- **b16** – Fix: **Spieler-Steckbrief brach ab** – `expected integer but got ""` in `player-card.tcl::UpdateContent`. Der `incr` war nur das Symptom: `[$w minbbox]` lieferte eine leere Liste, weil das dargestellte Dokument **leer** war. Ursache ist eine **fehlende Datei**: die Steckbriefe werden über TeX-artige Skripte erzeugt, und `common.eXt` zieht in Zeile 27 `\input\plain`. Diese Makro-Basis liegt in `src/util/libTeXt/plain.eXt` und wird vom Make-Ziel **`install-scripts`** ausgeliefert – `build-appimage.sh` rief beim Erst-Befüllen des AppDir aber nur `install-data` auf. Die Datei fehlte deshalb, und der Aufbau endete mit `! I can't find file 'plain'. ! Emergency stop.` **Betroffen war nicht nur der Steckbrief:** alle acht eXt-Skripte ziehen `\input\common` – Kreuztabelle, Ranglisten, Schweizer System, KO-, Match-, Scheveninger- und Simultantabellen scheiterten an derselben Stelle. `build-appimage.sh` ruft jetzt `install-scripts` mit auf und kopiert `plain.eXt` zusätzlich bei **jedem** Build (wie schon die Rating-Skripte), da `SHAREDIR` nur beim Erst-Build befüllt wird. Zusätzlich weicht `UpdateContent` bei leerer `minbbox` jetzt auf `bbox` aus – so wie `html.tcl` an derselben Stelle –, damit ein leeres Dokument nicht wieder in einer unverständlichen Zahlenmeldung endet. Verifiziert: Steckbrief öffnet, Titel „Spielerkarteikarte: Duda, Jan-Krzysztof", `minbbox` liefert `8 8 808 797` statt leer, 7039 Byte HTML, Protokoll leer
- **b15** – Fix: **Absturz (Speicherzugriffsfehler) bei `view::search` ohne Abfrage.** Beim Testen der Suche über eine große Datenbank stürzte die Anwendung reproduzierbar ab, sobald `::scidc::view::search <db> <variante> <view> <op> <filter>` **ohne** das optionale Abfrageargument aufgerufen wurde. In `tcl_view.cpp::cmdSearch` lautete die Prüfung `if (objc + n >= 6)` statt `if (objc >= 6 + n)`; mit angegebener Variante (`n = 1`) und ohne Abfrage (`objc = 6`) traf sie zu und las `objv[6]` **hinter dem Ende des Argumentfelds**. Die Zeile unmittelbar darunter benutzt bereits die richtige Form `objc == int(6 + n)`, was den Tippfehler bestätigt. Die Stelle stammt unverändert aus dem Ursprungsimport (Scidb r1531) und war nur so lange harmlos, wie hinter `objv` zufällig ein NULL-Abschluss lag. Betroffen sind die Aufrufe zum Zurücksetzen der Nebenfilter in `app-db-positions.tcl`, `app-db-sites.tcl`, `app-db-events.tcl`, `app-db-players.tcl` und `app-db-annotators.tcl` – alle rufen genau diese Form auf. Verifiziert: vorher Absturz mit Speicherabzug, jetzt läuft dieselbe Folge durch
- **b14** – Fix: **Datenbanken mit mehr als ~128 Partien ließen sich nicht öffnen** – `assertion failed: checkClassInvariance()` in `db_filter.cpp:56`. Ursache ist eine **eingeschleppte Regression** aus `ad206ca` (23.07.2026, „Alle static_cast in mstl-Bibliothek durch C-Style-Casts ersetzt"): in `m_bitset.ipp::fill` wurde `memset(static_cast<void*>(m_bits + first), …)` zu `memset((void*)m_bits + first, …)` umgeschrieben. Damit bindet der Cast nur noch an `m_bits`, und die Addition rechnet **byteweise** statt elementweise (`void*`-Arithmetik als GCC-Erweiterung) – der Speicher wird an der falschen Stelle beschrieben. Korrekt ist `(void*)(m_bits + first)`. Betroffen waren alle vier Aufrufer (`bitset::set`/`reset` mit Bereich sowie `resize`), damit `Filter::set()` und über dieses jedes Öffnen einer Datenbank. Warum es so lange unbemerkt blieb: `bitset::set(0, size-1)` nimmt den `fill`-Zweig nur, wenn der Bereich **mehr als zwei Maschinenwörter** umfasst – kleine Datenbanken (die Testdatenbank hatte 8 Partien) blieben in einem einzigen Wort und funktionierten. Der übrige Commit wurde vollständig nachgeprüft: die Umschreibungen in `m_utility.ipp`, `m_function_base.ipp`, `m_list.ipp`, `m_ring.ipp`, `m_algorithm.ipp` u.a. sind semantisch gleichwertig, dies war die einzige Verschiebung. Verifiziert mit echtem Vorher/Nachher an derselben Datei: vorher brach `openBase` mit der Assertion ab und die Datenbank blieb geschlossen, jetzt öffnet sie mit **7123 Partien**, drei Partien (erste, mittlere, letzte) laden fehlerfrei, Protokoll ohne eine einzige Assertion
- **b13** – Fix: **`genderbox` griff auf nicht existierende Variablen zu.** `Setup` leitet die Tastaturkürzel für Männlich/Weiblich/Computer aus dem jeweils ersten Buchstaben ab; kollidieren zwei davon, rückt eine Schleife auf den nächsten Buchstaben vor. Diese Schleifen lasen aus `$mc::Female` bzw. `$mc::Computer` – die es nicht gibt, denn die Bezeichnungen stehen im Array `$mc::Gender(f)`/`(c)`, so wie in der Schleife unmittelbar darüber. **Kein Tcl-9-Problem:** der Zugriff wäre auch unter 8.6 fehlgeschlagen. Unbemerkt blieb er, weil die Schleifen nur bei gleichem Anfangsbuchstaben überhaupt betreten werden – in Deutsch (Männlich/Weiblich/Computer → M/W/C) und Englisch kollidiert nichts, in anderen Sprachen könnte es das. Gefunden als Nebenbefund bei der systematischen `mc::`-Prüfung aus b12. Verifiziert an der laufenden Anwendung mit erzwungener Kollision (Maennlich/Maedchen/Maschine): die Schleifen laufen fehlerfrei und liefern M/A/S, also drei verschiedene Kürzel
- **b12** – Fix: **Rechtsklick auf eine Datenbank → „Informationen" brach ab** – `can't read "mc::Variant": no such variable`. Erneut die Tcl-9-Namensauflösung (wie b4 vom 26.07.30 und b3 vom 26.08.01), diesmal in einer Spielart, die die bisherigen Prüfungen nicht erfassten: der Namensraum `mc` existiert relativ zum Aufrufort durchaus, nur die **Variable** darin nicht – sie liegt im globalen `::mc`. Tcl 8.6 fiel darauf zurück, Tcl 9 nicht mehr. In `database-switcher.tcl::Properties` kam erschwerend hinzu, dass die Zeile darüber den Rückfall bereits korrekt ermittelt (`if {[info exists mc::$var]} … else …`), das Ergebnis `$txt` dann aber **nicht benutzt** wurde; der `else`-Zweig hatte gar keinen Rückfall. Beide Zweige verwenden jetzt `$txt`. Anschließend wurde der **gesamte Tcl-Baum systematisch geprüft**: alle 1112 `mc::`-Verweise mit ihrem Namensraum-Kontext erfasst und gegen die tatsächlich vorhandenen Variablen der laufenden Anwendung gehalten. Dabei kamen **11 weitere** Stellen ans Licht, die genauso gebrochen wären – `application.tcl` (`langID`), `app-twm.tcl` (`Page`, `Tab`, `Layout`), `fileselectionbox.tcl` (`Variant`, `VariantName`), `export.tcl` (`Game`), `game.tcl` und `start.tcl` (`InternalMessage`) sowie `terminationbox.tcl` (`White`/`Black`, sechs Zeilen); alle sind jetzt absolut qualifiziert. Gegenprobe: null verbleibende Verweise dieser Klasse. Verifiziert an der laufenden Anwendung: Informationsfenster öffnet fehlerfrei und ist vollständig gefüllt, inklusive der zuvor abstürzenden Zeile „Schachform: Normalschach"
- **b11** – Fix: **Speichern im Partie-Dialog brach ab** – `unknown or ambiguous subcommand "bytelength"`. `string bytelength` ist in Tcl 9 **entfallen**. Zwei Fundstellen: (1) `save-replace.tcl::TruncateValue` kürzt Feldwerte auf die Datenbankgrenze von 255 **Byte** – ersetzt durch `string length [encoding convertto utf-8 …]`, was die Byte-Semantik exakt erhält (und für die Datenbank sogar korrekter ist als Tcl 8s modifiziertes UTF-8). (2) `import.tcl:873` prüft die Figurensätze der Auswahlliste. Dort wurde die Byte-Semantik **bewusst beibehalten**, damit sich die Liste nicht ändert – mit einem Kommentar versehen, denn die Prüfung meint erkennbar „sechs Figuren", zählt aber Bytes: Sätze mit nicht-lateinischen Buchstaben (`bg`, `el`, `ru` …) haben sechs Zeichen, aber zwölf Bytes und fallen dadurch aus der Liste. Das war schon unter Tcl 8.6 so und ist damit ein eigenständiger, unabhängig zu entscheidender Mangel. Verifiziert: `TruncateValue` lässt „Wagner, Steffen" unverändert und ohne Warnung durch, kürzt 300 ASCII-Zeichen auf 255 Byte und 200 Umlaute (400 Byte) auf 127 Zeichen = 254 Byte – die Grenze wird nie überschritten
- **b10** – Fix: **Partie in eine andere Datenbank speichern brach ab** – `bad option "variable": must be add, info, or remove`. `save-replace.tcl` registrierte die Traces auf die Eingabefelder des Speichern-Dialogs noch mit der **in Tcl 9 entfernten** Altform `trace variable $var w $cmd`; seit Tcl 9 gibt es nur noch `add`/`info`/`remove`. Der Dialog wurde dadurch mitten im Aufbau abgebrochen und erschien gar nicht. Umgestellt auf `trace add variable … write …`. Nebenbei behoben: die Altform umging den `trace`-Wrapper in `utils/tcl_bugs.tcl`, der vor jedem `add` ein `remove` absetzt – ohne ihn sammelten sich beim wiederholten Öffnen des Dialogs doppelte Traces an, genau das Leistungsproblem, für das der Wrapper geschrieben wurde. Der gesamte Tcl-Baum wurde nach weiteren in Tcl 9 entfallenen Befehlen abgesucht (`trace variable/vdelete/vinfo`, `case`, `tcl_precision`, `array startsearch/nextelement/donesearch/anymore`, `unsupported0`): dies war die einzige Fundstelle. Verifiziert an der laufenden Anwendung: Partie geladen, Speichern-Dialog über `saveGame add` in eine zweite Datenbank geöffnet – Dialog ist sichtbar, alle fünf Traces (`white-name`, `black-name`, `event-title`, `event-site`, `game-annotator`) sind mit Operation `write` registriert, je genau einer
- **b9** – Fix: **Zuletzt geöffnete Datenbanken ließen sich nicht öffnen** – der Klick auf einen Eintrag der Willkommensseite endete im Fehlerdialog „Datei kann nicht geöffnet werden", während dieselbe Datei über Datenbank→Öffnen problemlos lud. `recentFiles` (`app-database.tcl`) kürzt das Home-Verzeichnis im Pfad zu `~` – gespeichert ist `/home/…/neue_partien.sci`, weitergereicht wird `~/Downloads/…`. `openBase` normalisierte diesen Pfad mit `file normalize`, und **Tcl 9 expandiert `~` nicht mehr** (TIP 602): aus `~/Downloads/…` wurde `<cwd>/~/Downloads/…`, was nicht lesbar ist. Dieselbe Ursache wie in b5 vom 26.07.30, nur an einer weiteren Stelle. Behoben durch `file normalize [file tildeexpand $file]` in `openBase`. Das ist der gemeinsame Engpass beider Aufrufwege – **betroffen war nämlich auch das Menü „Zuletzt geöffnet"** (`addRecentlyUsedToMenu`), das denselben gekürzten Pfad weiterreicht; als Nebeneffekt funktionieren jetzt auch von Hand eingegebene `~`-Pfade im Öffnen-Dialog. Verifiziert an der laufenden Anwendung: Eintrag `~/Downloads/neueDB/neue_partien.sci` aus der Liste geöffnet, `openBase` liefert 1, `::scidc::db::get open?` bestätigt die geöffnete Datenbank
- **b8** – Fix: **Tabellenspalten mit Dehnung waren unter Tk 9 zerstört** – im Spielerlexikon fehlten dadurch sämtliche Spielernamen, und die Kopfzeilen standen nicht mehr über ihren Daten. Gemessen hatten die Spalten `lastName` und `firstName` die Breite **−2 147 483 500**, also `INT_MIN + 148`. Ursache ist eine Verhaltensänderung in **Tk 9s `tkConfig.c`**: bei einer `TK_OPTION_PIXELS`-Option mit `TK_OPTION_NULL_OK` und leerem Wert legt Tk jetzt den Sentinel `INT_MIN` im Integer-Feld ab (`newPixels = INT_MIN`), wo Tk 8.6 eine `0` hinterließ. TkTreeCtrl ist gegen die alte Zusage geschrieben und prüft in `LayoutColumns` mit `if (column->width == 0)` auf „nicht gesetzt"; der Sentinel rutschte deshalb als Spaltenbreite durch und wurde anschließend noch um den Dehnungsanteil erhöht. Behoben durch `Column_NormalizeNullPixels`, das `width`/`minWidth`/`maxWidth`/`stepWidth` nach jedem `Tk_SetOptions` **und** nach `Tk_InitOptions` auf den alten Vertrag zurücksetzt – der Zustand „nicht gesetzt" wird ohnehin über den `Tcl_Obj`-Zeiger geführt (`TreeColumn_Width/MinWidth/MaxWidth`), das Integer-Feld ist dafür nicht maßgeblich. **Der Fehler betraf weit mehr als das Spielerlexikon:** 47 Dehnspalten in 13 Tabellen, darunter alle Partienlisten, die Zugbaum-Info sowie die Spieler-, Veranstaltungs- und Ortslisten. Verifiziert: alle 17 TreeCtrl-Tabellen der laufenden Anwendung ohne negative Spaltenbreite, Namensspalte mit Zellfläche 41–189 px und Inhalt. Die übrigen 30 `NULL_OK`-Pixeloptionen im Fork wurden geprüft und sind unauffällig – `tk_notebook.cpp` verrechnet über `MAX(0, …)`, `tk_multiwindow.cpp` prüft auf `> 0`, beides verträgt den Sentinel
- **b7** – Änderung: **Engine-Download auf die neue Forgejo-Instanz umgestellt** (Release `engines-v1` der eigenen Forgejo-Instanz). Damit ist die letzte Codeberg-Nennung aus dem Programm verschwunden. Die Umstellung allein hätte den Download allerdings **funktionsunfähig** gemacht: der Server nutzt ein selbstsigniertes Zertifikat, und `DoEngineDownload` ruft `wget`/`curl` ohne Ausnahme für die Zertifikatsprüfung auf – der Abruf endet mit `SSL certificate problem: self-signed certificate`. Der Downloader lädt deshalb jetzt **zuerst mit Zertifikatsprüfung** und wiederholt den Versuch nur bei deren Scheitern ohne Prüfung (`--no-check-certificate` bzw. `-k`). Für regulär zertifizierte Quellen ändert sich damit nichts, der zweite Versuch greift dort nie. Die Integrität hängt ohnehin nicht am Zertifikat, sondern an den **fest hinterlegten SHA-256-Prüfsummen**, gegen die jede Datei vor dem `chmod +x` geprüft wird – eine untergeschobene Datei fällt dabei auf. Die Prüfsummen bleiben unverändert: beide Release-Dateien wurden abgerufen und sind byteidentisch mit den bisherigen (`stockfish-scidc` 92 623 904 Byte, `fairy-stockfish-scidc` 2 333 632 Byte). **Zu beachten:** der Rechnername löst auf eine private Adresse auf – der Download funktioniert damit nur innerhalb des eigenen Netzes, für auswärtige Nutzer der AppImage bleibt er ohne öffentlich erreichbare Quelle wirkungslos
- **b6** – Änderung: **Verweise auf Codeberg entfernt.** Im „Über"-Dialog (`info.tcl`) entfällt die Projektzeile `[Url https://codeberg.org/…]`, der Abstand darunter bleibt erhalten. Ebenfalls bereinigt: der Kommentar in `build-appimage.sh` und sechs Stellen in `CLAUDE.md` – dort ist der Abschnitt „Release auf Codeberg veröffentlichen" durch ein anbieterneutrales „Release veröffentlichen" ersetzt; die beiden allgemeingültigen Punkte (Tag-Namen ohne Leerzeichen, Engine-Binaries als separater Release statt im AppImage) bleiben, die Forgejo-spezifischen Hinweise entfallen. **Noch offen:** die Bezugsquelle des Engine-Downloads in `application.tcl` (`baseUrl …/releases/download/engines-v1`) – das ist keine Erwähnung, sondern eine Funktionsabhängigkeit und wird gegen die neue Adresse getauscht
- **b5** – Fix: **Der „Über"-Dialog im Hauptmenü brach ab** – `unexpected byte sequence starting at index 7: '\xB7'` in `::tcl::encoding::convertfrom utf-8 {Claude · Anthropic}`. `info.tcl` besaß mit `proc Enc {name} { return [encoding convertfrom utf-8 $name] }` eine Alt-Behelfslösung aus der Tcl-8-Zeit: damals wurden Quelldateien in der *Systemkodierung* gelesen, sodass die UTF-8-Bytes des Quelltexts als Einzelzeichen ankamen und ein zweites Mal dekodiert werden mussten. Tcl 9 liest Quelldateien selbst als UTF-8 – die Namen sind bereits korrekt, und der zweite `convertfrom`-Lauf scheitert am Profil `strict`, sobald ein Name ein Nicht-ASCII-Zeichen enthält (hier das `·` U+00B7). `Enc` entfernt, `Name` gibt den Namen unverändert zurück. Bei der Suche nach derselben Fehlerklasse fielen zwei weitere Stellen auf, die noch niemand ausgelöst hatte: **`end.tcl`** hatte eine identische `Enc`-Kopie, über die `notYetImplemented` seine Meldungen schickte – der deutsche, spanische und italienische Text hätte den Dialog zerlegt (nur Englisch ist reines ASCII); die acht Aufrufe sind jetzt einfache Zuweisungen. **`game.tcl:927`** prüfte auf ein BOM mit `[encoding convertfrom identity "\xef\xbb\xbf"]` – die Kodierung `identity` gibt es in Tcl 9 **nicht mehr** (`unknown encoding "identity"`), was die Wiederherstellung von Sicherungsdateien beim Start abgebrochen hätte. Da die Datei ohnehin als UTF-8 gelesen wird, kommt ein BOM als einzelnes U+FEFF an; geprüft wird jetzt darauf, die alte 3-Zeichen-Form bleibt zusätzlich erkannt
- **b4** – Fix: **Log-Fenster meldete beim Start „Die Datei Jose.dat ist beschädigt"** – `couldn't read file …: invalid or incomplete multibyte or wide character`. `themes/Jose.dat` enthält als **einzige** Datendatei im Baum ein rohes Latin-1-Byte (`0xE9`, das `é` in der Themenkennung `José|1243683856813|…`); Tcl 9 liest Dateien mit dem Profil `strict` und bricht darauf ab, das Thema fehlte in der Auswahlliste. Drei Ebenen behoben: (1) **Datei** auf UTF-8 umgestellt (222 → 223 Byte) – damit ist der Quellbaum durchgehend UTF-8. (2) **`load::source`** versucht bei einem Encoding-Fehler ein zweites Mal mit `iso8859-1`. Der Retry ist gefahrlos, weil `source` die Datei komplett liest, *bevor* es auswertet – der Abbruch erfolgt also vor jeder Nebenwirkung (verifiziert). Erkannt wird der Fall an `errorCode` = `POSIX EILSEQ`, nicht am (übersetzten) Meldungstext; Latin-1 statt `-profile replace`, damit der gemeinte Text entsteht und nicht U+FFFD. Dadurch laden auch bereits installierte Alt-Themen in `~/.scidc-beta/` wieder. (3) **`::scidc::themes::update`** las die Kennungen bisher mit `-profile replace`, wodurch aus `é` ein U+FFFD wurde – die Vergleichsliste in `start.tcl` enthielt deshalb ihrerseits ein **U+FFFD** statt `é`, beide Seiten passten nur zufällig zueinander. Neuer Helfer `ReadLines` (UTF-8, sonst Latin-1) ersetzt beide `gets`-Schleifen, die Vergleichsliste enthält jetzt das echte `José`
- **b3** – Fix: **Hauptmenü ließ sich nicht öffnen** – `can't set "tk::Priv(menu:window)": parent namespace doesn't exist`. Ursache ist dieselbe Tcl-9-Verhaltensänderung wie in b4 vom 26.07.30 (Tcl 9 löst teilqualifizierte Variablennamen nur noch relativ zum aktuellen Namensraum auf und fällt nicht mehr auf den globalen zurück); drei Stellen waren damals übersehen worden, weil ihr Name den **eigenen** Namensraum wiederholt und dadurch bei einer Textsuche nach `$::`-Kandidaten nicht auffällt. `tcl/contrib/tkmenu.tcl:1372` schrieb in `proc ::tk::PostOverPoint` nach `tk::Priv(…)`, was relativ zu `::tk::tk::Priv` aufgelöst wird – das Menü wurde zwar gepostet, brach danach aber mit einem Fehlerdialog ab. Ebenso: `tcl/contrib/filelist-bindings.tcl:111` (`set TreeCtrl::Priv(selectMode)` in `::TreeCtrl::FileListButton1` → jetzt schlicht `set Priv(…)`, die proc deklariert `variable Priv` bereits) und `tcl/widgets/entrybuttonbox.tcl:111` (`ttk::entrybuttonbox::${w}::Vars` innerhalb von `::ttk::entrybuttonbox`, betraf nur den `invoke`-Unterbefehl – die gleichlautenden Zeilen 216/222 stehen in `bind`-Skripten und laufen im globalen Namensraum, funktionierten also). Der gesamte Tcl-Baum wurde per Skript auf diese Fehlerklasse abgesucht (Namensraum-Kontext je Zeile verfolgen, teilqualifizierte Referenz gegen die Menge tatsächlich existierender Namensräume prüfen): es sind genau diese drei
- **b2** – Fix: **Tk 9 liefert für Menü-Indizes `""` statt `"none"`.** `[$menu index last|end|active|<n>]` gab in Tk 8.6 den Wert `none` zurück, wenn der Index auf keinen Eintrag zeigt – in Tk 9 ist es der leere String. Symptom war ein Fehlerdialog beim Öffnen des **Hauptmenüs**: `::toolbar::addToolbarMenu` prüfte `if {$i eq "none"} { set i -1 }`, die Prüfung griff nicht mehr, und das folgende `incr i` brach mit „expected integer but got """ ab. Der Fehler war nicht auf die Toolbar-Menüs beschränkt – betroffen waren neun weitere Stellen, darunter **sechs im geforkten Tk-Menü-Bindungscode `tcl/contrib/tkmenu.tcl`** (einer Kopie von Tks eigenem `menu.tcl` aus der 8.5-Ära, die Tk 9s Bindungen überschreibt): `MenuNextEntry` lief bei leerem Menü in denselben Arithmetikfehler, und `MenuFirstEntry` kehrte durch `[$menu index active] ne "none"` **immer sofort zurück**, aktivierte also nie den ersten Eintrag – die Tastaturnavigation in Menüs war damit stillschweigend kaputt. Ebenfalls korrigiert: `misc.tcl::menuItemHighlightSecond` (Arithmetik auf leerem Index), `gamebar.tcl`, `app-db-games.tcl` (leeres Menü bekam einen führenden Separator) und `scrolledtable.tcl` (öffnete ein leeres Kontextmenü). Alle Prüfungen akzeptieren jetzt beide Schreibweisen (`in {none {}}` / `ni {none {}}`). Nicht angefasst: gleichlautende `none`-Vergleiche in `gametable.tcl`, `eventtable.tcl` und `tlistbox.tcl` – das sind Zeilen-/Item-Indizes der eigenen Tabellenwidgets, kein Menü-API
- **b1** – Aufräumen: die letzten Tcl/Tk-8.6-Reste nach dem Umstieg auf 9.0 beseitigt. (1) **Echter Bug:** `tcl/help/make_html.tcl` forderte `package require Tk 8.6--` (doppelter Bindestrich = ungültige Versionsangabe, `expected versionMin-versionMax`) – der Help-HTML-Generator war damit schon unter 8.6 nicht lauffähig. Alle sechs Generator-/Hilfsskripte (`make_html`, `make_index`, `make_contents`, `make_template`, `make_cql`, `update-scidb-photo-files`) stehen jetzt auf `Tcl 9` bzw. `Tk 9`. (2) `toolbar.tcl`: der Aktivierungszweig für `icons:x11Hack` (`[info tclversion] <= "8.6"`) konnte ab Tcl 9 nie mehr zutreffen – entfernt. **Verhaltensänderung beachten:** der Umweg umging einen Zentrierungsfehler beim Bemalen von Buttons mit Icons (Tk Toolkit Bug #2433781) und war unter 8.6 aktiv, jetzt ist er aus; die Option bleibt erhalten und lässt sich wieder auf `true` setzen. (3) `configure`: `IgnorePatches` (nur 8.6-Betas) geleert, der Sonderfall für die instabile Tk-Bibliothek 8.5.10 samt Warnmeldung entfernt, tclsh-Suchschleife auf 9.0/8.6 verkürzt – das erzeugte `Makefile.in` ist byteweise identisch zum vorherigen. (4) `INSTALL`/`README` nannten noch Tcl/Tk 8.6 als Build-Voraussetzung; `INSTALL` listet jetzt bewusst **keine** Tcl/Tk-Distributionspakete mehr, weil Scidc gegen die *privaten* Header baut, die Distributionen üblicherweise nicht ausliefern – Schritt 1 (`build-tcltk.sh`) liefert sie. (5) Veralteter Kommentarverweis auf `tcl8.6/tkInt.h` in `tk_ogl.cpp` richtiggestellt

## 26.07.30

- **b6** – Modernisierung: **Tcl/Tk 8.6 wird nicht mehr unterstützt**, Mindestanforderung ist jetzt Tcl/Tk 9.0. Entfernt: die mitgelieferten Kopien interner Tcl/Tk-Header (`src/tk/tk8.6/`, `tk8.7/`, `tcl8.6/`, `tcl8.7/` – 33 Dateien, 23486 Zeilen) samt 216 makedepend-Abhängigkeitszeilen darauf; der 3206-zeilige Tk-8.6-Fork des panedwindow-Widgets in `tk_panedwindow.cpp` (er war schon immer nur für Tk 8.6 aktiv, unter Tk 9 wird Tks eigenes panedwindow benutzt – die Datei ist nur noch ein Stub); die Versions-Guards in unserer eigenen Kompatibilitätsschicht (`tk_compat.h`, `sys_compat_tcl9.h`). Angehoben: `TCL_PREREQ(8,6)` → `(9,0)`, alle `package require Tcl/Tk 8.6-` → `9` (23 Stellen), alle `Tcl_InitStubs`/`Tk_InitStubs`/`Tcl_PkgRequire`-Versionen auf `"9.0"`, `build-tcltk.sh`-Standardversion auf 9.0.4, `configure`-Versionsliste auf `{9.0}`. Die Guards **innerhalb** der drei geforkten Megawidgets bleiben erhalten – das sind Upstream-Guards aus Tk selbst, deren Entfernung spätere Abgleiche erschweren würde. Verifiziert: Vollneubau (487 Objekte) fehlerfrei, Anwendung startet, öffnet Datenbank, Sprach- und Theme-Wechsel ohne Fehler
- **b5** – Modernisierung: Phase 8 Teil 16 – Laufzeitfehler unter Tcl 9 behoben, die erst beim Benutzen auftraten. (1) **Tilde-Expansion**: Tcl 9 expandiert `~` in Dateinamen nicht mehr (TIP 602), `[file nativename ~]` lieferte den Literal `~`. Sämtliche Benutzerdaten landeten dadurch unter `<cwd>/~/.scidc-beta/` statt im Home-Verzeichnis; die Anwendung hielt jeden Start für einen Erststart, blieb im Sprachdialog hängen und öffnete keine übergebenen Dateien. Behoben in `start.tcl` (plus `menu.tcl`, `tools/board.tcl`) über `file tildeexpand` mit 8.6-Fallback. (2) **`cget -sliderlength`** liefert in Tk 9 eine skalierbare Bildschirmdistanz (`22.5p`) – in `scrolledtable.tcl` über `winfo pixels` umgerechnet. (3) **Sprachdateien**: `italiano.tcl`, `magyar.tcl` und `svenska.tcl` enthielten je eine in Latin-1 nachgetragene Zeile (`NightMode`), `lang/nag/espanol.tcl` war komplett **Mac Roman** kodiert – deklariert war jeweils UTF-8. Unter 8.6 gab das stillen Zeichensalat, unter Tcl 9 brach die gesamte Übersetzung ab. Daten auf UTF-8 korrigiert (`Modalità notte`, `Éjszakai mód (sötét)`, `Nattläge (mörkt)`, `Única jugada …`) und die drei Lesestellen in `i18n.tcl` mit `-profile replace` abgesichert, damit ein einzelnes falsches Byte nie wieder eine komplette Sprache kippt
- **b4** – Modernisierung: Phase 8 Teil 15 – **Scidc startet unter Tcl/Tk 9.0 mit vollständiger Oberfläche**. Vier Tcl-9-Verhaltensänderungen behoben: (1) Namensauflösung – Tcl 9 sucht unqualifizierte bzw. relativ qualifizierte Variablennamen nicht mehr zusätzlich im globalen Namensraum; 19 Stellen absolut qualifiziert (`$::tcl_platform`, `$::mc::input`, `$::tk::Priv`, `$::scidc::dir::*`, `$::ratingbox::ratings`, `$::country::icon::flag`, …). (2) Encoding – Kanäle nutzen in Tcl 9 das Profil `strict`; das Lesen der Theme-`.dat`-Dateien bricht bei Alt-Dateien mit Latin-1-Bytes ab (`fconfigure -profile replace`). (3) `ttk::combobox::LBMaster` heißt in Tk 9 `LBMain` – Kompatibilitäts-Alias in `tcombobox.tcl`. (4) ttk-Style-Paddings sind in Tk 9 skalierbare Bildschirmdistanzen (`1.5p`) und nicht mehr direkt rechenbar – in `theme.tcl`, `twm.tcl` und `tcombobox.tcl` über `winfo pixels` umgerechnet. Außerdem meldet der Startup-Fehlerpfad in `end.tcl` jetzt die eigentliche Fehlerursache statt nur „Start-up failed"
- **b3** – Modernisierung: Phase 8 Teil 14 – **Tcl/Tk-9-Build ist jetzt warnungsfrei**. 108 + 40 Stellen behoben, an denen `int*` an `Tcl_Size*`-Ausgabeparameter übergeben wurde (`Tcl_GetStringFromObj`, `Tcl_ListObjGetElements`, `Tcl_ListObjLength`) – auf 64 Bit schreibt Tcl dort 8 Byte in eine 4-Byte-Variable, also stiller Stack-Überschreiber. Betroffen: `treectrl` (tkTreeUtils/Column/Item/Ctrl/Elem/Style, qebind), `text` (tkText, tkTextBTree/Disp/Image/Mark/Tag/Wind/Priv), `html` (css, csssearch, htmldecode, htmltcl, htmlparse, swproc) und `tkdnd`. Zusätzlich: `Tk_CustomOptionSetProc/GetProc`-Offsets auf `Tcl_Size`, `Tk_SelectionProc` (`TextFetchSelection`) auf `Tcl_Size`, `Tcl_FreeProc` (`TreeDestroy`) auf `void*`, `TkSendVirtualEvent`/`TkNewWindowObj`/`TkpAlwaysShowSelection` auf die öffentliche Tk-9-API umgestellt (die Ersatzimplementierungen in `tkMisc.c` entfallen unter Tk 9), `TK_JUSTIFY_NULL` in den treectrl-`switch`-Anweisungen behandelt, `Tcl_Size`-Shim für Tcl 8.6 in `tk_compat.h`
- **b2** – Fix: Tcl 9 brach den Start mit „invalid or incomplete multibyte or wide character" ab – `board-square.tcl`, `board-piece.tcl` und `board-texture.tcl` enthielten je ein rohes Latin-1-`°` (0xB0) in `-text "$deg°"`, das kein gültiges UTF-8 ist. Ersetzt durch die ASCII-Escape `\u00b0`; das Bundle `tcl/scidc-beta` ist damit erstmals durchgehend gültiges UTF-8 (die Mixed-Encoding-Falle ist an dieser Stelle beseitigt)
- **b1** – Modernisierung: Phase 8 Teil 13 – **erster erfolgreicher Link gegen Tcl/Tk 9.0**. Korrupte Forward-Deklarationen in `tk_png.cpp` repariert (fehlgeschlagene `_ANSI_ARGS_`-Ersetzung); `tk_compat.h` um die in Tcl/Tk 9 umbenannte bzw. entfallene API erweitert (`TkpDrawHighlightBorder`→`Tk_DrawHighlightBorder`, `TkpGetSystemDefault`→`Tk_GetSystemDefault`, `Tk_BackgroundError`→`Tcl_BackgroundException`, `panic`→`Tcl_Panic`, `TclGetIntForIndex`→`Tcl_GetIntForIndex`-Wrapper); `stdarg.h` in `htmltcl.c` ergänzt; `Tk_CustomOptionSetProc`-Signatur in `tk_notebook.cpp` korrigiert (`flags` bleibt `int`); Versions-Makro in `src/Makefile` aus `Makefile.version` statt hartkodiert, `cmdVersion` leitet die Version aus `SCIDB_VERSION` ab

## 26.07.27

- **b1** – Modernisierung: Phase 8 Teil 3 – Tcl_Size-Anpassungen für Command-Funktionen (int objc → Tcl_Size objc) und lokale Variablen in allen C++-Dateien (tcl_application.cpp, tcl_board.cpp, tcl_compare.cpp, tcl_crosstable.cpp, tcl_database.cpp, tcl_engine.cpp, tcl_game.cpp, tcl_misc.cpp, tcl_player.cpp, tcl_position.cpp, tcl_progress.cpp, tcl_sort.cpp, tcl_tree.cpp, tcl_view.cpp, tcl_zlib.cpp, tk_busy.cpp, tk_image.cpp, tk_jpeg.cpp, tk_multiwindow.cpp, tk_notebook.cpp, tk_panedwindow.cpp, tk_png.cpp, tk_selection.cpp, tk_session_manager.cpp, tk_twm.cpp, tk_window_manager.cpp, tk_x11.cpp, sys_utf8_codec.cpp)

## 26.07.23

- **b1** – Modernisierung: Phase 8 Teil 2 – Tcl_Size-Anpassungen für Tcl API-Funktionen (Tcl_ListObjGetElements, Tcl_ListObjLength, Tcl_GetStringFromObj, Tcl_GetByteArrayFromObj) in tcl_base.cpp, tcl_board.cpp, tcl_compare.cpp, tcl_crosstable.cpp, tcl_engine.cpp, tcl_game.cpp, tcl_misc.cpp, tcl_player.cpp, tcl_sort.cpp, tcl_view.cpp, tcl_zlib.cpp, sys_utf8_codec.cpp

## 26.07.19

- **b1** – Fix: cmdVersion verwendet jetzt SCIDB_VERSION Makro + Phase 7 Rückbau von static_cast in C-Dateien + Versionsformat ohne Leerzeichen für C++-Kompatibilität + ckalloc/ckfree durch Tcl_Alloc/Tcl_Free ersetzt

## 26.07.13

- **b1** – Modernisierung: Phase 6 – Einfache tkCompat-Wrapper durch öffentliche Tk 8.6 Makros ersetzt

## 26.07.12

- **b12** – Modernisierung: Phase 5 – tk_compat.h in alle Dateien mit tkInt.h integriert
- **b11** – Modernisierung: Phase 3 – Direkte TkWindow-Strukturzugriffe in tk_base.cpp und tk_fixes.cpp durch tkCompat-Wrapper ersetzt; Phase 3.1 – dasselbe für alle Tk-Strukturzugriffe in tk_busy.cpp. (Beide Commits trugen denselben Zähler b11; die Einträge sind hier zusammengeführt.)
- **b10** – Modernisierung: Skript update-version.sh korrigiert (generische Patterns statt hardcoded Versionen)
- **b9** – Modernisierung: Skript update-version.sh zur automatischen Versionssynchronisation hinzugefügt
- **b8** – Modernisierung: Tcl C-API auf moderne Funktionen aktualisiert (Tcl_ResetResult/Tcl_AppendResult → Tcl_SetObjResult, Tcl_Eval → Tcl_EvalEx)
- **b7** – Hilfe: Kommentareditor-Seite ins Englische uebersetzt

## 26.06.28

- **b6** – Hilfe: Englischer Fallback fuer Nicht-Deutsch-Sprachen + 3 en-Seiten ergaenzt
- **b5** – DB: Entsprechungs-Suche als Token-Suche (Reihenfolge/Separator-frei) + ab 3 Zeichen
- **b4** – DB: Entsprechungs-Suche case-insensitive und als Teilstring-Suche
- **b3** – UI: Engine-Info-Felder (Hash/NPS/TB) am TTK-Theme ausrichten
- **b2** – UI: keybar-Tasten am TTK-Theme statt am Color-Scheme ausrichten
- **b1** – Build: GCC 15/C23-Kompatibilität in Tkhtml3 herstellen

## 26.06.15

- **b6** – DB: SI5-Kompaktieren-Crash beheben (fehlendes format::Scid5 in Preconditions)
- **b5** – UI: Kompaktieren-Menüeintrag auch für SI5 anzeigen
- **b4** – DB: Kompaktieren auch für SI5 ermöglichen (gelöschte Partien entfernen)
- **b3** – UI: Dark-Mode: keybar-Tasten (Datum/Ergebnis/Geschlecht) dunkel einfärben
- **b2** – UI: Neue-Datenbank-Dialog: SI5 statt SCI als Standard-Dateityp (Normalschach)
- **b1** – DB: SI5-Index-Decoder erhöht Site-Refcount (decrRef-precondition-Crash beim Ersetzen beheben)

## 26.06.14

- **b6** – UI: darkmode-Theme: TCombobox -padding definieren (stderr-Warnung beheben)
- **b5** – UI: Analyse-Infofelder (Hash/NPS/TB) dunkel + lesbare Schrift im Dark-Mode
- **b4** – UI: Toolbar-Separator: hellen Trennstrich im Dark-Mode beheben
- **b3** – UI: Toolbar-Buttons: grauen Hover-Effekt entfernen
- **b2** – UI: Struktur-/Toolbar-Radiobuttons: ausgewaehlter Button schwarz statt grau
- **b1** – UI: Brett-Toolbar: gedrueckte Checkbutton-Schalter behalten schwarzen Hintergrund

## 26.06.09

- **b26** – Security: CBH/CBF-Lesepfad: OOB-Reads in Annotations-Decodern beheben
- **b2** – Refactor: SCI/SCV-Decoder: Bounds-Guards entdoppeln + totes Feld entfernen
- **b1** – Security: SCI/SCV-Decoder: ungeprueften Data-Section-Offset gegen OOB-Read absichern

## 26.05.31

- **b25** – Security: SCI-Decoder: Varianten-Rekursion gegen Stack-Overflow begrenzen
- **b24** – Security: SI3/4/5- und CBF-Decoder: Varianten-Rekursion begrenzen
- **b23** – Security: CBH-Decoder: Varianten-Rekursion gegen Stack-Overflow begrenzen
- **b22** – Security: PGN-Reader: OOB-Read bei signed-char-Indizierung beheben
- **b21** – Security: SI3/4/5-Index: HomePawn-count gegen Stack-Overflow klemmen
- **b20** – Security: Browser-Fallback gegen Shell-Quoting-Ausbruch haerten
- **b19** – Security: Engine-Downloads per SHA-256 verifizieren
