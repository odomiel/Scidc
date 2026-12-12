// ======================================================================
// Author : Mirik
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

// :pawncount -- Bauernstrukturen zaehlen (seit 26.12.12-b4).
//
// Massgeblich ist die deutsche Hilfe (tcl/help/de/CQL-Position-List.txt);
// die englische ist dort halb uebersetzt und vertauscht "line" und "file".
// "Linie" ist eine Linie (a-h), "Reihe" eine Reihe (1-8).
//
// Die Attribute wirken als Filter in ihrer Reihenfolge: jedes behaelt aus
// der verbliebenen Menge die Bauern mit seiner Eigenschaft, und
// Struktureigenschaften (Doppelbauer, isoliert, ...) werden gegen die
// verbliebene Menge gerechnet -- so verlangt es das Beispiel
// "single-behind" gegen "behind-single". Gegnerische Bauern zaehlen immer
// vollstaendig. Eine Zaehlweise (islands, files, ...) steht am Ende.
//
// Das Modul rechnet nur auf Bitbrettern (a1 = 0, h8 = 63), damit Lage 2 es
// ohne Partie pruefen kann.

#ifndef _cql_pawn_count_included
#define _cql_pawn_count_included

#include "cql_common.h"

#include "m_vector.h"

namespace cql {
namespace pawns {

enum Attribute
{
	Single, Double, Triple, Uno, Duo, Trio, Quart,
	Connected, Integrated, Isolated, HalfIsolated,
	Defended, Defender, Chained,
	Passed, Candidate, Blocked, Unblocked, Stoppable, Unstoppable, Stopped,
	Behind, Backward, Advanced, Consecutive, Inside, Symmetrical, Mirrored,
	Forefront, Rear,
};

enum Counting { CountPawns, Islands, Compounds, Files, Ranks, BothSides, OneSide };

struct Step
{
	Attribute	attr;
	bool			negate;
	bool			exact;	// "!" hinter dem Namen
	unsigned		n;			// Argument in Klammern, 0 = keines
};

class Spec
{
public:

	Spec();

	// Liest "attr-attr-...", endet am ersten Trenner. Ohne Attribut (nur
	// Zaehlweise oder gar nichts) zaehlt die Spezifikation alle Bauern.
	char const* parse(char const* s, error::Type& error);

	// own: Bauern der Farbe color, die der Designator auswaehlt; opp: alle
	// Bauern des Gegners; oppKing: Feld des gegnerischen Koenigs oder -1.
	unsigned count(	uint64_t own,
							uint64_t opp,
							db::color::ID color,
							int oppKing,
							bool oppToMove) const;

	// Ein einzelner Filterschritt, fuer Lage 2 offen.
	static uint64_t filter(	Step const& step,
									uint64_t own,
									uint64_t opp,
									db::color::ID color,
									int oppKing,
									bool oppToMove);

private:

	typedef mstl::vector<Step> Steps;

	Steps		m_steps;
	Counting	m_counting;
	bool		m_countExact;
	unsigned	m_countN;
};

} // namespace pawns
} // namespace cql

#endif // _cql_pawn_count_included

// vi:set ts=3 sw=3:
