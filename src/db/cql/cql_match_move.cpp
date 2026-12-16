// ======================================================================
// Author : $Author$
// Version: $Revision: 1339 $
// Date   : $Date: 2017-07-31 19:09:29 +0000 (Mon, 31 Jul 2017) $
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

#include "cql_match_move.h"
#include "cql_designator.h"

#include "db_board.h"
#include "db_board_base.h"
#include "db_guess.h"
#include "db_move.h"

#include "m_utility.h"

using namespace cql;
using namespace cql::move;
using namespace db;
using namespace db::board;


Match::~Match() {}


bool
EnPassant::match(Board const& board, Move const& move, Variant variant)
{
	return move.isEnPassant();
}


bool
NoEnPassant::match(Board const& board, Move const& move, Variant variant)
{
	return !move.isEnPassant();
}


bool
ExchangeEvaluation::match(Board const& board, Move const& move, Variant variant)
{
	int score = board.staticExchangeEvaluator(move, Designator::pieceValues(variant));
	return mstl::is_between(score, m_minScore, m_maxScore);
}


bool
IsCheck::match(Board const& board, Move const& move, Variant variant)
{
	// Die Schachmarke des Zuges ist nicht bei jedem Zug gesetzt (sie entsteht
	// erst beim Aufbereiten fuer die Anzeige) -- am Brett nachrechnen.
	db::Board next(board);
	next.doMove(move, variant);

	if (!next.isInCheck())
		return false;

	unsigned checks = board.checksGiven(board.sideToMove()) + 1;
	return m_min <= checks && checks <= m_max;
}


bool
IsState::match(Board const& board, Move const& move, Variant variant)
{
	if (move.isNull())
		return false;

	db::Board next(board);
	next.doMove(move, variant);

	// checkState meldet bei Matt nur das Matt, nicht das Doppelschach
	if ((m_state & db::Board::DoubleCheck) && next.isInCheck() && next.isDoubleCheck())
		return true;

	return (next.checkState(variant) & m_state) != 0;
}


bool
IsContactCheck::match(Board const& board, Move const& move, Variant variant)
{
	if (move.isNull())
		return false;

	db::Board next(board);
	next.doMove(move, variant);
	return next.isContactCheck();
}


bool
IsNull::match(Board const& board, Move const& move, Variant variant)
{
	return move.isNull();
}


bool
IsIllegal::match(Board const& board, Move const& move, Variant variant)
{
	return move.isIllegal();
}


bool
IsInvalid::match(Board const& board, Move const& move, Variant variant)
{
	return move.isInvalid();
}


bool
Forced::match(Board const& board, Move const& move, Variant variant)
{
	db::MoveList moves;
	board.generateMoves(variant, moves);
	board.filterLegalMoves(moves, variant);
	return moves.size() == 1;
}


bool
CaptureForced::match(Board const& board, Move const& move, Variant variant)
{
	// Im Schlagschach ist Schlagen Pflicht, sobald es moeglich ist; ein
	// schlagender Zug war also erzwungen (Hilfe zu :captureforced)
	return db::variant::isAntichess(variant) && move.isCapture();
}


bool
TakesLastPiece::match(Board const& board, Move const& move, Variant variant)
{
	if (!db::variant::isAntichess(variant) || !move.isCapture())
		return false;

	return board.materialCount(db::color::opposite(board.sideToMove())).total() == 1;
}


bool
IsCastling::match(Board const& board, Move const& move, Variant variant)
{
	if (!move.isCastling())
		return false;

	if (m_sides == 0)
		return true;

	bool white = (move.color() == db::color::White);
	unsigned side;

	if (move.isShortCastling())
		side = white ? db::castling::WhiteKingside : db::castling::BlackKingside;
	else
		side = white ? db::castling::WhiteQueenside : db::castling::BlackQueenside;

	return (m_sides & side) != 0;
}


bool
NoCastling::match(Board const& board, Move const& move, Variant variant)
{
	return !move.isCastling();
}


bool
MoveEvaluation::match(Board const& board, Move const& move, Variant variant)
{
	M_ASSERT(m_engine);

	float result = m_engine->evaluate(m_mode, m_arg, move);

	if (m_view == SideToMove && board.blackToMove())
		result = -result;

	return m_lower <= result && result <= m_upper;
}


bool
MoveFrom::match(Board const& board, Move const& move, Variant variant)
{
	// ein Nullzug ("--") zieht keine Figur; bis 26.12.12 endete das in der
	// Zusicherung unten, die Abfrage scheiterte ohne Meldung
	if (move.isNull())
		return false;

	if (!move.isPieceDrop())
	{
		color::ID	color		= board.sideToMove();
		uint64_t		position	= set1Bit(move.from());

		// "~"/"~~": die ziehende Figur (nicht) umgewandelt
		if (	move.moved() != db::piece::None
			&& !m_designator.promotionOk(board, color, db::piece::Type(move.moved()), move.from()))
		{
			return false;
		}

		switch (move.moved())
		{
			case db::piece::King:	return bool(position & m_designator.kings(color));
			case db::piece::Queen:	return bool(position & m_designator.queens(color));
			case db::piece::Rook:	return bool(position & m_designator.rooks(color));
			case db::piece::Bishop:	return bool(position & m_designator.bishops(color));
			case db::piece::Knight:	return bool(position & m_designator.knights(color));
			case db::piece::Pawn:	return bool(position & m_designator.pawns(color));
			case db::piece::None:	break;	// nicht erreichbar; frueher Zusicherung
		}
	}
	else
	{
		// Einsetzen aus der Reserve: ":movefrom Q[+]" (seit 26.12.12-b14)
		return m_designator.matchesHolding(board.sideToMove(), db::piece::Type(move.dropped()));
	}

	return false;
}


bool
MoveTo::match(Board const& board, Move const& move, Variant variant)
{
	if (move.isNull())
		return false;	// kein Zielfeld (sonst traf ".a1")

	if (!move.isPieceDrop())
	{
		uint64_t pos = set1Bit(move.to());

		// "~"/"~~": die geschlagene Figur (nicht) umgewandelt (Hilfe:
		// ":moveto U~" -- "capturing a promotion piece")
		// (en passant: das Zielfeld ist leer, der geschlagene Bauer gilt
		// damit als nicht umgewandelt -- das ist er auch)
		if (	move.isCapture()
			&& !m_designator.promotionOk(board, board.notToMove(), db::piece::Type(move.captured()), move.to()))
		{
			return false;
		}

		// captured() setzt einen Schlagzug voraus; ein stiller Zug zieht auf
		// ein leeres Feld (bis 26.12.12: Zusicherungsverletzung)
		switch (move.isCapture() ? move.captured() : db::piece::None)
		{
			case db::piece::King:	return bool(pos & m_designator.kings(board.notToMove()));
			case db::piece::Queen:	return bool(pos & m_designator.queens(board.notToMove()));
			case db::piece::Rook:	return bool(pos & m_designator.rooks(board.notToMove()));
			case db::piece::Bishop:	return bool(pos & m_designator.bishops(board.notToMove()));
			case db::piece::Knight:	return bool(pos & m_designator.knights(board.notToMove()));
			case db::piece::Pawn:	return bool(pos & m_designator.pawns(board.notToMove()));
			case db::piece::None:	return bool(pos & m_designator.empty());
		}
	}
	else
	{
		// Einsetzen: das Zielfeld ist leer (bis 26.12.12-b13 immer falsch,
		// ":movefrom Q[+] :moveto .d5" traf nie)
		return bool(set1Bit(move.to()) & m_designator.empty());
	}

	return false;
}


bool
PieceDrop::match(Board const& board, Move const& move, Variant variant)
{
	M_ASSERT(board.sideToMove() == move.color());

	if (move.isPieceDrop())
	{
		uint64_t		position	= set1Bit(move.to());
		color::ID	color		= board.sideToMove();

		// die eingesetzte Figur steht im Umwandlungsfeld (Move::genPieceDrop);
		// bis 26.12.16-b5 "capturedOrDropped()" -- das ist bei einem Einsetzen
		// immer None, ":piecedrop" traf nie
		switch (move.dropped())
		{
			case db::piece::King:	return bool(position & m_designator.kings(color));
			case db::piece::Queen:	return bool(position & m_designator.queens(color));
			case db::piece::Rook:	return bool(position & m_designator.rooks(color));
			case db::piece::Bishop:	return bool(position & m_designator.bishops(color));
			case db::piece::Knight:	return bool(position & m_designator.knights(color));
			case db::piece::Pawn:	return bool(position & m_designator.pawns(color));
			case db::piece::None:	break;	// nicht erreichbar; frueher Zusicherung
		}
	}

	return false;
}


bool
Promote::match(Board const& board, Move const& move, Variant variant)
{
	M_ASSERT(board.sideToMove() == move.color());

	if (m_none)
		return !move.isPromotion();

	if (move.isPromotion())
	{
		uint64_t		position	= set1Bit(move.to());
		color::ID	color		= board.sideToMove();

		switch (move.promoted())
		{
			case db::piece::King:	return bool(position & m_designator.kings(color));
			case db::piece::Queen:	return bool(position & m_designator.queens(color));
			case db::piece::Rook:	return bool(position & m_designator.rooks(color));
			case db::piece::Bishop:	return bool(position & m_designator.bishops(color));
			case db::piece::Knight:	return bool(position & m_designator.knights(color));
			case db::piece::Pawn:	return bool(position & m_designator.pawns(color));
			case db::piece::None:	break;	// nicht erreichbar; frueher Zusicherung
		}
	}

	return false;
}

// vi:set ts=3 sw=3:
