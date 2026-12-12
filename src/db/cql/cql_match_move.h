// ======================================================================
// Author : $Author$
// Version: $Revision: 1449 $
// Date   : $Date: 2017-12-06 13:17:54 +0000 (Wed, 06 Dec 2017) $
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

#ifndef _cql_match_move_included
#define _cql_match_move_included

#include "cql_designator.h"
#include "cql_engine.h"

namespace db { class Move; }
namespace db { class Board; }

namespace cql {

namespace move {

class Match
{
public:

	typedef db::Board Board;
	typedef db::Move Move;
	typedef db::variant::Type Variant;

	virtual ~Match() = 0;
	virtual bool match(Board const& board, Move const& move, Variant variant) = 0;
};


struct EnPassant : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


struct NoEnPassant : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


// :ischeck -- der Zug gibt Schach; mit Bereich zusaetzlich die Zahl der
// Schachgebote der ziehenden Seite einschliesslich dieses Zuges
struct IsCheck : public Match
{
	IsCheck(unsigned min = 1, unsigned max = unsigned(-1)) :m_min(min), m_max(max) {}
	bool match(Board const& board, Move const& move, Variant variant) override;
	unsigned m_min;
	unsigned m_max;
};


// Zustand der Stellung nach dem Zug (Board::Checkmate, Stalemate,
// DoubleCheck): :ismate, :isstalemate, :isdoublecheck (seit 26.12.12)
struct IsState : public Match
{
	IsState(unsigned state) :m_state(state) {}
	bool match(Board const& board, Move const& move, Variant variant) override;
	unsigned m_state;
};


// :iscontactcheck -- der Zug gibt Kontaktschach
struct IsContactCheck : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


// :isnull, :isillegal, :isinvalid -- Merkmale des Zuges selbst
struct IsNull : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};

struct IsIllegal : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};

struct IsInvalid : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


// :forced -- es gab keinen anderen legalen Zug
struct Forced : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


// Antichess: :captureforced -- der Zug schlaegt, weil geschlagen werden
// musste; :takeslastpiece -- der Zug schlaegt die letzte gegnerische Figur
struct CaptureForced : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};

struct TakesLastPiece : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


struct IsCastling : public Match
{
	// castling::Rights der zugelassenen Seiten; 0 = jede Rochade
	IsCastling(unsigned sides = 0) :m_sides(sides) {}
	bool match(Board const& board, Move const& move, Variant variant) override;
	unsigned m_sides;
};


struct NoCastling : public Match
{
	bool match(Board const& board, Move const& move, Variant variant) override;
};


class ExchangeEvaluation : public Match
{
public:

	ExchangeEvaluation(int min, int max);

	bool match(Board const& board, Move const& move, Variant variant) override;

private:

	int m_minScore;
	int m_maxScore;
};


class MoveEvaluation : public Match
{
public:

	typedef Engine::Mode Mode;

	enum View { SideToMove, Absolute };

	MoveEvaluation(Mode mode,
						unsigned n,
						Designator const& from,
						Designator const& to,
						float lower,
						float upper,
						View view);

	bool match(Board const& board, Move const& move, Variant variant) override;

private:

	Mode			m_mode;
	View			m_view;
	unsigned		m_arg;
	Designator	m_from;
	Designator	m_to;
	float			m_lower;
	float			m_upper;
	Engine*		m_engine;
};


class MoveFrom : public Match
{
public:

	MoveFrom(Designator const& designator);

	bool match(Board const& board, Move const& move, Variant variant) override;

private:

	Designator m_designator;
};


class MoveTo : public Match
{
public:

	MoveTo(Designator const& designator);

	bool match(Board const& board, Move const& move, Variant variant) override;

private:

	Designator m_designator;
};


class PieceDrop : public Match
{
public:

	PieceDrop(Designator const& designator);

	bool match(Board const& board, Move const& move, Variant variant) override;

private:

	Designator m_designator;
};


class Promote : public Match
{
public:

	Promote(Designator const& designator);
	Promote();	// ":promote []" -- der Zug ist keine Umwandlung

	bool match(Board const& board, Move const& move, Variant variant) override;

private:

	Designator	m_designator;
	bool			m_none;
};

} // namespace move
} // namespace cql

#include "cql_match_move.ipp"

#endif // _cql_match_move_included

// vi:set ts=3 sw=3:
