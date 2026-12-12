// ======================================================================
// Author : Mirik
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#include "cql_pawn_count.h"

#include "m_string.h"

#include <cctype>
#include <cstring>
#include <cstdlib>

using namespace cql;
using namespace cql::pawns;
using namespace cql::error;


namespace {

uint64_t const FileA = 0x0101010101010101ull;

inline uint64_t bit(int sq)			{ return uint64_t(1) << sq; }
inline uint64_t fileMask(int f)		{ return FileA << f; }
inline uint64_t rankMask(int r)		{ return uint64_t(0xff) << (8*r); }
inline int fileOf(int sq)				{ return sq & 7; }
inline int rankOf(int sq)				{ return sq >> 3; }
inline unsigned popcount(uint64_t b)	{ return __builtin_popcountll(b); }
inline int lsb(uint64_t b)				{ return __builtin_ctzll(b); }
inline int msb(uint64_t b)				{ return 63 - __builtin_clzll(b); }

inline uint64_t
adjacentFiles(int f)
{
	return (f > 0 ? fileMask(f - 1) : 0) | (f < 7 ? fileMask(f + 1) : 0);
}

// Reihen vor dem Bauern, aus Sicht seiner Farbe
inline uint64_t
ahead(int sq, db::color::ID color)
{
	int r = rankOf(sq);

	if (color == db::color::White)
		return r < 7 ? ~uint64_t(0) << (8*(r + 1)) : 0;

	return (uint64_t(1) << (8*r)) - 1;
}

// Feld vor dem Bauern, -1 am Rand
inline int
front(int sq, db::color::ID color)
{
	int t = color == db::color::White ? sq + 8 : sq - 8;
	return (t < 0 || t > 63) ? -1 : t;
}

// Felder schraeg vor (dir = +1) bzw. schraeg hinter (dir = -1) dem Bauern
inline uint64_t
diagonals(int sq, db::color::ID color, int dir)
{
	int r = rankOf(sq) + (color == db::color::White ? dir : -dir);
	int f = fileOf(sq);

	if (r < 0 || r > 7)
		return 0;

	uint64_t b = 0;

	if (f > 0) b |= bit(8*r + f - 1);
	if (f < 7) b |= bit(8*r + f + 1);

	return b;
}

// Verbundene Komponente von sq in set; next liefert die Nachbarfelder
template <class Next>
uint64_t
component(int sq, uint64_t set, Next next)
{
	uint64_t done = bit(sq);
	uint64_t todo = bit(sq);

	while (todo)
	{
		int s = lsb(todo);
		todo &= todo - 1;

		uint64_t n = next(s) & set & ~done;
		done |= n;
		todo |= n;
	}

	return done;
}

inline bool
sizeOk(unsigned size, unsigned n, bool exact)
{
	return exact ? size == n : size >= n;
}


struct Name
{
	char const*	name;
	int			attr;		// Attribute, oder 100 + Counting
	bool			exact;	// "!" erlaubt
	unsigned		minN;		// 0: keine Klammer erlaubt
	unsigned		maxN;
	bool			needN;	// "!" nur zusammen mit "(n)"
};

int const CountBase = 100;

Name const Names[] =
{
	{ "advanced",		Advanced,		false, 0, 0, false },
	{ "backward",		Backward,		false, 0, 0, false },
	{ "behind",			Behind,			true,  0, 0, false },
	{ "blocked",		Blocked,			true,  0, 0, false },
	{ "bothsides",		CountBase + BothSides, false, 0, 0, false },
	{ "candidate",		Candidate,		true,  0, 0, false },
	{ "chained",		Chained,			true,  2, 8, true  },
	{ "compounds",		CountBase + Compounds, true, 1, 6, true },
	{ "connected",		Connected,		false, 0, 0, false },
	{ "consecutive",	Consecutive,	true,  2, 6, true  },
	{ "defended",		Defended,		false, 0, 0, false },
	{ "defender",		Defender,		false, 0, 0, false },
	{ "double",			Double,			true,  0, 0, false },
	{ "duo",				Duo,				true,  0, 0, false },
	{ "files",			CountBase + Files, true, 1, 8, true },
	{ "forefront",		Forefront,		false, 0, 0, false },
	{ "halfisolated",	HalfIsolated,	false, 0, 0, false },
	{ "inside",			Inside,			false, 0, 0, false },
	{ "integrated",	Integrated,		false, 0, 0, false },
	{ "islands",		CountBase + Islands, true, 1, 8, true },
	{ "isolated",		Isolated,		false, 0, 0, false },
	{ "mirrored",		Mirrored,		false, 0, 0, false },
	{ "oneside",		CountBase + OneSide, false, 0, 0, false },
	{ "passed",			Passed,			false, 0, 0, false },
	{ "quart",			Quart,			true,  4, 8, false },
	{ "ranks",			CountBase + Ranks, true, 1, 6, true },
	{ "rear",			Rear,				false, 0, 0, false },
	{ "single",			Single,			true,  0, 0, false },
	{ "stoppable",		Stoppable,		false, 0, 0, false },
	{ "stopped",		Stopped,			false, 0, 0, false },
	{ "symmetrical",	Symmetrical,	false, 0, 0, false },
	{ "triple",			Triple,			true,  3, 6, false },
	{ "trio",			Trio,				true,  0, 0, false },
	{ "unblocked",		Unblocked,		false, 0, 0, false },
	{ "uno",				Uno,				true,  0, 0, false },
	{ "unstoppable",	Unstoppable,	false, 0, 0, false },
};

Name const*
lookup(mstl::string const& s)
{
	for (unsigned i = 0; i < sizeof(Names)/sizeof(Names[0]); ++i)
	{
		if (s == Names[i].name)
			return &Names[i];
	}

	return 0;
}

} // namespace


Spec::Spec()
	:m_counting(CountPawns)
	,m_countExact(false)
	,m_countN(1)
{
}


char const*
Spec::parse(char const* s, error::Type& error)
{
	for (;;)
	{
		char const* start = s;
		bool negate = false;

		if (*s == '!')
		{
			negate = true;
			++s;
		}

		char const* t = s;

		while (::islower(*t))
			++t;

		Name const* name = lookup(mstl::string(s, t));

		if (!name)
		{
			error = Invalid_Pawn_Attribute;
			return start;
		}

		bool exact = false;
		unsigned n = 0;

		if (*t == '!')
		{
			if (!name->exact)
			{
				error = Invalid_Pawn_Attribute;
				return start;
			}

			exact = true;
			++t;
		}

		if (*t == '(')
		{
			if (name->minN == 0 || !::isdigit(t[1]))
			{
				error = Invalid_Pawn_Attribute;
				return start;
			}

			char* e;
			n = ::strtoul(t + 1, &e, 10);

			if (*e != ')')
			{
				error = Right_Parenthesis_Expected;
				return e;
			}

			if (n < name->minN || name->maxN < n)
			{
				error = Integer_Out_Of_Range;
				return t + 1;
			}

			t = e + 1;
		}
		else if (exact && name->needN)
		{
			error = Invalid_Pawn_Attribute;	// z.B. "chained!" ohne Anzahl
			return start;
		}

		if (name->attr >= CountBase)
		{
			// Zaehlweisen stehen am Ende und lassen sich nicht verneinen
			if (negate || (*t == '-' && ::islower(t[1])) || (*t == '-' && t[1] == '!'))
			{
				error = Invalid_Pawn_Attribute;
				return start;
			}

			m_counting = Counting(name->attr - CountBase);
			m_countExact = exact;
			m_countN = n ? n : 1;
			return t;
		}

		Step step;
		step.attr = Attribute(name->attr);
		step.negate = negate;
		step.exact = exact;
		step.n = n;
		m_steps.push_back(step);

		if (*t != '-' || !(::islower(t[1]) || t[1] == '!'))
			return t;

		s = t + 1;
	}
}


uint64_t
Spec::filter(	Step const& step,
					uint64_t own,
					uint64_t opp,
					db::color::ID color,
					int oppKing,
					bool oppToMove)
{
	bool const white = color == db::color::White;
	uint64_t keep = 0;

	for (uint64_t rest = own; rest; rest &= rest - 1)
	{
		int const sq = lsb(rest);
		int const f = fileOf(sq);
		int const r = rankOf(sq);
		uint64_t const file = own & fileMask(f);
		uint64_t const rank = own & rankMask(r);
		uint64_t const oppFile = opp & fileMask(f);
		uint64_t const adj = own & adjacentFiles(f);
		uint64_t const before = ahead(sq, color);
		bool hit = false;

		switch (step.attr)
		{
			case Single:
				hit = !step.exact || popcount(file) == 1;
				break;

			case Double:
				hit = step.exact ? popcount(file) == 2 : popcount(file) >= 2;
				break;

			case Triple:
				hit = sizeOk(popcount(file), step.n ? step.n : 3, step.exact);
				break;

			case Uno:
				hit = !step.exact || popcount(rank) == 1;
				break;

			case Duo:
				hit = step.exact ? popcount(rank) == 2 : popcount(rank) >= 2;
				break;

			case Trio:
				hit = step.exact ? popcount(rank) == 3 : popcount(rank) >= 3;
				break;

			case Quart:
				if (step.n)
				{
					// verbundene Bauern auf einer Reihe
					uint64_t c = component(sq, rank, [](int s) {
						return (fileOf(s) > 0 ? bit(s - 1) : 0) | (fileOf(s) < 7 ? bit(s + 1) : 0);
					});
					hit = sizeOk(popcount(c), step.n, step.exact);
				}
				else
				{
					hit = step.exact ? popcount(rank) == 4 : popcount(rank) >= 4;
				}
				break;

			case Connected:
				hit = adj != 0;
				break;

			case Integrated:
				hit =		(f == 0 || (own & fileMask(f - 1)))
						&& (f == 7 || (own & fileMask(f + 1)));
				break;

			case Isolated:
				hit = adj == 0;
				break;

			case HalfIsolated:
				hit =		f > 0 && f < 7
						&& (bool(own & fileMask(f - 1)) != bool(own & fileMask(f + 1)));
				break;

			case Defended:
				hit = (own & diagonals(sq, color, -1)) != 0;
				break;

			case Defender:
				hit = (own & diagonals(sq, color, +1)) != 0;
				break;

			case Chained:
				if (step.n)
				{
					uint64_t c = component(sq, own, [color](int s) {
						return diagonals(s, color, -1) | diagonals(s, color, +1);
					});
					hit = popcount(c) >= 2 && sizeOk(popcount(c), step.n, step.exact);
				}
				else
				{
					hit = (own & (diagonals(sq, color, -1) | diagonals(sq, color, +1))) != 0;
				}
				break;

			case Passed:
				hit = (opp & (fileMask(f) | adjacentFiles(f)) & before) == 0;
				break;

			case Candidate:
				if ((oppFile & before) == 0)
				{
					uint64_t side = adjacentFiles(f);
					unsigned helpers = popcount(own & side & ~before);
					unsigned sentries = popcount(opp & side & before);
					hit = helpers >= sentries;

					// candidate! = Kandidat, aber noch kein Freibauer
					if (hit && step.exact)
						hit = sentries > 0;
				}
				break;

			case Blocked:
				if (step.exact)
				{
					int t = front(sq, color);
					hit = t >= 0 && (opp & bit(t));
				}
				else
				{
					hit = (oppFile & before) != 0;
				}
				break;

			case Unblocked:
				hit = (oppFile & before) == 0;
				break;

			case Stoppable:
				hit = (opp & adjacentFiles(f) & before) != 0;
				break;

			case Unstoppable:
				hit = (opp & adjacentFiles(f) & before) == 0;
				break;

			case Stopped:
			{
				int t = front(sq, color);
				hit = t >= 0 && (opp & diagonals(t, color, +1));
				break;
			}

			case Behind:
				// hinter dem hintersten gegnerischen Bauern der Linie: aus
				// Sicht des Gegners liegt der Bauer hinter all seinen Bauern
				if (oppFile)
				{
					int last = white ? rankOf(msb(oppFile)) : rankOf(lsb(oppFile));
					hit = white ? r > last : r < last;

					if (hit && step.exact)
						hit = white ? r == last + 1 : r == last - 1;
				}
				break;

			case Backward:
				hit = adj != 0 && (adj & ~before) == 0;
				break;

			case Advanced:
				hit = white ? r >= 4 : r <= 3;
				break;

			case Consecutive:
			{
				uint64_t c = component(sq, file, [](int s) {
					return (s >= 8 ? bit(s - 8) : 0) | (s < 56 ? bit(s + 8) : 0);
				});
				unsigned size = popcount(c);
				hit = step.n ? sizeOk(size, step.n, step.exact) : size >= 2;
				break;
			}

			case Inside:
				if (oppKing >= 0)
				{
					int promo = white ? 7 : 0;
					int dPawn = white ? 7 - r : r;

					if (dPawn == 6)
						dPawn = 5;	// Doppelschritt

					int df = ::abs(fileOf(oppKing) - f);
					int dr = ::abs(rankOf(oppKing) - promo);
					int dKing = df > dr ? df : dr;

					hit = dKing - (oppToMove ? 1 : 0) <= dPawn;
				}
				break;

			case Symmetrical:
				hit = popcount(oppFile) == popcount(file);
				break;

			case Mirrored:
				// __builtin_bswap64 spiegelt die Reihen (1 <-> 8)
				hit = oppFile && oppFile == __builtin_bswap64(file);
				break;

			case Forefront:
				hit = sq == (white ? msb(file) : lsb(file));
				break;

			case Rear:
				hit = sq == (white ? lsb(file) : msb(file));
				break;
		}

		if (hit)
			keep |= bit(sq);
	}

	return step.negate ? own & ~keep : keep;
}


unsigned
Spec::count(uint64_t own, uint64_t opp, db::color::ID color, int oppKing, bool oppToMove) const
{
	for (Steps::const_iterator i = m_steps.begin(); i != m_steps.end(); ++i)
		own = filter(*i, own, opp, color, oppKing, oppToMove);

	unsigned n = 0;

	switch (m_counting)
	{
		case CountPawns:
			return popcount(own);

		case Islands:
		case Compounds:
		{
			// Gruppen benachbarter Linien (islands) bzw. Reihen (compounds)
			unsigned size = 0;

			for (int i = 0; i <= 8; ++i)
			{
				uint64_t line = i == 8 ? 0 : own & (m_counting == Islands ? fileMask(i) : rankMask(i));

				if (line)
				{
					size += popcount(line);
				}
				else if (size)
				{
					if (sizeOk(size, m_countN, m_countExact))
						++n;
					size = 0;
				}
			}
			return n;
		}

		case Files:
		case Ranks:
			for (int i = 0; i < 8; ++i)
			{
				unsigned size = popcount(own & (m_counting == Files ? fileMask(i) : rankMask(i)));

				if (size && sizeOk(size, m_countN, m_countExact))
					++n;
			}
			return n;

		case BothSides:
		{
			uint64_t queenside = fileMask(0) | fileMask(1) | fileMask(2) | fileMask(3);
			unsigned q = popcount(own & queenside);
			unsigned k = popcount(own & ~queenside);
			return q < k ? q : k;
		}

		case OneSide:
		{
			uint64_t queenside = fileMask(0) | fileMask(1) | fileMask(2) | fileMask(3);

			if ((own & queenside) && (own & ~queenside))
				return 0;

			return popcount(own);
		}
	}

	return n;
}

// vi:set ts=3 sw=3:
