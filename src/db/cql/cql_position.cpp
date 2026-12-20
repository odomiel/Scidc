// ======================================================================
// Author : $Author$
// Version: $Revision: 976 $
// Date   : $Date: 2013-10-18 22:15:24 +0000 (Fri, 18 Oct 2013) $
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

#include "cql_position.h"
#include "cql_transform.h"
#include "cql_relation.h"
#include "cql_designator.h"
#include "cql_piece_type_designator.h"
#include "cql_match.h"
#include "cql_match_board.h"
#include "cql_match_move.h"
#include "cql_match_info.h"

#include "db_board.h"
#include "db_board_base.h"

#include "m_auto_ptr.h"
#include "m_string.h"
#include "m_algorithm.h"
#include "m_type_traits.h"

#include <cctype>
#include <cstdlib>
#include <stdio.h>

using namespace cql;
using namespace cql::error;
using namespace cql::transformation;
using namespace db;
using namespace db::color;


template <class Iterator>
inline
static void
deleteAll(Iterator first, Iterator last)
{
	for ( ; first != last; ++first)
		delete *first;
}


namespace {

typedef char const* (Position::*PosMeth)(Match& match, char const* s, error::Type& error);

struct PosPair
{
	PosPair(char const* s, PosMeth f) :keyword(s), func(f) {}

	bool operator<(mstl::string const& s) const { return keyword < s; }

	mstl::string	keyword;
	PosMeth			func;
};


struct Adaptor : public cql::board::Match
{
	Adaptor(cql::info::Match* match) :m_match(match) {}
	~Adaptor() { delete m_match; }

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
	{
		return m_match->match(info, variant, 0); // game number not required
	}

	cql::info::Match* m_match;
};


// ":gameisover": eine der Bedingungen genuegt (Hilfe: ":or" ueber Matt, Patt,
// verloren, drei Schach, kein Mattmaterial). Bis 26.12.16-b5 trug das
// Schluesselwort alle Zustaende in m_state ein, und State verlangt jeden davon
// -- dazu kam ":matingmaterial" mit vertauschter Bedeutung. Getroffen wurde
// nie etwas, und ein ":check" in derselben Liste erbte die Bedingungen.
struct GameIsOver : public cql::board::Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
	{
		return (board.checkState(variant) & Board::CannotMove)
			 || board.neitherPlayerHasMatingMaterial(variant);
	}
};

} // namespace


namespace mstl {

static inline
bool
operator<(mstl::string const& lhs, PosPair const& rhs)
{
	return lhs < rhs.keyword;
}

} // namespace mstl


// Unbenannter Namensraum: cql_match.cpp definiert eigene logical::And/Or mit
// anderem Aufbau. Bis 26.12.12 lagen beide im selben Namensraum (ODR-Verstoss);
// es fiel erst auf, als CQL tatsaechlich gebunden wurde.
namespace {
namespace logical {

struct Match : public cql::board::Match
{
	typedef mstl::vector<Position*> PositionList;
	typedef db::GameInfo GameInfo;
	typedef db::Board Board;
	typedef variant::Type Variant;

	~Match() { ::deleteAll(m_list.begin(), m_list.end()); }

	Position& pushBack()
	{
		// bis 26.12.12 "push_back()": ein Nullzeiger, sofort dereferenziert
		m_list.push_back(new Position);
		return *m_list.back();
	}

	void reset() override
	{
		for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
			(*i)->reset();
	}

	// bis 26.12.12 nicht weitergereicht: ":repetition" unter :and/:or zaehlte nicht
	void observe(GameInfo const& info, Board const& board, unsigned flags) override
	{
		for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
			(*i)->observe(info, board, flags);
	}

	bool usesSumRange() const
	{
		for (PositionList::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
		{
			if ((*i)->usesSumRange())
				return true;
		}

		return false;
	}

	// Seit 26.12.20-b3: Teillisten mit ":sumrange" hinter die uebrigen, damit
	// sie die Akkumulatoren ihrer Geschwister gefuellt sehen (nicht bei
	// :cond, dort traegt die Reihenfolge Bedeutung). Bei :and/:or aendert
	// das am Ergebnis nur, welche Listen der Kurzschluss auslaesst.
	void orderForSumRange()
	{
		PositionList front, back;

		for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
			((*i)->usesSumRange() ? back : front).push_back(*i);

		for (unsigned i = 0; i < back.size(); ++i)
			front.push_back(back[i]);

		m_list.swap(front);
	}

	PositionList m_list;
};


struct And : public Match
{
	bool match(	GameInfo const& info,
					Board const& board,
					Variant variant,
					unsigned flags) override
	{
		PositionList::iterator i = m_list.begin();
		PositionList::iterator e = m_list.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(info, board, variant, flags))
				return false;
		}

		return true;
	}

};


struct Or : public Match
{
	bool match(	GameInfo const& info,
					Board const& board,
					Variant variant,
					unsigned flags) override
	{
		PositionList::iterator i = m_list.begin();
		PositionList::iterator e = m_list.end();

		for ( ; i != e; ++i)
		{
			if ((*i)->match(info, board, variant, flags))
				return true;
		}

		return false;
	}

};

// ":xor" (seit 26.12.12-b12): genau eine der Listen trifft
struct Xor : public Match
{
	bool match(	GameInfo const& info,
					Board const& board,
					Variant variant,
					unsigned flags) override
	{
		unsigned hits = 0;

		// alle auswerten: Listen mit Gedaechtnis sollen jede Stellung sehen
		for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
		{
			if ((*i)->match(info, board, variant, flags))
				++hits;
		}

		return hits == 1;
	}
};


// ":cond" (seit 26.12.12-b12): Paare aus Bedingung und Ausdruck; der erste
// zutreffenden Bedingung folgt das Ergebnis ihres Ausdrucks. Eine
// ueberzaehlige letzte Liste ist der Ausdruck fuer "sonst".
struct Cond : public Match
{
	bool match(	GameInfo const& info,
					Board const& board,
					Variant variant,
					unsigned flags) override
	{
		unsigned n = m_list.size();

		for (unsigned i = 0; i + 1 < n; i += 2)
		{
			if (m_list[i]->match(info, board, variant, flags))
				return m_list[i + 1]->match(info, board, variant, flags);
		}

		if (n % 2)
			return m_list[n - 1]->match(info, board, variant, flags);

		return false;
	}
};

} // namespace logical
} // namespace


static bool
isDelim(char c)
{
	return isspace(c) || c == '\0' || c == '(' || c == ')' || c == ';';
}


// Erwartet "(position" an s und liefert die Stelle nach dem Wort. Klammer-
// regel seit 26.12.12: Position::parse beginnt nach dem Wort "position" und
// endet hinter der eigenen schliessenden Klammer. Bis dahin pruefte jede
// Stelle anders (und falsch: "t - s != 8" mit t hinter der Klammer), und
// Position::parse las ueber die eigene Klammer hinaus.
static char const*
openPosition(char const* s, cql::error::Type& error)
{
	if (*s != '(')
	{
		error = cql::error::Keyword_Position_Expected;
		return s;
	}

	char const* t = s + 1;

	while (isspace(*t))
		++t;

	if (::strncmp(t, "position", 8) != 0 || !isDelim(t[8]))
	{
		error = cql::error::Keyword_Position_Expected;
		return s;
	}

	return t + 8;
}


static char const*
skipToDelim(char const* s)
{
	while (!isDelim(*s))
		++s;

	return s;
}


static char const*
skipSpaces(char const* s)
{
	// Kommentare laufen bis zum Zeilenende; bis 26.12.12 wurde nur der erste
	// von mehreren aufeinanderfolgenden uebersprungen
	for (;;)
	{
		while (isspace(*s))
			++s;

		if (*s != ';')
			return s;

		while (*s != '\n' && *s != '\0')
			++s;
	}
}


static unsigned
lengthOfKeyword(char const* s)
{
	char const* t = s;

	// Ziffern gehoeren dazu ("ischess960"); bis 26.12.12 nur Buchstaben
	while (::isalnum(*t))
		++t;

	return t - s;
}


// ":fen" unter einer Transformation: jede Figur auf ihr umgerechnetes Feld,
// beim Farbwechsel mit getauschter Farbe, ebenso Zugrecht, Schachzaehler
// und Reserve. Rochaderechte und En-passant-Feld bleiben nur bei reinem
// Farbwechsel (dort mit getauschten Seiten) -- nach einer Spiegelung oder
// Verschiebung steht der Koenig nicht mehr auf seinem Ausgangsfeld, die
// Rechte haetten keinen Sinn. Faellt eine Figur vom Brett, gibt es diese
// Stellung nicht: die Kopie trifft nie.
static cql::board::Fen*
transformFen(db::Board const& board, db::variant::Type variant)
{
	bool swap = cql::transform::swapsColors();
	bool colorOnly = cql::transform::colorOnly();
	db::Board nb;

	nb.clear();

	for (int s = 0; s < 64; ++s)
	{
		db::piece::ID p = board.pieceAt(db::Square(s));

		if (p == db::piece::Empty)
			continue;

		int d = cql::transform::applySquare(s);

		if (d < 0)
			return new cql::board::Fen(board, true);

		nb.setAt(db::Square(d), swap ? db::piece::swap(p) : p, variant);
	}

	db::color::ID toMove = board.sideToMove();
	nb.setToMove(swap ? db::color::opposite(toMove) : toMove);

	if (colorOnly)
	{
		for (unsigned c = 0; c < 2; ++c)
		{
			db::color::ID from = db::color::ID(c);
			db::color::ID to = swap ? db::color::opposite(from) : from;

			if (board.canCastleShort(from))
				nb.setCastleShort(to);
			if (board.canCastleLong(from))
				nb.setCastleLong(to);
		}

		if (board.enPassantSquare() != db::sq::Null)
		{
			int d = cql::transform::applySquare(board.enPassantSquare());

			if (d >= 0)
				nb.setEnPassantSquare(db::Square(d));
		}
	}

	unsigned wc = board.checksGiven(db::color::White);
	unsigned bc = board.checksGiven(db::color::Black);

	if (swap)
		mstl::swap(wc, bc);
	if (wc || bc)
		nb.setChecksGiven(wc, bc);

	db::Board::Material hold[2] = { board.holding(db::color::White), board.holding(db::color::Black) };

	if (swap)
		mstl::swap(hold[0], hold[1]);

	if (hold[0].total() + hold[1].total() > 0)
	{
		mstl::string h;
		char const* letters[2] = { "PNBRQ", "pnbrq" };

		for (unsigned c = 0; c < 2; ++c)
		{
			unsigned n[5] = { hold[c].pawn, hold[c].knight, hold[c].bishop, hold[c].rook, hold[c].queen };

			for (unsigned k = 0; k < 5; ++k)
				h.append(n[k], letters[c][k]);
		}

		nb.setHolding(h.c_str());
	}

	// ueber die FEN neu aufbauen: Schluessel und Zustand wie bei einer
	// eingelesenen Stellung
	db::Board result;
	mstl::string fen;

	nb.toFen(fen, variant);

	if (!result.setup(fen.c_str(), variant))
		return new cql::board::Fen(board, true);

	return new cql::board::Fen(result, false, !colorOnly);
}


static char const*
parseSequence(cql::board::GappedSequence& seq, Match& match, char const* s, error::Type& error)
{
	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	s = ::skipSpaces(s + 1);

	if (*s != '(')
	{
		error = Keyword_Position_Expected;
		return s;
	}

	do
	{
		char const* t = ::openPosition(s, error);

		if (error != No_Error)
			return s;

		s = seq.pushBack().parse(match, t, error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);

		if (*s != '(' && *s != ')')
		{
			error = Keyword_Position_Expected;
			return s;
		}
	}
	while (*s != ')');

	return s + 1;
}


static char const*
parseRange(char const* s, error::Type& error, float& lower, float& upper)
{
	char *e;

	lower = strtof(s, &e);

	if (s == e || !isDelim(*s))
	{
		error = Invalid_Range_Argument;
	}
	else
	{
		upper = strtof(s = skipSpaces(e), &e);

		if (s == e || !isDelim(*s))
			error = Invalid_Range_Argument;
	}

	return s;
}


Position::Position()
	:m_relation(0)
	,m_cutExpression(0)
	,m_excludeExpression(0)
	,m_designators(new cql::board::Designators)
	,m_state(0)
	,m_finalState(0)
	,m_not(false)
	,m_preceding(false)
	,m_variations(false)
	,m_variationsOnly(false)
	,m_logicalSumRange(false)
	,m_cutSelf(false)
	,m_excludeSelf(false)
	,m_resetAccumulator(-1)
	,m_matchCount(0)
	,m_minMatchCount(1)
	,m_maxMatchCount(1)
	,m_hasMatchCount(false)
	,m_accumulator(-1)
	,m_colorSwapped(false)
	,m_countRepetition(false)
	,m_pretransform(false)
	,m_run(0)
	,m_maxRun(0)
	,m_minMoveNumber(0)
	,m_maxMoveNumber(unsigned(-1))
	,m_transformations(0)
	,m_isCopy(false)
	,m_dead(false)
	,m_lastTransformation(0)
	,m_dx(0)
	,m_dy(0)
	,m_dihedral(0)
	,m_flipped(false)
{
}


Position::~Position()
{
	delete m_designators;
	delete m_relation;
	delete m_cutExpression;
	delete m_excludeExpression;
	::deleteAll(m_boardMatchList.begin(), m_boardMatchList.end());
	::deleteAll(m_moveMatchList.begin(), m_moveMatchList.end());
	::deleteAll(m_transformed.begin(), m_transformed.end());
}


// Eine Liste mit Transformationen trifft, wenn sie selbst oder eine ihrer
// transformierten Kopien trifft. Die Kopien tragen kein eigenes "nicht";
// verneint wird das Ergebnis des Ganzen.
bool
Position::doMatch(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	bool result = doMatchSelf(info, board, variant, flags);

	if (m_transformed.empty() || result != m_not)
		return result;

	for (unsigned i = 0; i < m_transformed.size(); ++i)
	{
		if (m_transformed[i]->doMatchSelf(info, board, variant, flags))
			return !m_not;
	}

	return m_not;
}


// Akkumulatoren: benannte Zaehler, je Stellung geleert (Hilfe zu
// :accumulate). Mit :accumulate* zaehlt jede Farbe fuer sich (Kopien mit
// Farbwechsel in value[1]). Eine Suche laeuft nicht nebenlaeufig.
namespace {

struct Accumulator
{
	Accumulator() :star(false) { value[0] = value[1] = 0; }

	mstl::string	name;
	unsigned			value[2];
	bool				star;
};

} // namespace

static mstl::vector<Accumulator> g_accumulators;


static unsigned
accumulatorIndex(mstl::string const& name)
{
	for (unsigned i = 0; i < g_accumulators.size(); ++i)
	{
		if (g_accumulators[i].name == name)
			return i;
	}

	g_accumulators.push_back(Accumulator());
	g_accumulators.back().name = name;
	return g_accumulators.size() - 1;
}


static char const*
parseAccumulatorName(char const* s, error::Type& error, mstl::string& name)
{
	char const* t = s;

	while (::isalnum(*t) || *t == '_')
		++t;

	if (t == s)
	{
		error = Invalid_Keyword;	// Name fehlt
		return s;
	}

	name.assign(s, t - s);
	return t;
}


void
Position::clearAccumulators()
{
	for (unsigned i = 0; i < g_accumulators.size(); ++i)
		g_accumulators[i].value[0] = g_accumulators[i].value[1] = 0;
}


// Jede Anwendung der Transformationsmenge, die trifft, zaehlt (Hilfe); alle
// Kopien werden ausgewertet, nicht nur bis zum ersten Treffer.
bool
Position::accumulate(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	Accumulator& acc = g_accumulators[m_accumulator];
	bool any = false;

	if (doMatchSelf(info, board, variant, flags) != m_not)
	{
		++acc.value[m_colorSwapped && acc.star];
		any = true;
	}

	for (unsigned i = 0; i < m_transformed.size(); ++i)
	{
		Position const* copy = m_transformed[i];

		if (m_transformed[i]->doMatchSelf(info, board, variant, flags) != m_not)
		{
			++acc.value[copy->m_colorSwapped && acc.star];
			any = true;
		}
	}

	return any != m_not;
}


// Gruppe einer Kopie fuer ":reset": der Anteil der zuletzt genannten
// Transformation (":shifthorizontal" -> Linie, ":shiftvertical" -> Reihe,
// Spiegelungen -> Symmetrie, ":flipcolor" -> Farbe). So zaehlt das
// Hilfebeispiel "Pe2 :flipcolor :accumulate* a :sumrange a 3 :shiftvertical
// :shifthorizontal" die Bauern je Linie und Farbe. Die Quelle (CQL 3.GX)
// ist nicht mehr erreichbar; die Festlegung folgt dem Beispiel.
int
Position::groupKey() const
{
	using namespace transformation;

	int key = 0;

	if (m_lastTransformation & (Shift_Horizontal | Shift_Diagonal))
		key = key*16 + (m_dx + 7);
	if (m_lastTransformation & (Shift_Vertical | Shift_Diagonal))
		key = key*16 + (m_dy + 7);
	if (m_lastTransformation & Flip)
		key = key*8 + m_dihedral;
	if (m_lastTransformation & Flip_Color)
		key = key*2 + m_flipped;

	return key;
}


bool
Position::accumulateGrouped(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	Accumulator& acc = g_accumulators[m_accumulator];
	mstl::vector<int> keys;

	keys.push_back(groupKey());

	for (unsigned i = 0; i < m_transformed.size(); ++i)
	{
		int key = m_transformed[i]->groupKey();

		if (mstl::find(keys.begin(), keys.end(), key) == keys.end())
			keys.push_back(key);
	}

	bool any = false;

	for (unsigned k = 0; k < keys.size(); ++k)
	{
		acc.value[0] = acc.value[1] = 0;

		if (groupKey() == keys[k] && doMatchSelf(info, board, variant, flags) != m_not)
			++acc.value[m_colorSwapped && acc.star];

		for (unsigned i = 0; i < m_transformed.size(); ++i)
		{
			Position const* copy = m_transformed[i];

			if (copy->groupKey() == keys[k] && m_transformed[i]->doMatchSelf(info, board, variant, flags) != m_not)
				++acc.value[copy->m_colorSwapped && acc.star];
		}

		if (m_sumRanges.empty() || checkSumRanges())
			any = true;
	}

	return any != m_not;
}


bool
Position::usesSumRange() const
{
	if (!m_sumRanges.empty() || m_logicalSumRange)
		return true;

	for (unsigned i = 0; i < m_positionList.size(); ++i)
	{
		if (m_positionList[i]->usesSumRange())
			return true;
	}

	return	(m_cutExpression && m_cutExpression->usesSumRange())
			|| (m_excludeExpression && m_excludeExpression->usesSumRange());
}


bool
Position::checkSumRanges() const
{
	for (unsigned i = 0; i < m_sumRanges.size(); ++i)
	{
		SumRange const& r = m_sumRanges[i];
		Accumulator const& acc = g_accumulators[r.index];

		bool ok = mstl::is_between(acc.value[0], r.min, r.max);

		// :accumulate*: jede Farbe fuer sich (Hilfe zu :sumrange)
		if (!ok && acc.star)
			ok = mstl::is_between(acc.value[1], r.min, r.max);

		if (!ok)
			return false;
	}

	return true;
}


// Naechster Zug der gerade ausgewerteten Stellung; 0 in der Endstellung.
// Eine Suche laeuft nicht nebenlaeufig (wie g_endPly in cql_match_board.cpp).
static db::Move const* g_nextMove = 0;


void
Position::setNextMove(Move const* move)
{
	g_nextMove = move;
}


db::Move const*
Position::nextMove()
{
	return g_nextMove;
}


bool
Position::doMatchSelf(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (m_cutExpression && m_cutExpression->match(info, board, variant, flags))
	{
		m_cutFunc();

		if (m_cutExpression->m_preceding)
			return false;
	}

	// ":exclude (position ...)": beeinflusst den Treffer nicht, schliesst
	// aber die Partie aus (seit 26.12.15)
	if (m_excludeExpression && m_excludeExpression->match(info, board, variant, flags))
		m_excludeFunc();

	if (m_finalState)
	{
		if (!m_finalState->match(info, board, variant, flags))
			return m_not;
	}

	if (!m_designators->match(info, board, variant, flags))
		return m_not;

	{
		BoardMatchList::iterator i = m_boardMatchList.begin();
		BoardMatchList::iterator e = m_boardMatchList.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(info, board, variant, flags))
			{
				static_assert(
					(mstl::is_convertible<cql::board::GappedSequence, cql::board::Sequence>::value),
					"we have to check both, Sequence and GappedSequence");

				if (m_not && dynamic_cast<cql::board::GappedSequence const*>(*i))
					return false;

				return m_not;
			}
		}
	}

	// Zugbedingungen gelten dem naechsten Zug und werden an derselben
	// Stellung ausgewertet wie die Brettbedingungen. Bis 26.12.12-b10 liefen
	// sie in einer eigenen Phase am Zug, der zur Stellung fuehrte; Brett und
	// Zug sahen dadurch verschiedene Stellungen, und unter :and/:or wurden
	// sie gar nicht geprueft.
	if (!m_moveMatchList.empty())
	{
		if (!g_nextMove)
			return m_not;	// Endstellung: kein naechster Zug

		MoveMatchList::iterator i = m_moveMatchList.begin();
		MoveMatchList::iterator e = m_moveMatchList.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(board, *g_nextMove, variant))
				return m_not;
		}
	}

	{
		PositionList::iterator i = m_positionList.begin();
		PositionList::iterator e = m_positionList.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(info, board, variant, flags))
				return m_not;
		}
	}

	return !m_not;
}


void
Position::observe(GameInfo const& info, Board const& board, unsigned flags)
{
	for (BoardMatchList::iterator i = m_boardMatchList.begin(); i != m_boardMatchList.end(); ++i)
		(*i)->observe(info, board, flags);

	for (PositionList::iterator i = m_positionList.begin(); i != m_positionList.end(); ++i)
		(*i)->observe(info, board, flags);

	for (unsigned i = 0; i < m_transformed.size(); ++i)
		m_transformed[i]->observe(info, board, flags);

	if (m_cutExpression)
		m_cutExpression->observe(info, board, flags);
	if (m_excludeExpression)
		m_excludeExpression->observe(info, board, flags);
}


// Zaehlende Listen (":matchcount", ":repetitioncount"). Entschieden wird
// in der Endstellung; vorher nur, wenn der Bereich nach oben offen ist und
// die Untergrenze erreicht ist. Bis 26.12.12-b11 lautete die Regel vor der
// Endstellung "Zaehler >= Obergrenze": ":matchcount 0" traf dadurch jede
// Partie schon in der Ausgangsstellung, und ":matchcount 2" auch dann, wenn
// spaeter ein dritter Treffer folgte.
bool
Position::countResult(bool hit, unsigned flags)
{
	bool open = m_maxMatchCount == unsigned(-1);
	unsigned value;

	if (m_countRepetition)
	{
		m_run = hit ? m_run + 1 : 0;

		if (m_run > m_maxRun)
			m_maxRun = m_run;

		if (!(flags & flags::IsFinalPosition))
			return open && hit && m_minMatchCount > 0 && m_run >= m_minMatchCount;

		value = m_maxRun;
	}
	else
	{
		if (hit)
			++m_matchCount;

		if (!(flags & flags::IsFinalPosition))
			return open && hit && m_minMatchCount > 0 && m_matchCount >= m_minMatchCount;

		value = m_matchCount;
	}

	return mstl::is_between(value, m_minMatchCount, m_maxMatchCount);
}


bool
Position::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	bool result;

	if (m_pretransform && m_hasMatchCount)
	{
		// je Transformationsschritt eigens gezaehlt (Hilfe zu
		// :pretransformmatchcount); alle Kopien muessen jede Stellung sehen
		result = countResult(doMatchSelf(info, board, variant, flags), flags);

		for (unsigned i = 0; i < m_transformed.size(); ++i)
		{
			Position* copy = m_transformed[i];

			if (copy->countResult(copy->doMatchSelf(info, board, variant, flags), flags))
				result = true;
		}
	}
	else
	{
		bool match;

		if (	m_resetAccumulator >= 0
			&& m_resetAccumulator == m_accumulator
			&& m_lastTransformation
			&& !m_transformed.empty())
		{
			// ":reset" mit Transformationen: je Schritt der zuletzt genannten
			// Transformation eigens gezaehlt und mit :sumrange geprueft
			match = accumulateGrouped(info, board, variant, flags);
		}
		else
		{
			// ":reset name" ohne Transformation leert den Zaehler vor der
			// Auswertung dieser Liste; mit ":accumulate*" bleibt der Anteil
			// der Farbwechsel (Hilfe)
			if (m_resetAccumulator >= 0)
			{
				Accumulator& acc = g_accumulators[m_resetAccumulator];
				acc.value[0] = 0;
				if (!acc.star)
					acc.value[1] = 0;
			}

			match = m_accumulator >= 0
						? accumulate(info, board, variant, flags)
						: doMatch(info, board, variant, flags);

			// :sumrange nach der Auswertung (auch der Teillisten), sonst saehe
			// es die Zaehler dieser Stellung noch leer
			if (!m_sumRanges.empty() && !checkSumRanges())
				match = m_not;
		}

		// Relation: an P2 zaehlt nur, ob eine fruehere Stellung P1 passt, an
		// der die Liste selbst traf; die Stellung wird danach P1-Kandidat.
		// Bis 26.12.12-b12 merkte sich die Relation nur die erste Stellung
		// der Partie, und auf eine fehlende Relation folgte "m_not".
		if (m_relation)
		{
			bool found = m_relation->match(board);

			if (match != m_not)
				m_relation->add(board);

			match = found != m_not;
		}

		// Ohne ":matchcount" zaehlt die Stellung selbst. Bis 26.12.12-b10
		// meldete eine Liste "getroffen", sobald sie in der Partie irgendwann
		// traf: fuer die oberste Liste gleichwertig (die Suche endet beim
		// ersten Treffer), in :sequence, :and und :or aber "irgendwann
		// vorher" statt "jetzt".
		result = m_hasMatchCount ? countResult(match, flags) : match;
	}

	// ":cut"/":exclude" ohne Teilliste: es zaehlt der Treffer der Liste
	// selbst. Bis 26.12.15 setzte ":cut" so nur den Rueckruf, ausgeloest
	// wurde er nie.
	if (result)
	{
		if (m_cutSelf)
			m_cutFunc();
		if (m_excludeSelf)
			m_excludeFunc();
	}

	return result;
}


char const*
Position::adopt(Match& match, char const* s, Error& error)
{
	if (error == No_Error)
	{
		M_ASSERT(!match.m_matchGameInfoList.empty());
		m_boardMatchList.push_back(new Adaptor(match.m_matchGameInfoList.back()));
		match.m_matchGameInfoList.erase(match.m_matchGameInfoList.end() - 1);
	}

	return s;
}


void
Position::toggleNot()
{
	m_not = !m_not;
}


char const*
Position::parseAccumulate(Match& match, char const* s, Error& error)
{
	bool star = false;

	if (*s == '*')
	{
		star = true;
		s = ::skipSpaces(s + 1);
	}

	mstl::string name;
	s = ::parseAccumulatorName(s, error, name);

	if (error != No_Error)
		return s;

	m_accumulator = ::accumulatorIndex(name);
	g_accumulators[m_accumulator].star |= star;
	m_colorSwapped = transform::swapsColors();
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseAnd(Match& match, char const* s, Error& error)
{
	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	s = ::skipSpaces(s + 1);

	if (*s != '(')
	{
		error = Keyword_Position_Expected;
		return s;
	}

	mstl::auto_ptr<logical::And> list(new logical::And);

	do
	{
		char const* t = ::openPosition(s, error);

		if (error != No_Error)
			return s;

		s = list->pushBack().parse(match, t, error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);

		if (*s != '(' && *s != ')')
		{
			error = Keyword_Position_Expected;
			return s;
		}
	}
	while (*s != ')');

	list->orderForSumRange();
	m_logicalSumRange |= list->usesSumRange();
	m_boardMatchList.push_back(list.release());
	return s + 1;
}


char const*
Position::parseAttackCount(Match& match, char const* s, Error& error)
{
	Designator fst;
	Designator snd;

	s = fst.parse(s, error);

	if (error != No_Error)
		return s;

	// bis 26.12.12 ohne Leerzeichen dazwischen: jede zweite Angabe scheiterte
	s = snd.parse(::skipSpaces(s), error);

	if (error != No_Error)
		return s;

	unsigned min, max;
	s = parseUnsignedRange(s, error, min, max);

	if (error != No_Error)
		return s;

	m_boardMatchList.push_back(new cql::board::AttackCount(fst, snd, min, max));
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseBlackCannotWin(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::CannotWin(transform::swapsColors() ? color::White : color::Black));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseBlackElo(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseBlackElo(s, error), error);
}


char const*
Position::parseBlackRating(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseBlackRating(s, error), error);
}


char const*
Position::parseBlackToMove(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::ToMove(transform::swapsColors() ? White : Black));
	return s;
}


char const*
Position::parseCastling(Match& match, char const* s, Error& error)
{
	PieceTypeDesignator designator;
	char const* t = designator.parse(s, error);

	if (error == No_Error)
	{
		// nur Koenig (kurz) und Dame (lang) sind zulaessig
		PieceTypeDesignator::Pieces rest =
			designator.pieces() & ~unsigned(cql::piece::WK | cql::piece::BK | cql::piece::WQ | cql::piece::BQ);

		if (rest)
		{
			error = Invalid_Designator;
		}
		else
		{
			if (transform::swapsColors())
				designator.swapColors();
			m_boardMatchList.push_back(new cql::board::Castling(designator));
			s = t;
		}
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


// Tiefe der gerade gelesenen ":cut"-Teillisten (fuer ":preceding")
static unsigned g_cutDepth = 0;


char const*
Position::parseCut(Match& match, char const* s, Error& error)
{
	char const* t = ::skipSpaces(s);

	if (*t == '(')
	{
		mstl::auto_ptr<Position> pos(new Position);

		t = ::openPosition(t, error);

		if (error != No_Error)
			return t;

		++g_cutDepth;	// ":preceding" gilt nur hier
		s = pos->parse(match, t, error);
		--g_cutDepth;

		// Die Teilliste entscheidet nur, wann die Suche endet; sie ist keine
		// Bedingung ("never failing", Hilfe). Bis 26.12.12 hing sie als
		// gewoehnliche Teilliste an und musste selbst treffen, waehrend
		// m_cutExpression nie belegt war.
		if (error == No_Error)
		{
			delete m_cutExpression;
			m_cutExpression = pos.release();
			m_cutFunc = CutFunc(&Match::cut, &match);
		}
	}
	else
	{
		m_cutFunc = CutFunc(&Match::cut, &match);
		m_cutSelf = true;
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseIsCastling(Match& match, char const* s, Error& error)
{
	// optional die Seite wie bei :castling (K Q k q); bis 26.12.12 las der
	// Leser sie nicht, ":iscastling K" hiess dann "weisser Koenig irgendwo"
	unsigned sides = 0;

	if (*s == 'K' || *s == 'Q' || *s == 'k' || *s == 'q' || *s == '[')
	{
		PieceTypeDesignator designator;
		char const* t = designator.parse(s, error);

		if (error != No_Error)
			return t;

		if (designator.pieces() & ~unsigned(cql::piece::WK | cql::piece::BK | cql::piece::WQ | cql::piece::BQ))
		{
			error = Invalid_Designator;
			return s;
		}

		if (designator.test(cql::piece::WK)) sides |= db::castling::WhiteKingside;
		if (designator.test(cql::piece::BK)) sides |= db::castling::BlackKingside;
		if (designator.test(cql::piece::WQ)) sides |= db::castling::WhiteQueenside;
		if (designator.test(cql::piece::BQ)) sides |= db::castling::BlackQueenside;

		// Farbwechsel tauscht die Seiten wie bei :castling (bis 26.12.15
		// vergessen)
		if (cql::transform::swapsColors())
		{
			sides = ((sides & db::castling::WhiteBothSides) << 2)
					| ((sides & ~unsigned(db::castling::WhiteBothSides)) >> 2);
		}

		s = t;
	}

	m_moveMatchList.push_back(new cql::move::IsCastling(sides));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseCheck(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::Check);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseCheckCount(Match& match, char const* s, Error& error)
{
	s = ::skipSpaces(s);

	if (isdigit(*s))
	{
		char* e;
		unsigned count = ::strtoul(s, &e, 10);

		if (count > 3)
		{
			error = Integer_Out_Of_Range;
		}
		else
		{
			m_boardMatchList.push_back(new cql::board::CheckCount(count));
			s = e;	// bis 26.12.12 blieb die Zahl stehen (Invalid_Designator)
		}
	}
	else if (*s == '+')
	{
		char* e;
		unsigned wcount = ::strtoul(s, &e, 10);

		if (wcount > 3)
		{
			error = Integer_Out_Of_Range;
		}
		else
		{
			s = e;

			if (*s == '+')
			{
				unsigned bcount = ::strtoul(s, &e, 10);

				if (bcount > 3)
				{
					error = Integer_Out_Of_Range;
				}
				else
				{
					s = e;
					if (transform::swapsColors())
						mstl::swap(wcount, bcount);
					m_boardMatchList.push_back(new cql::board::CheckCount(wcount, bcount));
				}
			}
			else
			{
				error = Positive_Integer_Expected;
			}
		}
	}
	else
	{
		error = Positive_Integer_Expected;
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseContactCheck(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::ContactCheck);
	match.m_isStandard = false;
	return s;
}


char const*
Position::parseDoubleCheck(Match& match, char const* s, Error& error)
{
	if (m_state == 0)
	{
		m_state = new cql::board::State;
		m_boardMatchList.push_back(m_state);
	}

	m_state->add(Board::DoubleCheck);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseElo(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseElo(s, error), error);
}


char const*
Position::parseEndGame(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::EndGame);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


// In der Hilfe beschrieben, aber nicht umgesetzt (Engine, Endspieldatenbanken):
// bis 26.12.15 "Invalid_Keyword", als sei das Wort unbekannt.
char const*
Position::parseNotImplemented(Match& match, char const* s, Error& error)
{
	error = Keyword_Not_Implemented;
	return s;
}


char const*
Position::parseEndmost(Match& match, char const* s, Error& error)
{
	// Seit 26.12.20-b2: letzte Stellung einer Linie -- das Ende der Partie
	// wie ":terminal", dazu das Ende jeder Variante (nur mit ":variations"
	// zu sehen). Bis dahin abgewiesen.
	m_boardMatchList.push_back(new cql::board::PositionFlag(flags::IsFinalPosition | flags::IsLineEnd));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseEnPassant(Match& match, char const* s, Error& error)
{
	m_moveMatchList.push_back(new cql::move::EnPassant);
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseEvaluation(Match& match, char const* s, Error& error)
{
	// Ohne angebundene Engine (Engine::Creator wird nirgends gesetzt) lief
	// die Suche bis 26.12.15 in die Zusicherung von Evaluation::match.
	if (!Engine::hasCreator())
	{
		error = Keyword_Not_Implemented;
		return s;
	}

	char const *t = ::skipToDelim(s);
	mstl::string mode(s, t);

	if (mode != "depth" && mode != "movetime")
	{
		error = Invalid_Evaluation_Mode;
		return s;
	}

	s = ::skipSpaces(t);

	if (!::isdigit(*s))
	{
		error = Positive_Integer_Expected;
		return s;
	}

	char* e;
	unsigned n = ::strtoul(s, &e, 10);

	if (n == 0)
	{
		error = Integer_Out_Of_Range;
		return s;
	}

	cql::board::Evaluation::Mode emode = mode == "depth" ? cql::Engine::Depth : cql::Engine::MoveTime;

	s = ::skipSpaces(e);	// bis 26.12.15 "s": die Zahl wurde zweimal gelesen

	if (::isdigit(*s) || *s == '.')
	{
		float lower, upper;
		s = ::parseRange(s, error, lower, upper);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);
		t = ::skipToDelim(s);
		mstl::string stm(s, t);

		if (stm != "sidetomove" && stm != "absolute")
		{
			error = Invalid_Evaluation_View;
			return s;
		}

		s = t;

		cql::board::Evaluation::View view;

		if (stm == "sidetomove")
			view = cql::board::Evaluation::SideToMove;
		else
			view = cql::board::Evaluation::Absolute;

		m_boardMatchList.push_back(
			new cql::board::Evaluation(Engine::Score, emode, n, lower, upper, view));
	}
	else if (::strncmp(s, "mate", 4) == 0 && ::isDelim(s[4]))
	{
		m_boardMatchList.push_back(new cql::board::Evaluation(Engine::Mate, emode, n));
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseExclude(Match& match, char const* s, Error& error)
{
	// Wie ":cut" in zwei Formen: ohne Argument schliesst ein Treffer dieser
	// Liste die Partie aus, mit Teilliste deren Treffer. Das Ergebnis der
	// Liste bleibt unberuehrt (Hilfe; seit 26.12.15, vorher "nicht umgesetzt").
	char const* t = ::skipSpaces(s);

	if (*t == '(')
	{
		mstl::auto_ptr<Position> pos(new Position);

		t = ::openPosition(t, error);

		if (error != No_Error)
			return t;

		s = pos->parse(match, t, error);

		if (error == No_Error)
		{
			delete m_excludeExpression;
			m_excludeExpression = pos.release();
		}
	}
	else
	{
		m_excludeSelf = true;
	}

	m_excludeFunc = CutFunc(&Match::exclude, &match);
	match.m_hasExclude = true;
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseExchangeEvaluation(Match& match, char const* s, Error& error)
{
	int min, max;
	s = parseSignedRange(s, error, min, max);
	if (error == No_Error)
		m_moveMatchList.push_back(new cql::move::ExchangeEvaluation(min, max));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseFen(Match& match, char const* s, Error& error)
{
	// Eine vollstaendige FEN enthaelt Leerzeichen und steht deshalb in
	// Anfuehrungszeichen (so das Beispiel der Hilfe); ohne sie reicht sie bis
	// zum naechsten Trenner. Bis 26.12.12 wurde nur die zweite Form gelesen,
	// und die Pruefungen liefen auf dem ganzen Rest der Abfrage.
	char const* t;
	mstl::string fen;

	if (*s == '"')
	{
		t = ::strchr(s + 1, '"');

		if (!t)
		{
			error = Unterminated_String;
			return s;
		}

		fen.assign(s + 1, t);
		++t;
	}
	else
	{
		t = ::skipToDelim(s);
		fen.assign(s, t);
	}

	Variant variant = variant::Normal;
	Board board;

	if (	board.setup(fen.c_str(), variant::ThreeCheck)
		&& (board.checksGiven(White) > 0 || board.checksGiven(Black) > 0))
	{
		variant = variant::ThreeCheck;
	}
	else if (	board.setup(fen.c_str(), variant::Crazyhouse)
				&& (board.holding(White).total() + board.holding(Black).total() > 0))
	{
		variant = variant::Crazyhouse;
	}
	else if (!Board::isValidFen(fen.c_str(), variant::Normal) && Board::isValidFen(fen.c_str(), variant::Suicide))
	{
		variant = variant::Suicide;
	}

	if (Board::isValidFen(fen.c_str(), variant) && board.setup(fen.c_str(), variant) == fen.c_str() + fen.size())
	{
		// Unter einer Transformation die umgerechnete Stellung (seit
		// 26.12.15-b5; vorher "nicht umgesetzt")
		if (transform::active())
			m_boardMatchList.push_back(::transformFen(board, variant));
		else
			m_boardMatchList.push_back(new cql::board::Fen(board));
		s = t;
	}
	else
	{
		error = Invalid_Fen;
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseFiftyMoveRule(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::FiftyMoveRule);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseFlipColor(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Flip_Color);
}


char const*
Position::parseFlipDiagonal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Flip_Diagonal);
}


char const*
Position::parseFlipDihedral(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Flip);
}


char const*
Position::parseFlipHorizontal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Flip_Horizontal);
}


char const*
Position::parseFlipOffDiagonal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Flip_Off_Diagonal);
}


char const*
Position::parseFlipVertical(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Flip_Vertical);
}


char const*
Position::parseFollowing(Match& match, char const* s, Error& error)
{
	// nicht umgesetzt: abweisen statt still uebergehen (bis 26.12.12)
	error = Keyword_Not_Implemented;
	return s;
}


char const*
Position::parseGameIsOver(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new GameIsOver);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseGappedSequence(Match& match, char const* s, Error& error)
{
	mstl::auto_ptr<cql::board::GappedSequence> seq(new cql::board::GappedSequence);
	// Folgen sehen voraus: der Treiber legt die Stellungen vorab an
	match.m_sections |= Match::Section_Sequence | Match::Section_Positions;
	s = ::parseSequence(*seq, match, s, error);
	if (error == No_Error)
		m_boardMatchList.push_back(seq.release());
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseHalfmoveClockLimit(Match& match, char const* s, Error& error)
{
	s = ::skipSpaces(s);

	if (::isdigit(*s))
	{
		char* e;
		unsigned limit = ::strtoul(s, &e, 10);

		if (limit == 0)
		{
			error = Integer_Out_Of_Range;
		}
		else
		{
			s = e;
			m_boardMatchList.push_back(new cql::board::HalfmoveClockLimit(limit));
		}
	}
	else
	{
		error = Positive_Integer_Expected;
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseInitial(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::PositionFlag(flags::IsInitialPosition));
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseInside(Match& match, char const* s, Error& error)
{
	// Die Transformation wirkt nur auf das erste Argument; das zweite ist die
	// feste Region (Hilfe, ":inside").
	Designator pieces;
	s = pieces.parse(s, error);

	if (error != No_Error)
		return s;

	// Die Region ist eine reine Feldangabe ("[b2,c3]" oder "d4"); gelesen
	// wird sie als "?..." -- Figur oder leeres Feld.
	s = ::skipSpaces(s);
	char const* t = ::skipToDelim(s);
	mstl::string text("?");
	text.append(s, t);

	Designator region;
	{
		transform::Suspend suspend;
		char const* e = region.parse(text.c_str(), error);

		if (error != No_Error)
			return s + (e - text.c_str() - 1);
		if (*e)
		{
			error = Invalid_Designator;
			return s + (e - text.c_str() - 1);
		}
	}

	s = t;

	m_boardMatchList.push_back(new cql::board::Inside(pieces, region));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseLosing(Match& match, char const* s, Error& error)
{
	if (m_finalState == 0)
		m_finalState = new cql::board::State;

	m_finalState->add(Board::Losing);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseMarkAll(Match& match, char const* s, Error& error)
{
	return s; // ignore
}


char const*
Position::parseMatchCount(Match& match, char const* s, Error& error)
{
	m_hasMatchCount = true;
	m_countRepetition = false;
	return parseUnsignedRange(s, error, m_minMatchCount, m_maxMatchCount);
}


char const*
Position::parseMate(Match& match, char const* s, Error& error)
{
	if (m_finalState == 0)
		m_finalState = new cql::board::State;

	m_finalState->add(Board::Checkmate);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseMatingMaterial(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::MatingMaterial(false));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseMaxSwapEvaluation(Match& match, char const* s, Error& error)
{
	Designator from;
	s = from.parse(s, error);

	if (error == No_Error)
	{
		Designator to;
		s = to.parse(::skipSpaces(s), error);	// bis 26.12.12 ohne skipSpaces

		if (error == No_Error)
		{
			int min, max;
			s = parseSignedRange(s, error, min, max);

			if (error == No_Error)
				m_boardMatchList.push_back(new cql::board::MaxSwapEvaluation(from, to, min, max));
		}
	}

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseMoveEvaluation(Match& match, char const* s, Error& error)
{
	Designator from, to;

	s = from.parse(s, error);

	if (error != No_Error)
		return s;

	s = to.parse(::skipSpaces(s), error);

	if (error != No_Error)
		return s;

	char const *t = ::skipToDelim(::skipSpaces(s));
	mstl::string mode(s, t);

	if (mode != "depth" && mode != "movetime")
	{
		error = Invalid_Evaluation_Mode;
		return s;
	}

	s = ::skipSpaces(t);

	if (!::isdigit(*s))
	{
		error = Positive_Integer_Expected;
		return s;
	}

	char* e;
	unsigned n = ::strtoul(s, &e, 10);

	if (n == 0)
	{
		error = Integer_Out_Of_Range;
		return s;
	}

	float lower, upper;
	s = ::parseRange(s, error, lower, upper);

	if (error != No_Error)
		return s;

	s = ::skipSpaces(s);
	t = ::skipToDelim(s);
	mstl::string stm(s, t);

	if (stm != "sidetomove" && stm != "absolute")
	{
		error = Invalid_Evaluation_View;
		return s;
	}

	s = t;

	cql::move::MoveEvaluation::Mode emode;
	cql::move::MoveEvaluation::View view;

	if (mode == "depth")
		emode = cql::Engine::Depth;
	else
		emode = cql::Engine::MoveTime;

	if (stm == "sidetomove")
		view = cql::move::MoveEvaluation::SideToMove;
	else
		view = cql::move::MoveEvaluation::Absolute;

	m_moveMatchList.push_back(new cql::move::MoveEvaluation(emode, n, from, to, lower, upper, view));

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseMoveFrom(Match& match, char const* s, Error& error)
{
	Designator designator;
	s = designator.parse(s, error);
	if (error == No_Error)
		m_moveMatchList.push_back(new cql::move::MoveFrom(designator));
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseMoveNumber(Match& match, char const* s, Error& error)
{
	return parseNumberRange(match, s, error, cql::board::NumberRange::MoveNumber);
}


// Ein Bereich, dessen Grenzen auch "end" oder "end-N" sein duerfen (Hilfe zu
// :movenumber/:halfmovenumber); sonst wie parseUnsignedRange.
char const*
Position::parseNumberRange(Match& match, char const* s, Error& error, int kind)
{
	unsigned	bound[2];
	bool		isEnd[2] = { false, false };
	unsigned	n = 0;

	s = ::skipSpaces(s);

	if (::strncmp(s, "end", 3) != 0)
	{
		char const* t = s;

		while (::isdigit(*t))
			++t;

		// "10 end" -- eine Zahl, dann "end"
		if (t == s || ::strncmp(::skipSpaces(t), "end", 3) != 0)
		{
			unsigned min, max;
			s = parseUnsignedRange(s, error, min, max);

			if (error == No_Error)
			{
				m_boardMatchList.push_back(new cql::board::NumberRange(
					cql::board::NumberRange::Kind(kind), min, max, false, false));
			}

			match.m_isStandard = false;
			match.m_sections |= Match::Section_Positions;
			return s;
		}
	}

	while (n < 2)
	{
		s = ::skipSpaces(s);

		if (::strncmp(s, "end", 3) == 0)
		{
			s += 3;
			isEnd[n] = true;
			bound[n] = 0;

			if (*s == '-' && ::isdigit(s[1]))
			{
				char* e;
				bound[n] = ::strtoul(s + 1, &e, 10);
				s = e;
			}
			else if (!::isDelim(*s))
			{
				error = Positive_Integer_Expected;
				return s;
			}
		}
		else if (::isdigit(*s))
		{
			char* e;
			bound[n] = ::strtoul(s, &e, 10);
			s = e;
		}
		else
		{
			break;
		}

		++n;
	}

	if (n == 1)
	{
		bound[1] = bound[0];
		isEnd[1] = isEnd[0];
	}

	m_boardMatchList.push_back(new cql::board::NumberRange(
		cql::board::NumberRange::Kind(kind), bound[0], bound[1], isEnd[0], isEnd[1]));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions | Match::Section_GameEnd;
	return s;
}


char const*
Position::parseMoveTo(Match& match, char const* s, Error& error)
{
	Designator designator;
	s = designator.parse(s, error);
	if (error == No_Error)
		m_moveMatchList.push_back(new cql::move::MoveTo(designator));
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseNoAnnotate(Match& match, char const* s, Error& error)
{
	return s; // nothing to do
}


char const*
Position::parseNoCastling(Match& match, char const* s, Error& error)
{
	m_moveMatchList.push_back(new cql::move::NoCastling);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseNoCheck(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::NoCheck);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNoContactCheck(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::NoContactCheck);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNoDoubleCheck(Match& match, char const* s, Error& error)
{
	if (m_state == 0)
	{
		m_state = new cql::board::State;
		m_boardMatchList.push_back(m_state);
	}

	m_state->sub(Board::DoubleCheck);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNoEndGame(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::NoEndGame);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNoEnpassant(Match& match, char const* s, Error& error)
{
	m_moveMatchList.push_back(new cql::move::NoEnPassant);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseNoMate(Match& match, char const* s, Error& error)
{
	if (m_finalState == 0)
		m_finalState = new cql::board::State;

	m_finalState->sub(Board::Checkmate);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNoMatingMaterial(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::MatingMaterial(true));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNoStalemate(Match& match, char const* s, Error& error)
{
	if (m_finalState == 0)
		m_finalState = new cql::board::State;

	m_finalState->sub(Board::Stalemate);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseNot(Match& match, char const* s, Error& error)
{
	char const* t = ::skipSpaces(s);

	if (*t == '(')
	{
		mstl::auto_ptr<Position> pos(new Position);

		t = ::openPosition(t, error);

		if (error != No_Error)
			return t;

		s = pos->parse(match, t, error);
		pos->toggleNot();

		if (error == No_Error)
			m_positionList.push_back(pos.release());

		match.m_isStandard = false;
	}
	else
	{
		m_not = !m_not;
	}

	return s;
}


char const*
Position::parseOr(Match& match, char const* s, Error& error)
{
	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	s = ::skipSpaces(s + 1);

	if (*s != '(')
	{
		error = Keyword_Position_Expected;
		return s;
	}

	mstl::auto_ptr<logical::Or> list(new logical::Or);

	do
	{
		char const* t = ::openPosition(s, error);

		if (error != No_Error)
			return s;

		s = list->pushBack().parse(match, t, error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);

		if (*s != '(' && *s != ')')
		{
			error = Keyword_Position_Expected;
			return s;
		}
	}
	while (*s != ')');

	list->orderForSumRange();
	m_logicalSumRange |= list->usesSumRange();
	m_boardMatchList.push_back(list.release());
	return s + 1;
}


char const*
Position::parsePieceCount(Match& match, char const* s, Error& error)
{
	Designator designator;

	s = designator.parse(s, error);

	if (error == No_Error)
	{
		unsigned min(0), max(0); // prevent compiler warnings
		s = parseUnsignedRange(s, error, min, max);
		m_boardMatchList.push_back(new cql::board::PieceCount(designator, min, max));
	}

	match.m_sections |= Match::Section_Positions;
	return s;
}


// Prozentbereich nach CQL-Percentage-Specifiers: "<N%", "<=N%", ">N%",
// ">=N%", "N% M%" oder (wie im Beispiel "blocked 100%") "N%".
static char const*
parsePercentRange(char const* s, cql::error::Type& error, double& min, double& max)
{
	double const Eps = 1e-9;

	for (int i = 0; i < 2; ++i)
	{
		s = ::skipSpaces(s);

		int op = 0;	// 1 <, 2 <=, 3 >, 4 >=

		if (s[0] == '<')			op = s[1] == '=' ? 2 : 1;
		else if (s[0] == '>')	op = s[1] == '=' ? 4 : 3;

		if (op && i == 1)
			return s;	// zweite Angabe ohne Vergleich

		s += (op == 2 || op == 4) ? 2 : (op ? 1 : 0);

		if (!::isdigit(*s))
		{
			if (i == 1)
				return s;
			error = Positive_Integer_Expected;
			return s;
		}

		char* e;
		unsigned long v = ::strtoul(s, &e, 10);

		if (*e != '%')
		{
			if (i == 1)
				return s;	// keine zweite Prozentangabe
			error = Range_Expected;
			return e;
		}

		if (v > 100)
		{
			error = Integer_Out_Of_Range;
			return s;
		}

		s = e + 1;

		switch (op)
		{
			case 1: min = 0.0; max = v - Eps; return s;
			case 2: min = 0.0; max = v; return s;
			case 3: min = v + Eps; max = 100.0; return s;
			case 4: min = v; max = 100.0; return s;
		}

		if (i == 0)
			min = max = v;
		else if (v < min)
			min = v;
		else
			max = v;
	}

	return s;
}


char const*
Position::parsePawnCount(Match& match, char const* s, Error& error)
{
	Designator designator;

	// Der Designator ist freigestellt (Beispiel "double!-forefront-duo >0").
	// Attributnamen sind ganze Woerter aus Kleinbuchstaben; ein einzelner
	// Kleinbuchstabe ("p", "p[a-d?]") ist dagegen eine Figurenangabe.
	if (	*s == '[' || ::isupper(*s) || *s == '.' || *s == '?'
		|| (::islower(*s) && !::islower(s[1])))
	{
		s = designator.parse(s, error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);
	}
	else
	{
		designator.parse("[Pp]", error);
	}

	{
		using namespace db::color;

		bool onlyPawns = designator.empty() == 0 && (designator.pawns(White) | designator.pawns(Black));

		for (int c = 0; c < 2 && onlyPawns; ++c)
		{
			ID color = ID(c);

			if (	designator.kings(color) | designator.queens(color) | designator.rooks(color)
				 | designator.bishops(color) | designator.knights(color))
			{
				onlyPawns = false;
			}
		}

		if (!onlyPawns)
		{
			error = Invalid_Designator;
			return s;
		}
	}

	cql::pawns::Spec spec;

	if (*s == '!' || ::islower(*s))
	{
		char const* t = spec.parse(s, error);

		if (error != No_Error)
			return t;

		if (!::isDelim(*t))
		{
			error = Invalid_Pawn_Attribute;
			return t;
		}

		s = ::skipSpaces(t);
	}

	mstl::auto_ptr<cql::board::PawnCount> count(new cql::board::PawnCount(designator, spec));

	// Prozent, wenn hinter der ersten Zahl ein "%" steht
	char const* t = s;

	while (*t == '<' || *t == '>' || *t == '=')
		++t;
	while (::isdigit(*t))
		++t;

	if (*t == '%')
	{
		double min = 0.0, max = 100.0;
		s = ::parsePercentRange(s, error, min, max);
		if (error != No_Error)
			return s;
		count->setPercent(min, max);
	}
	else if (*s == ')' || *s == ':' || *s == '(' || *s == '\0')
	{
		count->setRange(1, unsigned(-1));	// ohne Bereich: mindestens einmal (wie :ray)
	}
	else
	{
		unsigned min, max;
		s = parseUnsignedRange(s, error, min, max);
		if (error != No_Error)
			return s;
		count->setRange(min, max);
	}

	m_boardMatchList.push_back(count.release());
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseHalfmoveClock(Match& match, char const* s, Error& error)
{
	unsigned min, max;
	s = parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_boardMatchList.push_back(new cql::board::HalfMoveClock(min, max));

	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseHalfmoveNumber(Match& match, char const* s, Error& error)
{
	// bis 26.12.12 nur "end" ohne Abstand; "end-N" endete mit
	// Keyword_Not_Implemented
	return parseNumberRange(match, s, error, cql::board::NumberRange::Ply);
}


char const*
Position::parseIsCheck(Match& match, char const* s, Error& error)
{
	unsigned min = 1, max = unsigned(-1);

	if (::isdigit(*s) || *s == '<' || *s == '>')
	{
		s = parseUnsignedRange(s, error, min, max);

		if (error != No_Error)
			return s;

		if (min == 0)
			min = 1;	// "Die untere Schranke ... kann nicht kleiner als 1 sein"
	}

	m_moveMatchList.push_back(new cql::move::IsCheck(min, max));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::addMoveMatch(Match& match, char const* s, move::Match* m)
{
	m_moveMatchList.push_back(m);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::addBoardMatch(Match& match, char const* s, board::Match* m)
{
	m_boardMatchList.push_back(m);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


// Zugbedingungen, seit 26.12.12 (vorher Invalid_Keyword). Sie gelten wie
// :ischeck dem Zug, der zur Stellung fuehrt.
char const*
Position::parseIsMate(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::IsState(db::Board::Checkmate));
}


char const*
Position::parseIsStalemate(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::IsState(db::Board::Stalemate));
}


char const*
Position::parseIsDoubleCheck(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::IsState(db::Board::DoubleCheck));
}


char const*
Position::parseIsContactCheck(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::IsContactCheck);
}


char const*
Position::parseIsNull(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::IsNull);
}


char const*
Position::parseIsIllegal(Match& match, char const* s, Error& error)
{
	// die Markierung steht nur in den vollstaendigen Partiedaten (NAG 0)
	match.m_sections |= Match::Section_Legality;
	return addMoveMatch(match, s, new cql::move::IsIllegal);
}


char const*
Position::parseIsInvalid(Match& match, char const* s, Error& error)
{
	match.m_sections |= Match::Section_Legality;
	return addMoveMatch(match, s, new cql::move::IsInvalid);
}


char const*
Position::parseForced(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::Forced);
}


char const*
Position::parseCaptureForced(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::CaptureForced);
}


char const*
Position::parseTakesLastPiece(Match& match, char const* s, Error& error)
{
	return addMoveMatch(match, s, new cql::move::TakesLastPiece);
}


// Stellungsbedingungen, seit 26.12.12
char const*
Position::parseMustCapture(Match& match, char const* s, Error& error)
{
	return addBoardMatch(match, s, new cql::board::MustCapture);
}


char const*
Position::parseInsideVariation(Match& match, char const* s, Error& error)
{
	return addBoardMatch(match, s, new cql::board::InsideVariation);
}


char const*
Position::parseThreefoldRepetition(Match& match, char const* s, Error& error)
{
	return addBoardMatch(match, s, new cql::board::Repetition(3));
}


char const*
Position::parseFivefoldRepetition(Match& match, char const* s, Error& error)
{
	return addBoardMatch(match, s, new cql::board::Repetition(5));
}


char const*
Position::parseOpposition(Match& match, char const* s, Error& error)
{
	unsigned color = cql::board::Opposition::SideToMove;

	s = ::skipSpaces(s);

	if ((*s == 'K' || *s == 'k') && ::isDelim(s[1]))
	{
		color = (*s == 'K') ? White : Black;

		if (transform::swapsColors())
			color ^= 1;

		++s;
	}

	return addBoardMatch(match, s, new cql::board::Opposition(color));
}


char const*
Position::parsePieceDrop(Match& match, char const* s, Error& error)
{
	Designator designator;
	s = designator.parse(s, error);
	if (error == No_Error)
		m_moveMatchList.push_back(new cql::move::PieceDrop(designator));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parsePower(Match& match, char const* s, Error& error)
{
	Designator designator;

	s = designator.parse(s, error);

	if (error == No_Error)
	{
		unsigned min(0), max(0); // prevent compiler warnings
		s = parseUnsignedRange(s, error, min, max);
		m_boardMatchList.push_back(new cql::board::Power(designator, min, max));
	}

	match.m_sections |= Match::Section_Positions;
	return s;
}


// Die Liste der Stellungslisten von :or, :xor, :cond ("( (position ...) ... )")
template <class List>
static char const*
parsePositionLists(List& list, Match& match, char const* s, error::Type& error)
{
	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	s = ::skipSpaces(s + 1);

	if (*s != '(')
	{
		error = Keyword_Position_Expected;
		return s;
	}

	do
	{
		char const* t = ::openPosition(s, error);

		if (error != No_Error)
			return s;

		s = list.pushBack().parse(match, t, error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);

		if (*s != '(' && *s != ')')
		{
			error = Keyword_Position_Expected;
			return s;
		}
	}
	while (*s != ')');

	return s + 1;
}


char const*
Position::parseLogical(Match& match, char const* s, Error& error, int kind)
{
	mstl::auto_ptr<logical::Match> list;

	if (kind == 0)
		list.reset(new logical::Xor);
	else
		list.reset(new logical::Cond);

	s = ::parsePositionLists(*list, match, s, error);

	if (error == No_Error)
	{
		if (kind == 0)
			list->orderForSumRange();
		m_logicalSumRange |= list->usesSumRange();
		m_boardMatchList.push_back(list.release());
	}

	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseXor(Match& match, char const* s, Error& error)
{
	return parseLogical(match, s, error, 0);
}


char const*
Position::parseCond(Match& match, char const* s, Error& error)
{
	return parseLogical(match, s, error, 1);
}


char const*
Position::parseMatchConsecutive(Match& match, char const* s, Error& error)
{
	mstl::auto_ptr<cql::board::MatchConsecutive> seq(new cql::board::MatchConsecutive);
	// Folgen sehen voraus: der Treiber legt die Stellungen vorab an
	match.m_sections |= Match::Section_Sequence | Match::Section_Positions;
	s = ::parseSequence(*seq, match, s, error);
	if (error == No_Error)
		m_boardMatchList.push_back(seq.release());
	match.m_sections |= Match::Section_Positions;
	return s;
}


// Die Angabe nennt nur Figuren einer Art (Bauern bei :pawncountdifference,
// Laeufer bei :goodbishop) und ist nicht leer.
static bool
onlyPieceType(Designator const& designator, db::piece::Type type)
{
	bool any = false;

	for (int c = 0; c < 2; ++c)
	{
		db::color::ID color = db::color::ID(c);

		uint64_t wanted = type == db::piece::Pawn ? designator.pawns(color) : designator.bishops(color);
		uint64_t all = designator.pieces(color);

		if (all & ~wanted)
			return false;

		any |= wanted != 0;
	}

	return any;
}


static bool
startsDesignator(char const* s)
{
	return *s == '[' || ::isupper(*s) || (::islower(*s) && !::islower(s[1]));
}


char const*
Position::parsePawnCountDifference(Match& match, char const* s, Error& error)
{
	Designator first, second;
	bool two = false;

	s = first.parse(s, error);

	if (error != No_Error)
		return s;

	s = ::skipSpaces(s);

	if (::startsDesignator(s))
	{
		s = second.parse(s, error);

		if (error != No_Error)
			return s;

		s = ::skipSpaces(s);
		two = true;
	}

	if (!::onlyPieceType(first, db::piece::Pawn) || (two && !::onlyPieceType(second, db::piece::Pawn)))
	{
		error = Invalid_Designator;
		return s;
	}

	cql::pawns::Spec spec;

	if (*s == '!' || ::islower(*s))
	{
		char const* t = spec.parse(s, error);

		if (error != No_Error)
			return t;

		if (!::isDelim(*t))
		{
			error = Invalid_Pawn_Attribute;
			return t;
		}

		s = ::skipSpaces(t);
	}

	int min(0), max(0);
	s = parseSignedRange(s, error, min, max);

	if (error != No_Error)
		return s;

	// mit einer Angabe Weiss minus Schwarz: nach dem Farbwechsel kehrt sich das
	// Vorzeichen um (wie :powerdifference); mit zweien ist es "erste minus
	// zweite", und beide wechseln die Farbe
	if (!two && transform::swapsColors())
	{
		int const Lo = -2147483647 - 1;
		int const Hi = 2147483647;
		int t = min;
		min = (max == Hi) ? Lo : -max;
		max = (t == Lo) ? Hi : -t;
	}

	m_boardMatchList.push_back(new cql::board::PawnCountDifference(first, second, two, spec, min, max));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


// Anzahl ("3", ">=2") oder Anteil (">50%") fuer :goodbishop
static char const*
parseBishopBound(char const* s, error::Type& error, cql::board::GoodBishop::Bound& bound)
{
	s = ::skipSpaces(s);

	char const* t = s;

	while (*t == '<' || *t == '>' || *t == '=')
		++t;
	while (::isdigit(*t))
		++t;

	if (*t == '%')
	{
		bound.percent = true;
		return ::parsePercentRange(s, error, bound.minPercent, bound.maxPercent);
	}

	bound.percent = false;
	return Position::parseUnsignedRange(s, error, bound.min, bound.max);
}


char const*
Position::parseGoodBishop(Match& match, char const* s, Error& error)
{
	Designator bishops;

	s = bishops.parse(s, error);

	if (error != No_Error)
		return s;

	if (!::onlyPieceType(bishops, db::piece::Bishop))
	{
		error = Invalid_Designator;
		return s;
	}

	cql::board::GoodBishop::Bound opponent, own;

	s = ::parseBishopBound(s, error, opponent);

	if (error != No_Error)
		return s;

	s = ::skipSpaces(s);

	if (*s != ':')
	{
		error = Range_Expected;
		return s;
	}

	s = ::parseBishopBound(s + 1, error, own);

	if (error != No_Error)
		return s;

	m_boardMatchList.push_back(new cql::board::GoodBishop(bishops, opponent, own));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


namespace {

// Ein Zug aus :line in langer Notation, zerlegt
struct LineMove
{
	LineMove() :sep('-'), check(0), ep(false), number(0), side(-1), color(-1) {}

	mstl::string	from;
	mstl::string	to;
	mstl::string	promote;
	char				sep;		// '-' oder 'x'
	int				check;	// 0, 1 "+", 2 "++", 3 "#"
	bool				ep;
	unsigned			number;	// Zugnummer, 0 ohne
	int				side;		// Seite der Zugnummer: 0 "N.", 1 "N..."
	int				color;	// Farbe der Figurenangabe, -1 offen
};

} // namespace


// Laenge einer Feldangabe am Anfang von p, 0 wenn dort keine steht: Linie
// ("a"-"h", "?") oder Linienliste in Klammern ("[ac]", "[a-c]"), gefolgt
// von Reihe ("1"-"8", "?") oder Reihenliste ("[45]", "[4-5]"); oder eine
// Feldmenge in Klammern ("[a3,c3]").
static unsigned
lineSquareLength(char const* p)
{
	char const* q = p;

	if (*q == '[')
	{
		char const* e = ::strchr(q, ']');

		if (!e)
			return 0;

		bool files = e > q + 1, squares = false;

		for (char const* r = q + 1; r < e; ++r)
		{
			if (::isdigit(*r) || *r == ',' || *r == '?')
				squares = true;
			else if (!(('a' <= *r && *r <= 'h') || *r == '-'))
				return 0;
		}

		if (squares)
			return e[1] ? 0 : e + 1 - p;	// "[a3,c3]"

		if (!files)
			return 0;

		q = e + 1;
	}
	else if (('a' <= *q && *q <= 'h') || *q == '?')
	{
		++q;
	}
	else
	{
		return 0;
	}

	if (::isdigit(*q) || *q == '?')
		return q + 1 - p;

	if (*q == '[')
	{
		char const* e = ::strchr(q, ']');

		if (!e || e == q + 1)
			return 0;

		for (char const* r = q + 1; r < e; ++r)
		{
			if (!(('1' <= *r && *r <= '8') || *r == '-'))
				return 0;
		}

		return e + 1 - p;
	}

	return 0;
}


// Ohne Figur steht nur ein Feld da ("e2", "?8", "[ac]3")
static bool
hasPiecePrefix(mstl::string const& part)
{
	return ::lineSquareLength(part.c_str()) != part.size();
}


// Linien- oder Reihenliste ausschreiben: "[a-c]" -> "abc"
static mstl::string
expandList(char const* p, char const* e)
{
	mstl::string result;

	for ( ; p < e; ++p)
	{
		if (p[1] == '-' && p + 2 < e)
		{
			for (char c = p[0]; c <= p[2]; ++c)
				result += c;

			p += 2;
		}
		else
		{
			result += *p;
		}
	}

	return result;
}


// Die Feldangabe der Hilfebeispiele ("Nb1-[ac]3", "B[bg]7") in die
// Schreibweise der Designatoren bringen ("[a3,c3]"); alles andere bleibt.
static mstl::string
squareDesignator(char const* p)
{
	unsigned n = ::lineSquareLength(p);

	if (n == 0 || (*p != '[' && p[1] != '['))
		return mstl::string(p);

	char const* e = p + n;

	if (*p == '[' && ::strchr(p, ']') + 1 == e)
		return mstl::string(p);	// schon "[a3,c3]"

	mstl::string files, ranks;
	char const* q;

	if (*p == '[')
	{
		q = ::strchr(p, ']');
		files = ::expandList(p + 1, q);
		++q;
	}
	else
	{
		files.assign(p, 1);
		q = p + 1;
	}

	if (*q == '[')
		ranks = ::expandList(q + 1, e - 1);
	else
		ranks.assign(q, 1);

	mstl::string result("[");

	for (unsigned i = 0; i < files.size(); ++i)
	{
		for (unsigned k = 0; k < ranks.size(); ++k)
		{
			if (result.size() > 1)
				result += ',';

			result += files[i];
			result += ranks[k];
		}
	}

	return result + "]";
}


// Figurenangabe samt Feld umschreiben
static mstl::string
pieceDesignator(mstl::string const& part)
{
	char const* p = part.c_str();
	char const* s = p;

	if (*s == '[')
	{
		if (::lineSquareLength(s) == part.size())
			return ::squareDesignator(s);

		s = ::strchr(s, ']') + 1;
	}
	else
	{
		++s;
	}

	return mstl::string(p, s - p) + ::squareDesignator(s);
}


// Farbe der Figurenangabe aus dem Text (nicht aus dem Designator: der ist
// unter :flipcolor schon umgefaerbt, die erzeugten Listen werden es noch
// einmal)
static int
pieceColor(mstl::string const& part)
{
	char const* p = part.c_str();
	char const* e = p + 1;

	if (*p == '[')
	{
		e = ::strchr(p, ']');

		if (!e)
			return -1;

		++p;
	}

	bool upper = false, lower = false;

	for ( ; p < e; ++p)
	{
		if (::strchr("KQRBNPAMI", *p))
			upper = true;
		else if (::strchr("kqrbnpami", *p))
			lower = true;
		else
			upper = lower = true;	// "?" oder "U": beide Farben
	}

	if (upper != lower)
		return upper ? 0 : 1;

	return -1;
}


static bool
parseLineMove(mstl::string const& m, LineMove& move)
{
	unsigned depth = 0;
	unsigned i = 0;

	for ( ; i < m.size(); ++i)
	{
		char c = m[i];

		if (c == '[')
			++depth;
		else if (c == ']')
			--depth;
		else if (depth == 0 && i > 0 && (c == '-' || c == 'x'))
			break;
	}

	if (i == 0 || i + 1 >= m.size())
		return false;

	move.from.assign(m.c_str(), i);
	move.sep = m[i];

	char const* r = m.c_str() + i + 1;
	char const* e = r;

	for (depth = 0; *e; ++e)
	{
		if (*e == '[')
			++depth;
		else if (*e == ']')
			--depth;
		else if (depth == 0 && (*e == '=' || *e == '+' || *e == '#'))
			break;
	}

	if (e == r)
		return false;

	move.to.assign(r, e - r);

	if (*e == '=')
	{
		char const* q = ++e;

		while (*e && *e != '+' && *e != '#')
			++e;

		if (e == q)
			return false;

		move.promote.assign(q, e - q);
	}

	if (::strcmp(e, "#") == 0)
		move.check = 3;
	else if (::strcmp(e, "++") == 0)
		move.check = 2;
	else if (::strcmp(e, "+") == 0)
		move.check = 1;
	else if (*e)
		return false;

	move.color = ::hasPiecePrefix(move.from) ? ::pieceColor(move.from) : -1;
	return true;
}


static db::piece::Type
linePieceType(char c)
{
	switch (::toupper(c))
	{
		case 'K': return db::piece::King;
		case 'Q': return db::piece::Queen;
		case 'R': return db::piece::Rook;
		case 'B': return db::piece::Bishop;
		case 'N': return db::piece::Knight;
	}

	return db::piece::Pawn;
}


// ":line*": jeder Zug eindeutig -- eine Figur, zwei Felder, beim Schlagen die
// geschlagene Figur; Schachzeichen nur im letzten Zug (Hilfe)
static bool
lineStarStep(LineMove const& move, bool last, bool implicitPawns, cql::board::LineStar::Step& step)
{
	static char const* Pieces = "KQRBNPkqrbnp";

	// ":line \"... *\"" laesst Bauernzuege ohne Figur zu (Hilfebeispiel
	// "e2-e4 e7-e6 d2-d4 d7-d5 *"), ":line*" verlangt die Figur ("(e2-e4
	// d7-d5)" ist dort ein Fehler)
	if (implicitPawns && move.from.size() == 2)
	{
		LineMove pawn(move);
		pawn.from = "P" + move.from;
		return lineStarStep(pawn, last, false, step);
	}

	if (move.from.size() != 3 || !::strchr(Pieces, move.from[0]))
		return false;

	mstl::string to(move.to);

	if (move.sep == 'x')
	{
		if (to.size() != 3 || !::strchr(Pieces, to[0]))
			return false;

		to.erase(mstl::string::size_type(0), mstl::string::size_type(1));
	}
	else if (to.size() != 2)
	{
		return false;
	}

	char const* f = move.from.c_str() + 1;

	if (	f[0] < 'a' || 'h' < f[0] || f[1] < '1' || '8' < f[1]
		|| to[0] < 'a' || 'h' < to[0] || to[1] < '1' || '8' < to[1])
	{
		return false;
	}

	if (move.check && !last)
		return false;

	step.from = db::Square((f[0] - 'a') + 8*(f[1] - '1'));
	step.to = db::Square((to[0] - 'a') + 8*(to[1] - '1'));
	step.piece = ::linePieceType(move.from[0]);
	step.captured = move.sep == 'x' ? ::linePieceType(move.to[0]) : db::piece::None;
	step.promoted = db::piece::Queen;

	if (!move.promote.empty())
	{
		switch (::toupper(move.promote[0]))
		{
			case 'Q': step.promoted = db::piece::Queen; break;
			case 'R': step.promoted = db::piece::Rook; break;
			case 'B': step.promoted = db::piece::Bishop; break;
			case 'N': step.promoted = db::piece::Knight; break;
			default: return false;
		}

		if (move.promote.size() != 1)
			return false;
	}

	return true;
}


// ":line" und ":line*" (seit 26.12.12-b12). ":line" wird in eine
// :sequence uebersetzt, ein Zug je Stellung: ":movefrom", ":moveto", dazu
// Umwandlung, en passant und Schachzeichen. Folgen zwei Zuege derselben
// Farbe aufeinander, liegt dazwischen ein beliebiger Gegenzug (Hilfe:
// Damentreppe "Qa2-b2+ Qb2-b3+ ..."). Bauernzuege ohne Figur bekommen die
// Farbe aus dem Wechsel. Die erzeugten Listen werden wie eingegebene
// gelesen und folgen damit auch den Transformationen.
char const*
Position::parseLine(Match& match, char const* s, Error& error)
{
	char const* start = s;
	bool star = false;
	bool keywordStar = false;

	if (*s == '*')
	{
		star = keywordStar = true;
		s = ::skipSpaces(s + 1);
	}

	char close;

	if (*s == '"')
		close = '"';
	else if (*s == '(')
		close = ')';
	else
	{
		error = Double_Quote_Expected;
		return s;
	}

	char const* e = ::strchr(s + 1, close);

	if (!e)
	{
		error = close == '"' ? Unterminated_String : Right_Parenthesis_Expected;
		return s;
	}

	mstl::string text(s + 1, e - s - 1);
	char const* end = e + 1;

	mstl::vector<LineMove> moves;
	unsigned pendingNumber = 0;
	int pendingSide = -1;

	for (char const* p = text.c_str(); *p; )
	{
		while (::isspace(*p))
			++p;

		if (!*p)
			break;

		char const* q = p;

		while (*q && !::isspace(*q))
			++q;

		mstl::string token(p, q - p);
		p = q;

		if (token == "*")
		{
			while (::isspace(*p))
				++p;

			if (*p)
			{
				error = Invalid_Line_Move;
				return start;
			}

			star = true;
			continue;
		}

		if (token == "e.p.")
		{
			if (moves.empty())
			{
				error = Invalid_Line_Move;
				return start;
			}

			moves.back().ep = true;
			continue;
		}

		char const* t = token.c_str();

		if (::isdigit(*t))
		{
			char* n;
			unsigned number = ::strtoul(t, &n, 10);

			if (*n != '.' || number == 0)
			{
				error = Invalid_Line_Move;
				return start;
			}

			pendingNumber = number;
			pendingSide = ::strncmp(n, "...", 3) == 0 ? 1 : 0;
			t = n + (pendingSide ? 3 : 1);

			if (!*t)
				continue;
		}

		LineMove move;

		if (!::parseLineMove(mstl::string(t), move))
		{
			error = Invalid_Line_Move;
			return start;
		}

		move.number = pendingNumber;
		move.side = pendingSide;
		pendingNumber = 0;
		pendingSide = -1;
		moves.push_back(move);
	}

	if (moves.empty() || pendingNumber)
	{
		error = Invalid_Line_Move;
		return start;
	}

	if (star)
	{
		// Transformationen sind mit :line* nicht erlaubt (Hilfe); die Kopie
		// fuer eine Transformation wird unter ihr gelesen
		if (transform::active())
		{
			error = Ambiguous_Line_Move;
			return start;
		}

		cql::board::LineStar::Steps steps;

		for (unsigned i = 0; i < moves.size(); ++i)
		{
			cql::board::LineStar::Step step;

			if (!::lineStarStep(moves[i], i + 1 == moves.size(), !keywordStar, step))
			{
				error = Ambiguous_Line_Move;
				return start;
			}

			steps.push_back(step);
		}

		m_boardMatchList.push_back(new cql::board::LineStar(steps));
		match.m_isStandard = false;
		match.m_sections |= Match::Section_Positions;
		return end;
	}

	match.m_sections |= Match::Section_Sequence;	// :line ist eine Folge
	mstl::auto_ptr<cql::board::Sequence> seq(new cql::board::Sequence);

	int expected = moves[0].side >= 0 ? moves[0].side : (moves[0].color >= 0 ? moves[0].color : 0);
	unsigned lastNumber = 0;

	for (unsigned i = 0; i < moves.size(); ++i)
	{
		LineMove const& m = moves[i];

		if (m.side >= 0)
		{
			unsigned ply = 2*m.number + m.side;

			// Zugnummern streng aufsteigend (Hilfe); die Farbe muss passen
			if (ply <= lastNumber || (m.color >= 0 && m.color != m.side))
			{
				error = Invalid_Line_Move;
				return start;
			}

			lastNumber = ply;
			expected = m.side;
		}
		else if (m.color >= 0 && m.color != expected)
		{
			// beliebiger Gegenzug dazwischen
			char const* t = ::openPosition("(position)", error);
			seq->pushBack().parse(match, t, error);
			expected = m.color;
		}

		int color = m.color >= 0 ? m.color : expected;

		mstl::string from;

		// ohne Figur ein Bauer der erwarteten Farbe
		if (!::hasPiecePrefix(m.from))
			from = (color == 0 ? "P" : "p") + ::squareDesignator(m.from.c_str());
		else
			from = ::pieceDesignator(m.from);

		mstl::string to;

		if (::hasPiecePrefix(m.to))
		{
			if (m.sep == '-' || m.ep)
			{
				error = Invalid_Line_Move;	// "e2-Ne4" (Hilfe)
				return start;
			}

			to = ::pieceDesignator(m.to);
		}
		else if (m.sep == '-')
		{
			if (m.ep)
			{
				error = Invalid_Line_Move;
				return start;
			}

			to = "." + ::squareDesignator(m.to.c_str());
		}
		else if (m.ep)
		{
			// :moveto sieht bei en passant den geschlagenen Bauern
			to = (color == 0 ? "p" : "P") + ::squareDesignator(m.to.c_str());
		}
		else
		{
			to = (m.color < 0 && m.from[0] == '[' ? mstl::string("[Aa]") : mstl::string(color == 0 ? "a" : "A"));
			to += ::squareDesignator(m.to.c_str());
		}

		mstl::string list("(position");

		if (m.side >= 0)
		{
			char buf[32];
			::snprintf(buf, sizeof(buf), " :movenumber %u %s", m.number, m.side ? ":btm" : ":wtm");
			list += buf;
		}

		list += " :movefrom ";
		list += from;
		list += " :moveto ";
		list += to;

		if (!m.promote.empty())
		{
			mstl::string promote(m.promote);

			if (promote.size() == 1)
				promote[0] = color == 0 ? ::toupper(promote[0]) : ::tolower(promote[0]);

			list += " :promote ";
			list += promote;
		}

		if (m.ep)
			list += " :enpassant";
		else if (m.sep == 'x')
			list += " :noenpassant";	// "d5xe6" schliesst en passant aus (Hilfe)

		switch (m.check)
		{
			case 1: list += " :ischeck"; break;
			case 2: list += " :isdoublecheck"; break;
			case 3: list += " :ismate"; break;
		}

		list += ")";

		char const* t = ::openPosition(list.c_str(), error);

		if (error == No_Error)
			seq->pushBack().parse(match, t, error);

		if (error != No_Error)
		{
			error = Invalid_Line_Move;
			return start;
		}

		expected = color ^ 1;
	}

	m_boardMatchList.push_back(seq.release());
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return end;
}


char const*
Position::parsePowerDifference(Match& match, char const* s, Error& error)
{
	Designator designator;

	s = designator.parse(s, error);

	if (error == No_Error)
	{
		int min(0), max(0); // prevent compiler warnings
		s = parseSignedRange(s, error, min, max);
		// Weiss minus Schwarz: nach dem Farbwechsel kehrt sich das Vorzeichen um
		if (transform::swapsColors())
		{
			// offene Grenzen (INT_MIN/INT_MAX) bleiben offen; -INT_MIN liefe ueber
			int const Lo = -2147483647 - 1;
			int const Hi = 2147483647;
			int t = min;
			min = (max == Hi) ? Lo : -max;
			max = (t == Lo) ? Hi : -t;
		}
		m_boardMatchList.push_back(new cql::board::PowerDifference(designator, min, max));
	}

	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parsePreceding(Match& match, char const* s, Error& error)
{
	// ":cut (position :preceding ...)": trifft die Teilliste, endet die
	// Suche mit negativem Ergebnis, vor allen anderen Bedingungen (Hilfe zu
	// :cut; seit 26.12.15, vorher "nicht umgesetzt"). Ausserhalb einer
	// :cut-Teilliste ohne Bedeutung, darum abgewiesen.
	if (g_cutDepth == 0)
	{
		error = Keyword_Not_Implemented;
		return s;
	}

	m_preceding = true;
	return s;
}


char const*
Position::parsePreTransformMatchCount(Match& match, char const* s, Error& error)
{
	m_pretransform = true;
	return parseMatchCount(match, s, error);
}


char const*
Position::parsePreTransformRepetitionCount(Match& match, char const* s, Error& error)
{
	m_pretransform = true;
	return parseRepetitionCount(match, s, error);
}


char const*
Position::parseRepetitionCount(Match& match, char const* s, Error& error)
{
	m_hasMatchCount = true;
	m_countRepetition = true;
	return parseUnsignedRange(s, error, m_minMatchCount, m_maxMatchCount);
}


char const*
Position::parsePromote(Match& match, char const* s, Error& error)
{
	s = ::skipSpaces(s);

	// "[]": der Zug ist keine Umwandlung (Hilfe); bis 26.12.12
	// Empty_Piece_Designator
	if (s[0] == '[' && s[1] == ']' && ::isDelim(s[2]))
	{
		m_moveMatchList.push_back(new cql::move::Promote);
		match.m_sections |= Match::Section_Moves;
		return s + 2;
	}

	Designator designator;
	char const* t = designator.parse(s, error);

	if (error == No_Error)
	{
		// Abgewiesen wird nur eine Angabe ganz ausserhalb der Grundreihen;
		// ohne Feld ("[RBN]") gilt jedes Feld, bis 26.12.12 wurde auch das
		// abgewiesen (Invalid_Promotion_Ranks)
		uint64_t all		= designator.pieces(White) | designator.pieces(Black);
		uint64_t pieces	= all & (db::board::RankMask1 | db::board::RankMask8);

		if (all && !pieces)
		{
			error = Invalid_Promotion_Ranks;
		}
		else
		{
			m_moveMatchList.push_back(new cql::move::Promote(designator));
			s = t;
		}
	}

	match.m_sections |= Match::Section_Moves;
	return s;
}


char const*
Position::parseRay(Match& match, char const* s, Error& error, cql::board::MatchRay* ray)
{
	mstl::auto_ptr<cql::board::MatchRay> rayp(ray);

	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	// Bis 26.12.12 blieb der Leser an der Klammer stehen, und die Bedingung
	// unten war verkehrt: eine gelesene Angabe beendete die Liste, eine
	// fehlerhafte wurde aufgenommen und die Schleife lief ohne Ende weiter.
	s = ::skipSpaces(s + 1);

	while (*s != ')')
	{
		if (*s == '\0')
		{
			error = Right_Parenthesis_Expected;
			return s;
		}

		Designator designator;
		s = designator.parse(s, error);

		if (error != No_Error)
			return s;

		rayp->add(designator);
		s = ::skipSpaces(s);
	}

	s = ::skipSpaces(s + 1);

	if (::isdigit(*s) || *s == '<' || *s == '>')
	{
		s = parseUnsignedRange(s, error, rayp->m_min, rayp->m_max);

		if (error != No_Error)
			return s;
	}

	m_boardMatchList.push_back(rayp.release());
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseRay(Match& match, char const* s, Error& error)
{
	return parseRay(match, s, error, new cql::board::Ray);
}


char const*
Position::parseRayAttack(Match& match, char const* s, Error& error)
{
	return parseRay(match, s, error, new cql::board::RayAttack);
}


char const*
Position::parseRayDiagonal(Match& match, char const* s, Error& error)
{
	return parseRay(match, s, error, new cql::board::RayDiagonal);
}


char const*
Position::parseRayHorizontal(Match& match, char const* s, Error& error)
{
	return parseRay(match, s, error, new cql::board::RayHorizontal);
}


char const*
Position::parseRayOrthogonal(Match& match, char const* s, Error& error)
{
	return parseRay(match, s, error, new cql::board::RayOrthogonal);
}


char const*
Position::parseRayVertical(Match& match, char const* s, Error& error)
{
	return parseRay(match, s, error, new cql::board::RayVertical);
}


char const*
Position::parseRelation(Match& match, char const* s, Error& error)
{
	if (m_relation == 0)
		m_relation = new Relation;

	// ohne den Abschnitt laeuft der Treiber nicht ueber die Stellungen: bis
	// 26.12.12-b12 traf "(position :relation ())" deshalb jede Partie
	match.m_sections |= Match::Section_Positions;
	match.m_isStandard = false;
	match.m_hasRelation = true;
	return m_relation->parse(s, error);
}


char const*
Position::parseRepetition(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::Repetition);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseReset(Match& match, char const* s, Error& error)
{
	// ":reset name" (seit 26.12.15, vorher "nicht umgesetzt")
	mstl::string name;
	s = ::parseAccumulatorName(s, error, name);

	if (error != No_Error)
		return s;

	m_resetAccumulator = ::accumulatorIndex(name);
	match.m_isStandard = false;
	return s;
}


char const*
Position::parseResult(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseResult(s, error), error);
}


char const*
Position::parseSequence(Match& match, char const* s, Error& error)
{
	mstl::auto_ptr<cql::board::Sequence> seq(new cql::board::Sequence);
	// Folgen sehen voraus: der Treiber legt die Stellungen vorab an
	match.m_sections |= Match::Section_Sequence | Match::Section_Positions;
	s = ::parseSequence(*seq, match, s, error);
	if (error == No_Error)
		m_boardMatchList.push_back(seq.release());
	return s;
}


char const*
Position::parseShift(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Shift_Both);
}


char const*
Position::parseShiftDiagonal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Shift_Diagonal);
}


char const*
Position::parseShiftHorizontal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Shift_Horizontal);
}


char const*
Position::parseShiftMainDiagonal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Shift_Main_Diagonal);
}


char const*
Position::parseShiftOffDiagonal(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Shift_Off_Diagonal);
}


char const*
Position::parseShiftVertical(Match& match, char const* s, Error& error)
{
	return setTransformation(s, transformation::Shift_Vertical);
}


char const*
Position::parseStalemate(Match& match, char const* s, Error& error)
{
	if (m_finalState == 0)
		m_finalState = new cql::board::State;

	m_finalState->add(Board::Stalemate);
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseSumRange(Match& match, char const* s, Error& error)
{
	mstl::string name;
	s = ::parseAccumulatorName(s, error, name);

	if (error != No_Error)
		return s;

	SumRange range;
	range.index = ::accumulatorIndex(name);
	s = parseUnsignedRange(::skipSpaces(s), error, range.min, range.max);

	if (error != No_Error)
		return s;

	m_sumRanges.push_back(range);
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


// ":tagmatch name designator" (seit 26.12.15; vorher Keyword_Not_Implemented)
char const*
Position::parseTagMatch(Match& match, char const* s, Error& error)
{
	s = ::skipSpaces(s);

	char const* e = s;

	while (::isalnum(*e) || *e == '_')
		++e;

	if (e == s || Designator::findTag(s, e) < 0)
	{
		error = Invalid_Tag_Name;
		return s;
	}

	mstl::string name("$");
	name.append(s, e - s);

	Designator tagged;
	tagged.parse(name.c_str(), error);
	M_ASSERT(error == No_Error);
	tagged.finish();

	Designator designator;
	s = designator.parse(::skipSpaces(e), error);

	if (error != No_Error)
		return s;

	designator.finish();
	return addBoardMatch(match, s, new cql::board::TagMatch(tagged, designator));
}


char const*
Position::parseTerminal(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::PositionFlag(flags::IsFinalPosition));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseVariant(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseVariant(s, error), error);
}


char const*
Position::parseVariations(Match& match, char const* s, Error& error)
{
	// Seit 26.12.19-b18 laeuft der Treiber dann auch durch die Varianten
	// (Section_Variations); jede aeussere Stellungsliste entscheidet in
	// Match::match selbst, ob sie eine Variantenstellung sieht. Bis b13 setzten
	// beide Schluessel ein Feld, das niemand las, bis b17 wurden sie abgewiesen.
	m_variations = true;
	match.m_sections |= Match::Section_Variations;
	return s;
}


char const*
Position::parseVariationsOnly(Match& match, char const* s, Error& error)
{
	m_variationsOnly = true;	// siehe parseVariations
	match.m_sections |= Match::Section_Variations;
	return s;
}


char const*
Position::parseWhiteCannotWin(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::CannotWin(transform::swapsColors() ? color::Black : color::White));
	match.m_isStandard = false;
	match.m_sections |= Match::Section_Positions;
	return s;
}


char const*
Position::parseWhiteElo(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseWhiteElo(s, error), error);
}


char const*
Position::parseWhiteRating(Match& match, char const* s, Error& error)
{
	return adopt(match, match.parseWhiteRating(s, error), error);
}


char const*
Position::parseWhiteToMove(Match& match, char const* s, Error& error)
{
	m_boardMatchList.push_back(new cql::board::ToMove(transform::swapsColors() ? Black : White));
	return s;
}


Position*
Position::makeLogicalAnd(Match& match, char const*& s, Error& error)
{
	mstl::auto_ptr<Position> pos(new Position);
	s = pos->parseAnd(match, s, error);
	return pos.release();
}


Position*
Position::makeLogicalOr(Match& match, char const*& s, Error& error)
{
	mstl::auto_ptr<Position> pos(new Position);
	s = pos->parseOr(match, s, error);
	return pos.release();
}


// Ein Schluesselwort ab ":" samt Argumenten; liefert die Stelle dahinter.
char const*
Position::parseKeyword(Match& match, char const* s, Error& error)
{
	typedef PosPair Pair;

	static Pair const Trampolin[] =
	{
		Pair("accumulate",					&Position::parseAccumulate),
		Pair("and",								&Position::parseAnd),
		Pair("attackcount",					&Position::parseAttackCount),
		Pair("blackcannotwin",				&Position::parseBlackCannotWin),
 		Pair("blackelo",						&Position::parseBlackElo),
 		Pair("blackrating",					&Position::parseBlackRating),
		Pair("btm",								&Position::parseBlackToMove),
		Pair("captureforced",				&Position::parseCaptureForced),
		Pair("castling",						&Position::parseCastling),
		Pair("check",							&Position::parseCheck),
		Pair("checkcount",					&Position::parseCheckCount),
		Pair("cond",								&Position::parseCond),
		Pair("contactcheck",					&Position::parseContactCheck),
		// bis 26.12.12 vor "check": die Tabelle wird binaer durchsucht
		Pair("cut",								&Position::parseCut),
		Pair("doublecheck",					&Position::parseDoubleCheck),
	 	Pair("elo",								&Position::parseElo),
		Pair("endgame",						&Position::parseEndGame),
		Pair("endgameevaluation",			&Position::parseNotImplemented),
		Pair("endmost",						&Position::parseEndmost),
		Pair("enpassant",						&Position::parseEnPassant),
		Pair("evaluation",					&Position::parseEvaluation),
		Pair("exchangeevaluation",			&Position::parseExchangeEvaluation),
		Pair("exclude",						&Position::parseExclude),
		Pair("fen",								&Position::parseFen),
		Pair("fiftymoverule",				&Position::parseFiftyMoveRule),
		Pair("fivefoldrepetition",			&Position::parseFivefoldRepetition),
		Pair("flip",							&Position::parseFlipDihedral),
		Pair("flipcolor",						&Position::parseFlipColor),
		Pair("flipdiagonal",					&Position::parseFlipDiagonal),
		Pair("flipdihedral",					&Position::parseFlipDihedral),
		Pair("fliphorizontal",				&Position::parseFlipHorizontal),
		Pair("flipoffdiagonal",				&Position::parseFlipOffDiagonal),
		Pair("flipvertical",					&Position::parseFlipVertical),
		Pair("following",						&Position::parseFollowing),
		Pair("forced",							&Position::parseForced),
		Pair("gameisover",					&Position::parseGameIsOver),
		Pair("gappedsequence",				&Position::parseGappedSequence),
		Pair("goodbishop",						&Position::parseGoodBishop),
		Pair("halfmoveclock",				&Position::parseHalfmoveClock),
		Pair("halfmoveclocklimit",			&Position::parseHalfmoveClockLimit),
		Pair("halfmovenumber",				&Position::parseHalfmoveNumber),
		Pair("initial",						&Position::parseInitial),
		Pair("inside",							&Position::parseInside),
		Pair("insidevariation",				&Position::parseInsideVariation),
		Pair("iscastling",					&Position::parseIsCastling),
		Pair("ischeck",						&Position::parseIsCheck),
		Pair("iscontactcheck",				&Position::parseIsContactCheck),
		Pair("isdoublecheck",				&Position::parseIsDoubleCheck),
		Pair("isillegal",						&Position::parseIsIllegal),
		Pair("isinvalid",						&Position::parseIsInvalid),
		Pair("ismate",							&Position::parseIsMate),
		Pair("isnull",							&Position::parseIsNull),
		Pair("isstalemate",					&Position::parseIsStalemate),
		Pair("line",								&Position::parseLine),
		Pair("losing",							&Position::parseLosing),
		Pair("markall",						&Position::parseMarkAll),
		Pair("matchconsecutive",				&Position::parseMatchConsecutive),
		Pair("matchcount",					&Position::parseMatchCount),
		Pair("mate",							&Position::parseMate),
		Pair("matingmaterial",				&Position::parseMatingMaterial),
		Pair("maxswapevaluation",			&Position::parseMaxSwapEvaluation),
		Pair("moveevaluation",				&Position::parseNotImplemented),
		Pair("movefrom",						&Position::parseMoveFrom),
		Pair("movenumber",					&Position::parseMoveNumber),
		Pair("moveto",							&Position::parseMoveTo),
		Pair("mustcapture",					&Position::parseMustCapture),
		Pair("noannotate",					&Position::parseNoAnnotate),
		Pair("nocastling",					&Position::parseNoCastling),
		Pair("nocheck",						&Position::parseNoCheck),
		Pair("nocontactcheck",				&Position::parseNoContactCheck),
		Pair("nodoublecheck",				&Position::parseNoDoubleCheck),
		Pair("noendgame",						&Position::parseNoEndGame),
		Pair("noenpassant",					&Position::parseNoEnpassant),
		Pair("nomate",							&Position::parseNoMate),
		Pair("nomatingmaterial",			&Position::parseNoMatingMaterial),
		Pair("nostalemate",					&Position::parseNoStalemate),
		Pair("not",								&Position::parseNot),
		Pair("opposition",					&Position::parseOpposition),
		Pair("or",								&Position::parseOr),
		Pair("pawncount",						&Position::parsePawnCount),
		Pair("pawncountdifference",			&Position::parsePawnCountDifference),
		Pair("piececount",					&Position::parsePieceCount),
		Pair("piecedrop",						&Position::parsePieceDrop),
		Pair("power",							&Position::parsePower),
		Pair("powerdifference",				&Position::parsePowerDifference),
		Pair("preceding",						&Position::parsePreceding),
		Pair("pretransformmatchcount",	&Position::parsePreTransformMatchCount),
		Pair("pretransformrepetitioncount",	&Position::parsePreTransformRepetitionCount),
		Pair("promote",						&Position::parsePromote),
		Pair("ray",								&Position::parseRay),
		Pair("rayattack",						&Position::parseRayAttack),
		Pair("raydiagonal",					&Position::parseRayDiagonal),
		Pair("rayhorizontal",				&Position::parseRayHorizontal),
		Pair("rayorthogonal",				&Position::parseRayOrthogonal),
		Pair("rayvertical",					&Position::parseRayVertical),
		Pair("relation",						&Position::parseRelation),
		Pair("repetition",					&Position::parseRepetition),
		Pair("repetitioncount",				&Position::parseRepetitionCount),
		Pair("reset",							&Position::parseReset),
 		Pair("result",							&Position::parseResult),
		Pair("sequence",						&Position::parseSequence),
		Pair("shift",							&Position::parseShift),
		Pair("shiftdiagonal",				&Position::parseShiftDiagonal),
		Pair("shifthorizontal",				&Position::parseShiftHorizontal),
		Pair("shiftmaindiagonal",			&Position::parseShiftMainDiagonal),
		Pair("shiftoffdiagonal",			&Position::parseShiftOffDiagonal),
		Pair("shiftvertical",				&Position::parseShiftVertical),
		Pair("stalemate",						&Position::parseStalemate),
		Pair("sumrange",						&Position::parseSumRange),
		Pair("tagmatch",						&Position::parseTagMatch),
		Pair("takeslastpiece",				&Position::parseTakesLastPiece),
		Pair("terminal",						&Position::parseTerminal),
		Pair("threefoldrepetition",		&Position::parseThreefoldRepetition),
		Pair("variant",						&Position::parseVariant),
		Pair("variations",					&Position::parseVariations),
		Pair("variationsonly",				&Position::parseVariationsOnly),
		Pair("whitecannotwin",				&Position::parseWhiteCannotWin),
 		Pair("whiteelo",						&Position::parseWhiteElo),
 		Pair("whiterating",					&Position::parseWhiteRating),
		Pair("wtm",								&Position::parseWhiteToMove),
		Pair("xor",								&Position::parseXor),
	};

	M_ASSERT(*s == ':');

	mstl::string key(s + 1, ::lengthOfKeyword(s + 1));
	Pair const* p = mstl::binary_search(Trampolin, Trampolin + U_NUMBER_OF(Trampolin), key);

	if (p == Trampolin + U_NUMBER_OF(Trampolin))
	{
		error = Invalid_Keyword;
		return s;
	}

	char const* t = (this->*p->func)(match, ::skipSpaces(s + key.size() + 1), error);

	if (error == No_Error && !match.m_isStandard)
		match.m_ranges.push_back(mstl::make_pair(s, t));

	return t;
}


char const*
Position::parse(Match& match, char const* s, Error& error)
{
	char const* start = s;
	error = No_Error;

	for (;;)
	{
		match.m_isStandard = true;
		s = ::skipSpaces(s);

		if (*s == ')')
		{
			// Ende der eigenen Liste; eine leere Liste trifft jede Stellung
			s += 1;
			break;
		}

		if (*s == '\0')
		{
			error = Right_Parenthesis_Expected;
			return s;
		}

		if (*s == ':')
		{
			char const* t = parseKeyword(match, s, error);

			if (error != No_Error)
				return t;

			s = t;
		}
		else if (*s == '!' && s[1] == ':')
		{
			// "!:schluessel" (CQL-S): das Schluesselwort als eigene, verneinte
			// Stellungsliste -- bis 26.12.12 hielt der Leser "!" fuer eine
			// Figurenangabe (Invalid_Square_Designator)
			mstl::auto_ptr<Position> neg(new Position);
			char const* t = neg->parseKeyword(match, s + 1, error);

			if (error != No_Error)
				return t;

			neg->toggleNot();
			m_positionList.push_back(neg.release());
			match.m_sections |= Match::Section_Positions;
			s = t;
		}
		else
		{
			Designator designator;
			s = designator.parse(s, error);
			if (error != No_Error)
				return s;
			// in einer transformierten Kopie vom Brett geschoben: die Kopie
			// kann nie treffen
			if (transform::active() && designator.isVoid())
				m_dead = true;
			m_designators->add(designator);
			match.m_sections |= Match::Section_Positions;
		}
	}

	if (!match.m_ranges.empty())
		match.m_isStandard = false;

	// :pattern: erlaubt sind die Felder der Designatoren dieser Liste
	if (m_relation)
		m_relation->setPattern(m_designators->squares());

	if (m_transformations && !m_isCopy)
	{
		expand(match, start, error);

		if (error != No_Error)
			return s;
	}

	return s;
}


char const*
Position::setTransformation(char const* s, unsigned keywords)
{
	m_transformations |= keywords;
	m_lastTransformation = keywords;
	return s;
}


// Jede Transformation der Schluessel liest die Liste ab "s" noch einmal ein,
// mit der Transformation im Kontext (cql_transform.h). Enthaltene Listen
// falten ihre eigenen Transformationen dabei selbst aus und erben die
// aeussere -- so ergibt sich die Hintereinanderausfuehrung.
void
Position::expand(Match& match, char const* s, Error& error)
{
	transform::List list;
	transform::enumerate(m_transformations, list);

	for (unsigned i = 0; i < list.size(); ++i)
	{
		transform::Scope scope(list[i]);
		mstl::auto_ptr<Position> copy(new Position);

		copy->m_isCopy = true;
		copy->m_dx = list[i].dx;
		copy->m_dy = list[i].dy;
		copy->m_dihedral = list[i].dihedral;
		copy->m_flipped = list[i].color;
		copy->parse(match, s, error);

		if (error != No_Error)
			return;

		if (!copy->m_dead)
			m_transformed.push_back(copy.release());
	}
}


void
Position::reset()
{
	if (m_relation)
		m_relation->reset();

	m_matchCount = 0;
	m_run = 0;
	m_maxRun = 0;

	PositionList::iterator i = m_positionList.begin();
	PositionList::iterator e = m_positionList.end();

	for ( ; i != e; ++i)
		(*i)->reset();

	for (BoardMatchList::iterator k = m_boardMatchList.begin(); k != m_boardMatchList.end(); ++k)
		(*k)->reset();

	for (unsigned k = 0; k < m_transformed.size(); ++k)
		m_transformed[k]->reset();

	if (m_cutExpression)
		m_cutExpression->reset();
	if (m_excludeExpression)
		m_excludeExpression->reset();
}


void
Position::finish(Match& match)
{
	// Transformationen werden seit 26.12.12-b5 beim Einlesen ausgefaltet
	// (expand); hier bleibt nichts zu tun.
}


// Bereichsangabe nach CQL-Range-Specifiers: eine Zahl, zwei Zahlen, eine Zahl
// mit vorangestelltem Vergleich (< <= > >=), "*" (beliebig) oder "-" bzw. ein
// Gedankenstrich (leer, als min > max). Bis 26.12.12 waren genau zwei Zahlen
// Pflicht -- jede Angabe wie ":elo 2500" oder ":piececount R 2" wurde
// abgewiesen.
namespace {

enum { Op_None, Op_Less, Op_LessEqual, Op_Greater, Op_GreaterEqual };

char const*
rangeOperator(char const* s, int& op)
{
	op = Op_None;

	if (s[0] == '<')
		op = (s[1] == '=') ? Op_LessEqual : Op_Less;
	else if (s[0] == '>')
		op = (s[1] == '=') ? Op_GreaterEqual : Op_Greater;
	else
		return s;

	return s + ((op == Op_LessEqual || op == Op_GreaterEqual) ? 2 : 1);
}


// Laenge eines alleinstehenden "-" oder Gedankenstrichs (UTF-8), sonst 0
unsigned
emptyRange(char const* s)
{
	if (s[0] == '-' && ::isDelim(s[1]))
		return 1;
	if (s[0] == '\xe2' && s[1] == '\x80' && s[2] == '\x93' && ::isDelim(s[3]))
		return 3;
	return 0;
}


// Steht an s eine alleinstehende (vorzeichenbehaftete) Zahl?
bool
isNumber(char const* s, bool sign)
{
	if (sign && (*s == '-' || *s == '+'))
		++s;

	if (!::isdigit(*s))
		return false;

	while (::isdigit(*s))
		++s;

	return ::isDelim(*s);
}

} // namespace


char const*
Position::parseUnsignedRange(char const* s, Error& error, unsigned& min, unsigned& max)
{
	s = ::skipSpaces(s);	// Aufrufer reichen die Stelle hinter einer Figurenangabe

	if (*s == '*' && ::isDelim(s[1]))
	{
		min = 0;
		max = unsigned(-1);
		return s + 1;
	}

	if (unsigned n = ::emptyRange(s))
	{
		min = 1;
		max = 0;
		return s + n;
	}

	int op;
	char const* t = ::rangeOperator(s, op);

	if (!::isNumber(t, false))
	{
		error = Positive_Integer_Expected;
		return t;
	}

	char* e;
	unsigned v = ::strtoul(t, &e, 10);

	switch (op)
	{
		case Op_Less:
			if (v == 0) { min = 1; max = 0; }
			else { min = 0; max = v - 1; }
			return e;

		case Op_LessEqual:		min = 0; max = v; return e;
		case Op_Greater:			min = v + 1; max = unsigned(-1); return e;
		case Op_GreaterEqual:	min = v; max = unsigned(-1); return e;
	}

	min = max = v;
	t = ::skipSpaces(e);

	if (::isNumber(t, false))
	{
		max = ::strtoul(t, &e, 10);

		if (min > max)
			mstl::swap(min, max);
	}
	else if (::strncmp(t, "unlimited", 9) == 0 && ::isDelim(t[9]))
	{
		// "16 unlimited" (CQL-Standard, Hilfebeispiele); bis 26.12.12 unbekannt
		max = unsigned(-1);
		return t + 9;
	}

	return e;
}


char const*
Position::parseSignedRange(char const* s, Error& error, int& min, int& max)
{
	s = ::skipSpaces(s);

	int const MinInt = -2147483647 - 1;
	int const MaxInt = 2147483647;

	if (*s == '*' && ::isDelim(s[1]))
	{
		min = MinInt;
		max = MaxInt;
		return s + 1;
	}

	if (unsigned n = ::emptyRange(s))
	{
		min = 1;
		max = 0;
		return s + n;
	}

	int op;
	char const* t = ::rangeOperator(s, op);

	if (!::isNumber(t, true))
	{
		error = Integer_Expected;
		return t;
	}

	char* e;
	int v = ::strtol(t, &e, 10);

	switch (op)
	{
		case Op_Less:				min = MinInt; max = v - 1; return e;
		case Op_LessEqual:		min = MinInt; max = v; return e;
		case Op_Greater:			min = v + 1; max = MaxInt; return e;
		case Op_GreaterEqual:	min = v; max = MaxInt; return e;
	}

	min = max = v;
	t = ::skipSpaces(e);

	if (::isNumber(t, true))
	{
		max = ::strtol(t, &e, 10);

		if (min > max)
			mstl::swap(min, max);
	}

	return e;
}

// vi:set ts=3 sw=3:
