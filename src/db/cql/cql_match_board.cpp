// ======================================================================
// Author : $Author$
// Version: $Revision: 985 $
// Date   : $Date: 2013-10-29 14:52:42 +0000 (Tue, 29 Oct 2013) $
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

#include "cql_match_board.h"
#include "cql_position.h"
#include "cql_piece_type_designator.h"

#include "db_game_info.h"
#include "db_board_base.h"
#include "db_move_list.h"

#include "m_utility.h"
#include "m_assert.h"

using namespace cql;
using namespace cql::board;
using namespace db;
using namespace db::board;
using namespace db::color;


static bool isAlwaysTrue(db::piece::Type) { return true; }


namespace bits {

typedef bool (*RayCondition)(db::piece::Type);


struct RayHorizontal
{
	typedef mstl::vector<Designator> List;
	typedef db::Board Board;

	RayHorizontal(Board const& board, List const& designators)
		:m_board(board)
		,m_designators(designators)
	{
	}

	unsigned matchLeft(Square s, uint64_t ray, uint64_t empty)
	{
		for (unsigned index = 2; index < m_designators.size(); ++index)
		{
			uint64_t pieces = m_designators[index].find(m_board) & ray;

			if (pieces == 0)
				return 0;

			Square	t = msb(pieces);
			uint64_t	e = mstl::bitfield<uint64_t>::mask(t, s); // empty squares

			ray &= ~e;
			e &= ~(set1Bit(s) | set1Bit(t));

			if ((empty & e) != e)
				return 0;

			s = t;
		}

		return 1;
	}

	unsigned matchRight(Square s, uint64_t ray, uint64_t empty)
	{
		for (unsigned index = 2; index < m_designators.size(); ++index)
		{
			uint64_t pieces = m_designators[index].find(m_board) & ray;

			if (pieces == 0)
				return 0;

			Square	t = lsb(pieces);
			uint64_t	e = mstl::bitfield<uint64_t>::mask(s, t); // empty squares

			ray &= ~e;
			e &= ~(set1Bit(s) | set1Bit(t));

			if ((empty & e) != e)
				return 0;

			s = t;
		}

		return 1;
	}

	bool match(RayCondition cond = &isAlwaysTrue)
	{
		M_ASSERT(m_designators.size() >= 2);

		uint64_t pieces = m_designators[0].find(m_board);

		if (pieces == 0)
			return 0;

		unsigned count = 0;

		uint64_t empty = m_board.empty();

		for (unsigned i = 0; i < 8; ++i)
		{
			uint64_t ray = db::board::RankMask[i];
			uint64_t r = pieces & ray;

			while (r)
			{
				Square s = lsbClear(r);

				if (r && cond(m_board.piece(s)))
				{
					uint64_t bit	= set1Bit(s);
					uint64_t rl		= ray & (bit - 1);	// left from square s
					uint64_t rr		= ray & ~(rl | bit);	// right from square s

					if (rl)
						count += matchLeft(s, rl, empty);
					if (rr)
						count += matchRight(s, rr, empty);
				}
			}
		}

		return count;
	}

	Board const&	m_board;
	List const&		m_designators;
};


struct RayVertical
{
	typedef mstl::vector<Designator> List;
	typedef db::Board Board;

	RayVertical(Board const& board, List const& designators)
		:m_board(board)
		,m_designators(designators)
	{
	}

	unsigned matchBelow(Square s, uint64_t ray, uint64_t empty)
	{
		for (unsigned index = 2; index < m_designators.size(); ++index)
		{
			uint64_t pieces = m_designators[index].find(m_board) & ray;

			if (pieces == 0)
				return 0;

			Square	t = msb(pieces);
			uint64_t	e = db::board::MaskVertical[s][t]; // empty squares

			ray &= ~e;
			e &= ~(set1Bit(s) | set1Bit(t));

			if ((empty & e) != e)
				return 0;

			s = t;
		}

		return 1;
	}

	unsigned matchAbove(Square s, uint64_t ray, uint64_t empty)
	{
		for (unsigned index = 2; index < m_designators.size(); ++index)
		{
			uint64_t pieces = m_designators[index].find(m_board) & ray;

			if (pieces == 0)
				return 0;

			Square	t = lsb(pieces);
			uint64_t	e = db::board::MaskVertical[s][t]; // empty squares

			ray &= ~e;
			e &= ~(set1Bit(s) | set1Bit(t));

			if ((empty & e) != e)
				return 0;

			s = t;
		}

		return 1;
	}

	bool match(RayCondition cond = &isAlwaysTrue)
	{
		M_ASSERT(m_designators.size() >= 2);

		uint64_t pieces = m_designators[0].find(m_board);

		if (pieces == 0)
			return 0;

		unsigned count = 0;

		uint64_t empty = m_board.empty();

		for (unsigned i = 0; i < 8; ++i)
		{
			uint64_t ray	= db::board::FyleMask[i];
			uint64_t r		= pieces & ray;

			while (r)
			{
				Square s = lsbClear(r);

				if (r && cond(m_board.piece(s)))
				{
					uint64_t bit	= set1Bit(s);
					uint64_t rb		= ray & (bit - 1);	// below square s
					uint64_t ra		= ray & ~(rb | bit);	// above square s

					if (rb)
						count += matchBelow(s, rb, empty);
					if (ra)
						count += matchAbove(s, ra, empty);
				}
			}
		}

		return count;
	}

	Board const&	m_board;
	List const&		m_designators;
};


struct RayDiagonal
{
	typedef mstl::vector<Designator> List;
	typedef db::Board Board;

	RayDiagonal(Board const& board, List const& designators)
		:m_board(board)
		,m_designators(designators)
	{
	}

	unsigned matchBelow(Square s, uint64_t ray, uint64_t empty, uint64_t diagonal)
	{
		for (unsigned index = 2; index < m_designators.size(); ++index)
		{
			uint64_t pieces = m_designators[index].find(m_board) & ray;

			if (pieces == 0)
				return 0;

			Square	t = msb(pieces);
			uint64_t	e = mstl::bitfield<uint64_t>::mask(t, s) & diagonal;	// empty squares

			ray &= ~e;
			e &= ~(set1Bit(s) | set1Bit(t));

			if ((empty & e) != e)
				return 0;

			s = t;
		}

		return 1;
	}

	unsigned matchAbove(Square s, uint64_t ray, uint64_t empty, uint64_t diagonal)
	{
		for (unsigned index = 2; index < m_designators.size(); ++index)
		{
			uint64_t pieces = m_designators[index].find(m_board) & ray;

			if (pieces == 0)
				return 0;

			Square	t = lsb(pieces);
			uint64_t	e = mstl::bitfield<uint64_t>::mask(s, t) & diagonal;	// empty squares

			ray &= ~e;
			e &= ~(set1Bit(s) | set1Bit(t));

			if ((empty & e) != e)
				return 0;

			s = t;
		}

		return 1;
	}

	bool match(uint64_t const* maskDiagonal, RayCondition cond = &isAlwaysTrue)
	{
		M_ASSERT(m_designators.size() >= 2);
		M_ASSERT(maskDiagonal);

		uint64_t pieces = m_designators[0].find(m_board);

		if (pieces == 0)
			return 0;

		unsigned count = 0;

		uint64_t empty	= m_board.empty();

		while (pieces)
		{
			Square s = lsbClear(pieces);

			if (pieces && cond(m_board.piece(s)))
			{
				uint64_t	diagonal = maskDiagonal[s];
				uint64_t	ray		= pieces & diagonal;
				uint64_t bit		= set1Bit(s);
				uint64_t rb			= ray & (bit - 1);	// below square s
				uint64_t ra			= ray & ~(rb | bit);	// above square s

				if (rb)
					count += matchBelow(s, rb, empty, diagonal);
				if (ra)
					count += matchAbove(s, ra, empty, diagonal);
			}
		}

		return count;
	}

	Board const&	m_board;
	List const&		m_designators;
};

} // namespace bits


template <class Iterator>
inline
static void
deleteAll(Iterator first, Iterator last)
{
	for ( ; first != last; ++first)
		delete *first;
}


static bool
isEndGame(db::Board const& board, variant::Type variant)
{
	material::Count w = board.materialCount(White);
	material::Count b = board.materialCount(Black);

	return	(	(w.queen | b.queen) == 0
				&& w.rook + w.bishop + w.knight <= 3
				&& b.rook + b.bishop + b.knight <= 3)
			|| (	w.queen == 1
				&& b.queen == 1
				&& w.rook + b.rook == 0
				&& w.bishop + w.knight <= 1)
			|| (	w.queen == 1
				&& b.queen == 0
				&& w.rook == 0
				&& w.bishop + w.knight <= 1
				&& Designator::power(b, variant) <= 16)
			|| (	b.queen == 1
				&& w.queen == 0
				&& b.rook == 0
				&& b.bishop + b.knight <= 1
				&& Designator::power(w, variant) <= 16);
}


cql::board::Match::~Match() {}

bool MatchMinMax::result(unsigned count) { return mstl::is_between(count, m_min, m_max); }
void MatchRay::add(Designator const& designator) { m_designators.push_back(designator); }



bool
Designators::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	for (List::iterator i = m_list.begin(); i != m_list.end(); ++i)
	{
		if (!i->match(board))
			return false;
	}

	return true;
}


AttackCount::AttackCount(Designator const& fst, Designator const& snd, unsigned min, unsigned max)
	:MatchMinMax(min, max)
	,m_fst(fst)
	,m_snd(snd)
{
	m_color[White] = bool(m_fst.pieces(White)) && bool(m_snd.pieces(Black));
	m_color[Black] = bool(m_fst.pieces(Black)) && bool(m_snd.pieces(White));
}


bool
AttackCount::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	// Board::attacks(c, sq) liefert die Angreifer der Farbe c *auf* sq. Bis
	// 26.12.12 wurde dort das Feld des Angreifers eingesetzt, und gezaehlt
	// wurde nur fuer die Partei am Zug -- die Hilfe bindet das Zaehlen an
	// die Farben der beiden Angaben, nicht an das Zugrecht.
	unsigned n = 0;

	for (unsigned c = 0; c < 2; ++c)
	{
		if (!m_color[c])
			continue;

		color::ID attacker = color::ID(c);
		uint64_t attackers	= m_fst.pieces(board, attacker);
		uint64_t affected		= m_snd.pieces(board, color::opposite(attacker));

		while (affected)
			n += count(board.attacks(attacker, Square(lsbClear(affected))) & attackers);
	}

	return result(n);
}


PawnCount::PawnCount(Designator const& designator, pawns::Spec const& spec)
	:m_designator(designator)
	,m_spec(spec)
	,m_percent(false)
	,m_min(1)
	,m_max(unsigned(-1))
	,m_minPercent(0.0)
	,m_maxPercent(100.0)
{
}


void
PawnCount::setRange(unsigned min, unsigned max)
{
	m_percent = false;
	m_min = min;
	m_max = max;
}


void
PawnCount::setPercent(double min, double max)
{
	m_percent = true;
	m_minPercent = min;
	m_maxPercent = max;
}


bool
PawnCount::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	unsigned count = 0;
	unsigned total = 0;

	for (unsigned c = 0; c < 2; ++c)
	{
		color::ID color = color::ID(c);
		uint64_t own = board.pawns(color) & m_designator.pawns(color);

		if (!m_designator.pawns(color))
			continue;

		color::ID other = color::opposite(color);
		uint64_t king = board.kings(other);
		int oppKing = king ? int(__builtin_ctzll(king)) : -1;

		count += m_spec.count(own, board.pawns(other), color, oppKing, board.sideToMove() == other);
		total += __builtin_popcountll(own);
	}

	if (!m_percent)
		return mstl::is_between(count, m_min, m_max);

	// bezogen auf die Bauern des Designators; ohne sie trifft nichts
	if (total == 0)
		return false;

	double percent = (100.0*count)/total;
	return m_minPercent <= percent && percent <= m_maxPercent;
}


bool
Inside::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	// Region: die Felder der zweiten Angabe, gleich welche Figur sie nennt
	uint64_t region =	m_region.pieces(db::color::White) | m_region.pieces(db::color::Black)
						 | m_region.empty();

	return (m_pieces.find(board) & region) != 0;
}


bool
HalfMoveClock::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (flags & flags::IsInsideVariation)
		return true;

	return result(board.halfMoveClock());
}


bool
HalfMoveNumber::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (flags & flags::IsInsideVariation)
		return false;

	if (m_end)
		return (flags & flags::IsFinalPosition) != 0;

	return result(board.plyNumber());
}


static unsigned g_endPly = 0;


void
NumberRange::setEndPly(unsigned ply)
{
	g_endPly = ply;
}


bool
NumberRange::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (flags & flags::IsInsideVariation)
		return false;

	unsigned value	= m_kind == Ply ? board.plyNumber() : board.moveNumber();
	unsigned end	= m_kind == Ply ? g_endPly : mstl::div2(g_endPly) + 1;
	unsigned lo		= m_min;
	unsigned hi		= m_max;

	if (m_minEnd)
	{
		if (end < m_min)
			return false;
		lo = end - m_min;
	}

	if (m_maxEnd)
	{
		if (end < m_max)
			return false;
		hi = end - m_max;
	}

	if (lo > hi)
		mstl::swap(lo, hi);

	return lo <= value && value <= hi;
}


bool
MustCapture::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (!db::variant::isAntichess(variant))
		return false;

	db::MoveList moves;
	board.generateMoves(variant, moves);
	board.filterLegalMoves(moves, variant);

	for (unsigned i = 0; i < moves.size(); ++i)
	{
		if (moves[i].isCapture())
			return true;
	}

	return false;
}


bool
InsideVariation::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return (flags & flags::IsInsideVariation) != 0;
}


bool
Opposition::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	db::Square wk = board.kingSquare(White);
	db::Square bk = board.kingSquare(Black);

	int df = mstl::abs(int(db::sq::fyle(wk)) - int(db::sq::fyle(bk)));
	int dr = mstl::abs(int(db::sq::rank(wk)) - int(db::sq::rank(bk)));

	if (df != 0 && dr != 0 && df != dr)
		return false;

	int between = mstl::max(df, dr) - 1;

	if (between < 1)
		return false;	// nebeneinander: kein Zug ist dorthin moeglich

	db::color::ID toMove = board.sideToMove();
	db::color::ID holder = (between % 2) ? db::color::opposite(toMove) : toMove;
	db::color::ID wanted = m_color == SideToMove ? toMove : db::color::ID(m_color);

	return holder == wanted;
}


bool
CannotWin::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.cannotWin(m_color, variant);
}


bool
Check::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.isInCheck();
}


bool
DoubleCheck::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.isInCheck() && (board.checkState(variant) & Board::DoubleCheck);
}


bool
NoCheck::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return !board.isInCheck();
}


bool
NoDoubleCheck::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return !board.isInCheck() && (board.checkState(variant) & Board::DoubleCheck) == 0;
}


Castling::Castling(PieceTypeDesignator const& designator)
	:m_castling(0)
{
	if (designator.test(cql::piece::WK))
		m_castling |= castling::WhiteKingside;
	if (designator.test(cql::piece::BK))
		m_castling |= castling::BlackKingside;
	if (designator.test(cql::piece::WQ))
		m_castling |= castling::WhiteQueenside;
	if (designator.test(cql::piece::BQ))
		m_castling |= castling::BlackQueenside;
}


bool
Castling::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	// Die Signatur fuehrt ihr Rochadefeld nur fuer den Index; am laufenden
	// Brett ist es leer (bis 26.12.12: ":castling" traf nie)
	return bool(board.castlingRights() & m_castling);
}


bool
ContactCheck::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.isContactCheck();
}


bool
NoContactCheck::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return !board.isContactCheck();
}


bool
State::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	unsigned states = board.checkState(variant);
	return (states & m_and) == m_and && (states & m_not) == 0;
}


bool
ToMove::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.sideToMove() == m_color;
}


Fen::Fen(Board const& board)
	:m_board(board)
{
	m_includeHolding	=  board.checksGiven(White) > 0
							|| board.checksGiven(Black) > 0
							|| board.holding(White).total() > 0
							|| board.holding(Black).total() > 0;
}


bool
Fen::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (m_includeHolding && (variant::isZhouse(variant) || variant == variant::ThreeCheck))
		return board.isEqualZHPosition(m_board);

	return board.isEqualPosition(m_board);
}


bool
FiftyMoveRule::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.halfMoveClock() >= 100;
}


bool
HalfmoveClockLimit::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.halfMoveClock() <= m_limit;
}


bool
CheckCount::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (variant != variant::ThreeCheck)
		return false;

	if (m_bcount < 4)
		return board.checksGiven(White) == m_wcount || board.checksGiven(Black) == m_wcount;

	return board.checksGiven(White) == m_wcount && board.checksGiven(Black) == m_bcount;
}


bool
EndGame::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return ::isEndGame(board, variant);
}


bool
NoEndGame::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return !isEndGame(board, variant);
}


cql::Position&
Sequence::pushBack()
{
	return GappedSequence::pushBack();
}


bool
Sequence::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (m_info != &info)
	{
		m_info = &info;
		m_index = 0;
		m_stack.clear();
	}

	Entry entry;
	entry.board = board;
	entry.hasMove = cql::Position::nextMove() != 0;
	entry.flags = flags;

	if (entry.hasMove)
		entry.move = *cql::Position::nextMove();

	if (m_list[m_index]->match(info, board, variant, flags))
	{
		if (++m_index == m_list.size())
		{
			m_index = 0;
			m_stack.clear();
			return true;
		}

		m_stack.push_back(entry);
		return false;
	}

	// Die Folge reisst ab. Sie kann an einer spaeteren der gemerkten
	// Stellungen neu beginnen: die aelteste verwerfen und pruefen, ob die
	// uebrigen samt der aktuellen einen Anfang der Folge bilden. Bis
	// 26.12.12-b10 begann die Pruefung wieder bei der aeltesten Stellung, die
	// Folge blieb so "angefangen", und :sequence wirkte wie :gappedsequence.
	// Die Zugbedingungen sehen dabei den Zug der jeweiligen Stellung.
	db::Move const* current = cql::Position::nextMove();

	m_stack.push_back(entry);
	m_index = 0;

	while (!m_stack.empty())
	{
		m_stack.erase(m_stack.begin());

		unsigned k = 0;

		for ( ; k < m_stack.size(); ++k)
		{
			Entry const& e = m_stack[k];
			cql::Position::setNextMove(e.hasMove ? &e.move : 0);

			if (!m_list[k]->match(info, e.board, variant, e.flags))
				break;
		}

		if (k == m_stack.size())
		{
			m_index = k;
			break;
		}
	}

	cql::Position::setNextMove(current);
	return false;
}


bool
PositionFlag::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return (flags & m_flag) != 0;
}


GappedSequence::~GappedSequence() { ::deleteAll(m_list.begin(), m_list.end()); }


void
GappedSequence::reset()
{
	m_info = 0;
	m_index = 0;

	for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
		(*i)->reset();
}


void
Sequence::reset()
{
	GappedSequence::reset();
	m_stack.clear();
}


cql::Position&
GappedSequence::pushBack()
{
	// bis 26.12.12 "push_back()": ein Nullzeiger, sofort dereferenziert
	m_list.push_back(new cql::Position);
	return *m_list.back();
}


bool
GappedSequence::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (m_info != &info)
	{
		m_info = &info;
		m_index = 0;
	}

	if (m_list[m_index]->match(info, board, variant, flags))
	{
		if (++m_index == m_list.size())
		{
			m_index = 0;
			return true;
		}
	}

	return false;
}


bool
MatingMaterial::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return board.neitherPlayerHasMatingMaterial(variant) == !m_negate;
}


bool
Evaluation::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	M_ASSERT(m_engine);

	bool rc = false; // shut up the compiler

	switch (m_method)
	{
		case Engine::Mate:
			rc = m_engine->searchMate(m_mode, m_arg);
			break;

		case Engine::Score:
		{
			float result = m_engine->evaluate(m_mode, m_arg);
			if (m_view == SideToMove && board.blackToMove())
				result = -result;
			rc = m_lower <= result && result <= m_upper;
			break;
		}
	}

	return rc;
}


bool
MaxSwapEvaluation::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	MoveList moves;
	int maxScore = INT_MIN;

	board.generateMoves(variant, moves);
	board.filterLegalMoves(moves, variant);

	for (MoveList::const_iterator i = moves.begin(); i != moves.end(); ++i)
	{
		if ((m_from.pieces(White) & set1Bit(i->from())) && (m_to.pieces(White) & set1Bit(i->to())))
		{
			int score = board.staticExchangeEvaluator(*i, Designator::pieceValues(variant));
			if (score > maxScore)
				maxScore = score;
		}
	}

	return mstl::is_between(maxScore, m_minScore, m_maxScore);
}


bool
PieceCount::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return result(m_designator.count(board));
}


bool
Power::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	unsigned power = m_designator.powerWhite(board, variant) + m_designator.powerBlack(board, variant);
	return result(power);
}


bool
PowerDifference::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	int diff = int(m_designator.powerWhite(board, variant))
				- int(m_designator.powerBlack(board, variant));

	return m_min <= diff && diff <= m_max;
}


bool
Repetition::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (flags & flags::IsInsideVariation)
		return false; // skip variations

	return m_hit;
}


void
Repetition::reset()
{
	m_map.clear();
	m_info = 0;
	m_hit = false;
}


void
Repetition::observe(GameInfo const& info, Board const& board, unsigned flags)
{
	m_hit = false;

	if (flags & flags::IsInsideVariation)
		return;

	if (m_info != &info)
	{
		m_map.clear();
		m_info = &info;
	}

	PositionBucket& bucket = m_map[board.hash()];

	PositionBucket::iterator i = bucket.begin();
	PositionBucket::iterator e = bucket.end();

	while (i != e && i->m_board != board.exactZHPosition())
		++i;

	if (i == e)
		bucket.push_back(board.exactZHPosition());
	else if (++i->m_count == m_count)
		m_hit = true;
}


bool
RayHorizontal::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	::bits::RayHorizontal match(board, m_designators);
	return result(match.match());
}


bool
RayVertical::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	::bits::RayVertical match(board, m_designators);
	return result(match.match());
}


bool
RayOrthogonal::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	::bits::RayHorizontal horz(board, m_designators);
	::bits::RayVertical   vert(board, m_designators);

	return result(horz.match() + vert.match());
}


bool
RayDiagonal::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	::bits::RayDiagonal match(board, m_designators);
	return result(match.match(db::board::MaskDiagonal) + match.match(db::board::MaskOffDiagonal));
}


bool
Ray::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	::bits::RayHorizontal	horz(board, m_designators);
	::bits::RayVertical		vert(board, m_designators);
	::bits::RayDiagonal		diag(board, m_designators);

	return result(	horz.match()
					 + vert.match()
					 + diag.match(db::board::MaskDiagonal)
					 + diag.match(db::board::MaskOffDiagonal));
}


bool
RayAttack::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	::bits::RayHorizontal	horz(board, m_designators);
	::bits::RayVertical		vert(board, m_designators);
	::bits::RayDiagonal		diag(board, m_designators);

	return result(	horz.match(&db::piece::isOrthogonalLongStepPiece)
					 + vert.match(&db::piece::isOrthogonalLongStepPiece)
					 + diag.match(db::board::MaskDiagonal, db::piece::isDiagonalLongStepPiece)
					 + diag.match(db::board::MaskOffDiagonal, db::piece::isDiagonalLongStepPiece));
}

// vi:set ts=3 sw=3:
