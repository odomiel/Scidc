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

#include "cql_relation.h"
#include "cql_position.h"
#include "cql_transform.h"

#include "db_board.h"

#include "db_board_base.h"

#include "u_base.h"

#include "m_string.h"
#include "m_algorithm.h"

#include <cctype>

using namespace cql;
using namespace cql::error;


namespace {

typedef char const* (Relation::*RelMeth)(char const* s, error::Type& error);

struct RelPair
{
	RelPair(char const* s, RelMeth f) :keyword(s), func(f) {}

	bool operator<(mstl::string const& s) const { return keyword < s; }

	mstl::string	keyword;
	RelMeth			func;
};

} // namespace


namespace mstl {

static inline
bool
operator<(mstl::string const& lhs, RelPair const& rhs)
{
	return lhs < rhs.keyword;
}

} // namespace mstl


static char const*
skipSpaces(char const* s)
{
	while (isspace(*s))
		++s;

	if (*s == ';')
	{
		// skip comment
		while (*s != '\n' && *s != '\0')
			++s;

		while (isspace(*s))
			++s;
	}

	return s;
}


static unsigned
lengthOfKeyword(char const* s)
{
	char const* t = s;

	while (::isalpha(*t))
		++t;

	return t - s;
}


Relation::Relation()
	:m_sideToMove(Same)
	,m_variationsOnly(false)
	,m_usePattern(false)
	,m_shift(false)
	,m_flip(false)
	,m_hasMissingDesignator(false)
	,m_hasNewDesignator(false)
	,m_hasMissing(false)
	,m_hasNew(false)
	,m_pattern(~uint64_t(0))
	,m_minMissing(0), m_maxMissing(0)
	,m_minNew(0), m_maxNew(0)
	,m_minDifferent(0), m_maxDifferent(unsigned(-1))
	,m_minSame(0), m_maxSame(unsigned(-1))
{
}


char const*
Relation::parseChangeSideToMove(char const* s, Error& error)
{
	m_sideToMove = Change;
	return s;
}


char const*
Relation::parseFlip(char const* s, Error& error)
{
	m_flip = true;
	return s;
}


char const*
Relation::parseIgnoreSideToMove(char const* s, Error& error)
{
	m_sideToMove = Ignore;
	return s;
}


// Designator (optional) und Bereich wie bei :piececount; hoechstens einmal
static char const*
parseCount(	char const* s,
				error::Type& error,
				bool& seen,
				bool& hasDesignator,
				Designator& designator,
				unsigned& min,
				unsigned& max)
{
	if (seen)
	{
		error = Invalid_Relation_Keyword;	// "at most one ... specifier" (Hilfe)
		return s;
	}

	seen = true;

	if (!::isdigit(*s) && *s != '<' && *s != '>' && *s != '=')
	{
		s = designator.parse(s, error);

		if (error != No_Error)
			return s;

		hasDesignator = true;
		s = ::skipSpaces(s);
	}

	return Position::parseUnsignedRange(s, error, min, max);
}


char const*
Relation::parseMissingPieceCount(char const* s, Error& error)
{
	return ::parseCount(s, error, m_hasMissing, m_hasMissingDesignator, m_missingDesignator,
							  m_minMissing, m_maxMissing);
}


char const*
Relation::parseNewPieceCount(char const* s, Error& error)
{
	return ::parseCount(s, error, m_hasNew, m_hasNewDesignator, m_newDesignator, m_minNew, m_maxNew);
}


char const*
Relation::parseOriginalDifferentCount(char const* s, Error& error)
{
	return Position::parseUnsignedRange(s, error, m_minDifferent, m_maxDifferent);
}


char const*
Relation::parseOriginalSameCount(char const* s, Error& error)
{
	return Position::parseUnsignedRange(s, error, m_minSame, m_maxSame);
}


char const*
Relation::parsePattern(char const* s, Error& error)
{
	m_usePattern = true;
	return s;
}


char const*
Relation::parseSameSideToMove(char const* s, Error& error)
{
	m_sideToMove = Same;
	return s;
}


char const*
Relation::parseShift(char const* s, Error& error)
{
	m_shift = true;
	return s;
}


char const*
Relation::parseVariations(char const* s, Error& error)
{
	m_variationsOnly = false;
	return s;
}


char const*
Relation::parseVariationsOnly(char const* s, Error& error)
{
	// gesucht wird nur in der Hauptvariante: P2 findet sich dann nie
	m_variationsOnly = true;
	return s;
}


void
Relation::setPattern(uint64_t squares)
{
	if (m_usePattern)
		m_pattern = squares;
}


void
Relation::reset()
{
	m_snapshots.clear();
}


void
Relation::snapshot(Board const& board, Snapshot& snap)
{
	for (int c = 0; c < 2; ++c)
	{
		db::color::ID color = db::color::ID(c);

		snap.pieces[c][0] = board.kings(color);
		snap.pieces[c][1] = board.queens(color);
		snap.pieces[c][2] = board.rooks(color);
		snap.pieces[c][3] = board.bishops(color);
		snap.pieces[c][4] = board.knights(color);
		snap.pieces[c][5] = board.pawns(color);
	}

	snap.sideToMove = board.sideToMove();
}


static uint64_t
designatorSet(Designator const& d, int color, int type)
{
	db::color::ID c = db::color::ID(color);

	switch (type)
	{
		case 0: return d.kings(c);
		case 1: return d.queens(c);
		case 2: return d.rooks(c);
		case 3: return d.bishops(c);
		case 4: return d.knights(c);
	}

	return d.pawns(c);
}


// Fehlende Figuren (in P1, Feld in P2 leer) bzw. neue (umgekehrt). Mit
// Designator zaehlen nur die passenden; die uebrigen sind nicht erlaubt
// (Hilfebeispiel ":missingpiececount A 1 unlimited": "two positions are the
// same except that the later one is missing one or more white pieces").
static bool
countChanged(	uint64_t const (&from)[2][6],
					uint64_t squares,
					bool hasDesignator,
					Designator const& designator,
					unsigned min,
					unsigned max)
{
	unsigned counted = 0, others = 0;

	for (int c = 0; c < 2; ++c)
	{
		for (int t = 0; t < 6; ++t)
		{
			uint64_t set = from[c][t] & squares;

			if (hasDesignator)
			{
				uint64_t wanted = ::designatorSet(designator, c, t);
				counted += db::board::count(set & wanted);
				others += db::board::count(set & ~wanted);
			}
			else
			{
				counted += db::board::count(set);
			}
		}
	}

	return others == 0 && mstl::is_between(counted, min, max);
}


bool
Relation::compare(Snapshot const& p1, Snapshot const& p2) const
{
	uint64_t occ1 = 0, occ2 = 0;

	for (int c = 0; c < 2; ++c)
	{
		for (int t = 0; t < 6; ++t)
		{
			occ1 |= p1.pieces[c][t];
			occ2 |= p2.pieces[c][t];
		}
	}

	uint64_t both = occ1 & occ2 & m_pattern;
	unsigned same = 0;

	for (int c = 0; c < 2; ++c)
	{
		for (int t = 0; t < 6; ++t)
		{
			// auf einem in beiden besetzten Feld darf keine andere Figur stehen
			if (p1.pieces[c][t] & both & ~p2.pieces[c][t])
				return false;

			same += db::board::count(p1.pieces[c][t] & p2.pieces[c][t] & m_pattern);
		}
	}

	uint64_t missing = occ1 & ~occ2 & m_pattern;
	uint64_t added = occ2 & ~occ1 & m_pattern;

	if (!::countChanged(p1.pieces, missing, m_hasMissingDesignator, m_missingDesignator,
							  m_minMissing, m_maxMissing))
	{
		return false;
	}

	if (!::countChanged(p2.pieces, added, m_hasNewDesignator, m_newDesignator, m_minNew, m_maxNew))
		return false;

	unsigned different = db::board::count(missing | added);

	return	mstl::is_between(different, m_minDifferent, m_maxDifferent)
			&& mstl::is_between(same, m_minSame, m_maxSame);
}


bool
Relation::match(Board const& board)
{
	if (m_variationsOnly || m_snapshots.empty())
		return false;

	Snapshot current;
	snapshot(board, current);

	// P2 darf verschoben bzw. gespiegelt werden (Hilfe), aber keine Figur
	// verlieren
	transform::List transforms;
	unsigned keywords = (m_shift ? unsigned(transformation::Shift_Both) : 0u)
							| (m_flip ? unsigned(transformation::Flip) : 0u);

	if (keywords)
		transform::enumerate(keywords, transforms);

	mstl::vector<Snapshot> variants;
	variants.push_back(current);

	for (unsigned i = 0; i < transforms.size(); ++i)
	{
		Snapshot v = current;
		bool lost = false;

		for (int c = 0; c < 2 && !lost; ++c)
		{
			for (int t = 0; t < 6 && !lost; ++t)
			{
				v.pieces[c][t] = transforms[i].squares(current.pieces[c][t]);
				lost = db::board::count(v.pieces[c][t]) != db::board::count(current.pieces[c][t]);
			}
		}

		if (!lost)
			variants.push_back(v);
	}

	for (unsigned i = 0; i < m_snapshots.size(); ++i)
	{
		Snapshot const& p1 = m_snapshots[i];

		switch (m_sideToMove)
		{
			case Ignore:	break;
			case Same:		if (p1.sideToMove != current.sideToMove) continue; break;
			case Change:	if (p1.sideToMove == current.sideToMove) continue; break;
		}

		for (unsigned k = 0; k < variants.size(); ++k)
		{
			if (compare(p1, variants[k]))
				return true;
		}
	}

	return false;
}


void
Relation::add(Board const& board)
{
	Snapshot snap;
	snapshot(board, snap);
	m_snapshots.push_back(snap);
}


char const*
Relation::parse(char const* s, Error& error)
{
	typedef RelPair Pair;

	static Pair const Trampolin[] =
	{
		Pair("changesidetomove",			&Relation::parseChangeSideToMove),
		Pair("flip",							&Relation::parseFlip),
		Pair("ignoresidetomove",			&Relation::parseIgnoreSideToMove),
		Pair("missingpiececount",			&Relation::parseMissingPieceCount),
		Pair("newpiececount",				&Relation::parseNewPieceCount),
		Pair("originaldifferentcount",	&Relation::parseOriginalDifferentCount),
		Pair("originalsamecount",			&Relation::parseOriginalSameCount),
		Pair("pattern",						&Relation::parsePattern),
		Pair("samesidetomove",				&Relation::parseSameSideToMove),
		Pair("shift",							&Relation::parseShift),
		Pair("variations",					&Relation::parseVariations),
		Pair("variationsonly",				&Relation::parseVariationsOnly),
	};

	// "( :key args :key args ... )" -- bis 26.12.12-b12 las der Leser das
	// Schluesselwort ohne den Doppelpunkt und fand nie eines
	error = No_Error;
	s = ::skipSpaces(s);

	if (*s != '(')
	{
		error = Relation_List_Expected;
		return s;
	}

	s = ::skipSpaces(s + 1);

	while (*s != ')')
	{
		if (*s != ':')
		{
			error = Invalid_Relation_Keyword;
			return s;
		}

		mstl::string key(s + 1, ::lengthOfKeyword(s + 1));
		Pair const* p = mstl::binary_search(Trampolin, Trampolin + U_NUMBER_OF(Trampolin), key);

		if (p == Trampolin + U_NUMBER_OF(Trampolin))
		{
			error = Invalid_Relation_Keyword;
			return s;
		}

		s = (this->*p->func)(::skipSpaces(s + key.size() + 1), error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);
	}

	return s + 1;
}


// vi:set ts=3 sw=3:
