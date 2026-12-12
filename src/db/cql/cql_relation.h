// ======================================================================
// Author : $Author$
// Version: $Revision: 719 $
// Date   : $Date: 2013-04-19 16:40:59 +0000 (Fri, 19 Apr 2013) $
// Url    : $URL$
// ======================================================================

// ======================================================================
//    _/|            __
//   // o\         /    )           ,        /    /
//   || ._)    ----\---------__----------__-/----/__-
//   //__\          \      /   '  /    /   /    /   )
//   )___(     _(____/____(___ __/____(___/____(___/_
// ======================================================================

// ======================================================================
// Copyright: (C) 2013 Gregor Cramer
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#ifndef _cql_relation_included
#define _cql_relation_included

#include "cql_designator.h"
#include "cql_common.h"

#include "db_board.h"

#include "m_vector.h"

namespace cql {

class Position;

// ":relation" (seit 26.12.12-b13 neu): eine Liste mit Relation trifft eine
// Stellung P2, wenn es eine fruehere Stellung P1 gibt, an der die Liste
// selbst traf, und P1/P2 der Relation genuegen (Hilfe: "matches a position
// P1 if and only if at some later point ... there is a position P2"). Fuer
// die Partiesuche ist das gleichwertig; gemeldet wird hier an P2.
class Relation
{
public:

	typedef error::Type Error;
	typedef db::Board Board;

	Relation();

	// P2-Pruefung gegen alle gemerkten P1
	bool match(Board const& board);
	// Stellung als P1 merken
	void add(Board const& board);

	char const* parse(char const* s, Error& error);

	// erlaubte Felder fuer :pattern (Felder der Designatoren der Liste)
	void setPattern(uint64_t squares);

	// call before starting new game
	void reset();

private:

	enum SideToMove { Ignore, Same, Change };

	struct Snapshot
	{
		uint64_t				pieces[2][6];	// Koenig .. Bauer
		db::color::ID		sideToMove;
	};

	typedef mstl::vector<Snapshot> Snapshots;

	static void snapshot(Board const& board, Snapshot& snap);
	bool compare(Snapshot const& p1, Snapshot const& p2) const;

	char const* parseChangeSideToMove(char const* s, Error& error);
	char const* parseFlip(char const* s, Error& error);
	char const* parseIgnoreSideToMove(char const* s, Error& error);
	char const* parseMissingPieceCount(char const* s, Error& error);
	char const* parseNewPieceCount(char const* s, Error& error);
	char const* parseOriginalDifferentCount(char const* s, Error& error);
	char const* parseOriginalSameCount(char const* s, Error& error);
	char const* parsePattern(char const* s, Error& error);
	char const* parseSameSideToMove(char const* s, Error& error);
	char const* parseShift(char const* s, Error& error);
	char const* parseVariations(char const* s, Error& error);
	char const* parseVariationsOnly(char const* s, Error& error);

	SideToMove	m_sideToMove;
	bool			m_variationsOnly;
	bool			m_usePattern;
	bool			m_shift;
	bool			m_flip;
	bool			m_hasMissingDesignator;
	bool			m_hasNewDesignator;
	bool			m_hasMissing;
	bool			m_hasNew;
	uint64_t		m_pattern;
	Designator	m_missingDesignator;
	Designator	m_newDesignator;
	unsigned		m_minMissing, m_maxMissing;
	unsigned		m_minNew, m_maxNew;
	unsigned		m_minDifferent, m_maxDifferent;
	unsigned		m_minSame, m_maxSame;
	Snapshots	m_snapshots;
};

} // namespace cql


#endif // _cql_relation_included

// vi:set ts=3 sw=3:
