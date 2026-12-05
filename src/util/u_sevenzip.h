// ======================================================================
// util::sevenzip -- 7z-Archive lesen und schreiben, fuer SC7.
//
// SC7 ist das Archivformat von Scidc2go (docs/sc7.md dort): ein
// gewoehnliches 7z-Archiv mit den unveraenderten Dateien genau einer
// Datenbank. Gelesen wird ueber das LZMA SDK (src/util/lzma); einen
// 7z-Schreiber hat das C-SDK nicht, den Container schreibt create() selbst.
//
// Die Regeln fuer Leser aus der Formatbeschreibung stehen hier, nicht in
// der Oberflaeche:
//
//   * Ordnerpfade zaehlen nicht, nur der Dateiname. Ein Name, der danach
//     leer, "." oder ".." ist, faellt weg -- nichts fuehrt aus dem
//     Zielordner heraus.
//   * Kommt ein Name mehrfach vor, gilt der erste.
//   * findDatabase() erkennt das Format an der ersten Hauptdatei in der
//     Reihenfolge si5, si4, si3, sci, pgn; alle Pflichtdateien muessen
//     denselben Basisnamen tragen.
//
// Fehler kommen als Text zurueck, nicht als Ausnahme: ein kaputtes
// Archiv ist kein Programmfehler, und M_THROW druckte einen Backtrace.
// ======================================================================

// ======================================================================
// Copyright: (C) 2026 Mirik
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#ifndef u_sevenzip_included
#define u_sevenzip_included

#include "m_string.h"
#include "m_vector.h"

#include <stdint.h>

namespace util {
namespace sevenzip {

typedef mstl::vector<mstl::string> StringList;

struct Entry
{
	mstl::string	name;		///< Basisname in UTF-8, ohne Ordner
	uint64_t			size;
	unsigned			index;	///< Index im Archiv
};

typedef mstl::vector<Entry> Entries;

/// Liest das Inhaltsverzeichnis. Verzeichnisse, unbrauchbare Namen und
/// jedes weitere Vorkommen eines Namens fallen weg.
bool list(mstl::string const& archive, Entries& result, mstl::string& error);

/// Entpackt die Eintraege mit den genannten Basisnamen nach dir.
/// Jede Datei wird erst unter einem Zwischennamen geschrieben und dann
/// umbenannt; scheitert etwas, bleibt keine halbe Datei zurueck.
bool extract(	mstl::string const& archive,
					mstl::string const& dir,
					StringList const& names,
					mstl::string& error);

/// Schreibt ein neues Archiv: jede Datei unter ihrem Basisnamen auf
/// oberster Ebene, je ein eigener LZMA2-Block, Kopf unkomprimiert.
/// Das Archiv entsteht unter einem Zwischennamen und ersetzt erst am Ende
/// eine vorhandene Datei.
bool create(mstl::string const& archive, StringList const& files, mstl::string& error);

/// SC7: sucht die Datenbank im Inhaltsverzeichnis. Liefert die Hauptdatei
/// und alle Pflichtdateien (Hauptdatei zuerst); false, wenn es keine
/// Hauptdatei gibt oder eine Pflichtdatei fehlt (dann steht in error,
/// welche).
bool findDatabase(Entries const& entries, StringList& files, mstl::string& error);

} // namespace sevenzip
} // namespace util

#endif // u_sevenzip_included

// vi:set ts=3 sw=3:
