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

// Strahlen (":ray" & Co.). Bis 26.12.15 trafen sie praktisch nie oder
// falsch: die Folgeangaben begannen bei Index 2 (die zweite Angabe wurde
// uebergangen, ein Strahl aus zwei Angaben galt ohne Pruefung), die letzte
// Ausgangsfigur jeder Linie blieb unbeachtet ("r && ..." nach dem
// Entnehmen ihres Bits), und die Diagonale bestand aus den uebrigen
// Ausgangsfiguren statt aus ihren Feldern.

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
		for (unsigned index = 1; index < m_designators.size(); ++index)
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
		for (unsigned index = 1; index < m_designators.size(); ++index)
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

				if (cond(m_board.piece(s)))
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
		for (unsigned index = 1; index < m_designators.size(); ++index)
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
		for (unsigned index = 1; index < m_designators.size(); ++index)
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

				if (cond(m_board.piece(s)))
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
		for (unsigned index = 1; index < m_designators.size(); ++index)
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
		for (unsigned index = 1; index < m_designators.size(); ++index)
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

			if (cond(m_board.piece(s)))
			{
				uint64_t	diagonal = maskDiagonal[s];
				uint64_t	ray		= diagonal;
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



uint64_t
Designators::squares() const
{
	uint64_t result = 0;

	for (List::const_iterator i = m_list.begin(); i != m_list.end(); ++i)
		result |= i->pieces(color::White) | i->pieces(color::Black) | i->empty();

	return result;
}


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
	// eine Angabe nur fuer die Reserve ("N[+]") hat keine Brettfelder
	// leere Felder (".", "??8") gehoeren seit 26.12.20-b1 zum Ziel
	m_color[White] =	(bool(m_fst.pieces(White)) || m_fst.hasHolding(White))
						&& (bool(m_snd.pieces(Black)) || bool(m_snd.empty()));
	m_color[Black] =	(bool(m_fst.pieces(Black)) || m_fst.hasHolding(Black))
						&& (bool(m_snd.pieces(White)) || bool(m_snd.empty()));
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
		// Leere Felder der zweiten Angabe zaehlen mit (die Hilfe: "[Kk] . 0" --
		// kein Koenig kann ziehen). Bis 26.12.19-b18 sah die Zaehlung nur
		// gegnerische Figuren, und jedes Beispiel mit "." traf immer.
		uint64_t free			= m_snd.empty() & board.empty();

		// "[+]" (seit 26.12.20-b1): eine Figur in der Reserve greift jedes
		// leere Feld an, auf das sie eingesetzt werden darf -- Bauern nicht
		// auf die erste und achte Reihe; je Figurenart einmal gezaehlt. Bis
		// dahin sah die Zaehlung die Reserve nicht, ":attackcount [Nn][+] . 0"
		// ("kein Springer kann eingesetzt werden") traf immer.
		if (unsigned types = m_fst.holdingTypes(board, attacker))
		{
			for (unsigned t = db::piece::Queen; t <= db::piece::Pawn; ++t)
			{
				if (types & (1u << t))
					n += count(t == db::piece::Pawn ? free & ~UINT64_C(0xff000000000000ff) : free);
			}
		}

		affected |= free;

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


TagMatch::TagMatch(Designator const& tagged, Designator const& designator)
	:m_tagged(tagged)
	,m_designator(designator)
{
}


bool
TagMatch::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	uint64_t sq = m_tagged.find(board);
	return sq && (m_designator.find(board) & sq);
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


Fen::Fen(Board const& board, bool never, bool piecesOnly)
	:m_board(board)
	,m_never(never)
	,m_piecesOnly(piecesOnly)
{
	m_includeHolding	=  board.checksGiven(White) > 0
							|| board.checksGiven(Black) > 0
							|| board.holding(White).total() > 0
							|| board.holding(Black).total() > 0;
}


bool
Fen::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (m_never)
		return false;

	if (m_piecesOnly)
	{
		if (	board.sideToMove() != m_board.sideToMove()
			|| board.pieces() != m_board.pieces())
		{
			return false;
		}

		for (uint64_t occ = board.pieces(); occ; occ &= occ - 1)
		{
			db::Square s = db::Square(__builtin_ctzll(occ));

			if (board.pieceAt(s) != m_board.pieceAt(s))
				return false;
		}

		if (m_includeHolding && variant::isZhouse(variant))
		{
			return	board.holding(White).value == m_board.holding(White).value
					&& board.holding(Black).value == m_board.holding(Black).value;
		}

		return true;
	}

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


void
SequenceEntry::select() const
{
	cql::Position::setNextMove(hasMove ? &move : 0);
}


namespace {

GameLine::Entries const*	s_lineEntries = 0;
int const*						s_lineBinding = 0;
unsigned							s_lineIndex = 0;

} // namespace


void
GameLine::set(Entries const* entries, int const* binding)
{
	s_lineEntries = entries;
	s_lineBinding = binding;
	s_lineIndex = 0;
}


bool GameLine::active()								{ return s_lineEntries != 0; }
unsigned GameLine::size()							{ return s_lineEntries ? s_lineEntries->size() : 0; }
unsigned GameLine::index()							{ return s_lineIndex; }
SequenceEntry const& GameLine::entry(unsigned i)	{ return (*s_lineEntries)[i]; }


void
GameLine::select(unsigned i)
{
	SequenceEntry const& e = (*s_lineEntries)[i];

	s_lineIndex = i;
	e.select();

	if (e.hasMarks)
		Designator::setTagState(e.marks, &e.board, s_lineBinding);
}


void
GappedSequence::observe(GameInfo const& info, Board const& board, unsigned flags)
{
	for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
		(*i)->observe(info, board, flags);
}


// ":sequence": die Glieder treffen die Stellungen ab der aktuellen, eine je
// Glied (Hilfe: "beginning with the current position"). Bis 26.12.15
// schloss die Folge an der aktuellen Stellung ab -- mit weiteren
// Bedingungen derselben Liste (":initial", "Re8") traf sie dadurch nie oder
// an der falschen Stellung.
bool
Sequence::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (!GameLine::active())
		return false;

	unsigned start = GameLine::index();

	if (start + m_list.size() > GameLine::size())
		return false;

	bool ok = true;

	for (unsigned k = 0; k < m_list.size() && ok; ++k)
		ok = memberAt(k, start + k, info, variant);

	GameLine::select(start);
	return ok;
}


bool
PositionFlag::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	return (flags & m_flag) != 0;
}


// Jede Liste genau einer Stellung des Fensters zuordnen (Backtracking ueber
// die Bitmasken der passenden Stellungen).
static bool
assignAll(mstl::vector<unsigned> const& fits, unsigned list, unsigned used)
{
	if (list == fits.size())
		return true;

	for (unsigned rest = fits[list] & ~used; rest; rest &= rest - 1)
	{
		unsigned bit = rest & (~rest + 1);

		if (assignAll(fits, list + 1, used | bit))
			return true;
	}

	return false;
}


// Die Listen treffen die Stellungen ab der aktuellen, je eine, in
// beliebiger Reihenfolge (seit 26.12.15 vorwaerts, vorher das Fenster der
// zurueckliegenden Stellungen)
bool
MatchConsecutive::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (!GameLine::active() || m_list.size() > 32)
		return false;

	unsigned start = GameLine::index();

	if (start + m_list.size() > GameLine::size())
		return false;

	mstl::vector<unsigned> fits(m_list.size(), 0u);

	for (unsigned k = 0; k < m_list.size(); ++k)
	{
		for (unsigned j = 0; j < m_list.size(); ++j)
		{
			if (memberAt(j, start + k, info, variant))
				fits[j] |= 1u << k;
		}
	}

	GameLine::select(start);
	return assignAll(fits, 0, 0);
}


// Bauern einer Farbe aus der Angabe, gezaehlt nach den Eigenschaften (wie
// PawnCount::match fuer eine Farbe)
static unsigned
countPawns(	cql::Designator const& designator,
				cql::pawns::Spec const& spec,
				db::Board const& board,
				db::color::ID color)
{
	uint64_t own = board.pawns(color) & designator.pawns(color);

	if (!designator.pawns(color))
		return 0;

	db::color::ID other = db::color::opposite(color);
	uint64_t king = board.kings(other);
	int oppKing = king ? int(__builtin_ctzll(king)) : -1;

	return spec.count(own, board.pawns(other), color, oppKing, board.sideToMove() == other);
}


bool
PawnCountDifference::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	int a, b;

	if (m_two)
	{
		a = int(countPawns(m_first, m_spec, board, color::White)
				+ countPawns(m_first, m_spec, board, color::Black));
		b = int(countPawns(m_second, m_spec, board, color::White)
				+ countPawns(m_second, m_spec, board, color::Black));
	}
	else
	{
		a = int(countPawns(m_first, m_spec, board, color::White));
		b = int(countPawns(m_first, m_spec, board, color::Black));
	}

	int diff = a - b;
	return m_min <= diff && diff <= m_max;
}


bool
GoodBishop::Bound::test(unsigned count, unsigned total) const
{
	if (!percent)
		return mstl::is_between(count, min, max);

	// ein Anteil ohne Bauern ist nicht bestimmt (wie bei :pawncount)
	if (total == 0)
		return false;

	double p = (100.0*count)/total;
	return minPercent <= p && p <= maxPercent;
}


bool
GoodBishop::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	uint64_t const Light = 0x55aa55aa55aa55aaull;	// a1 ist dunkel

	for (unsigned c = 0; c < 2; ++c)
	{
		color::ID color = color::ID(c);
		color::ID other = color::opposite(color);
		uint64_t bishops = board.bishops(color) & m_bishops.bishops(color);

		uint64_t ownPawns = board.pawns(color);
		uint64_t oppPawns = board.pawns(other);

		for ( ; bishops; bishops &= bishops - 1)
		{
			uint64_t sq = bishops & (~bishops + 1);
			uint64_t same = (sq & Light) ? Light : ~Light;

			unsigned oppSame = __builtin_popcountll(oppPawns & same);
			unsigned ownFree = __builtin_popcountll(ownPawns & ~same);

			if (	m_opponent.test(oppSame, __builtin_popcountll(oppPawns))
				&& m_own.test(ownFree, __builtin_popcountll(ownPawns)))
			{
				return true;
			}
		}
	}

	return false;
}


void
LineStar::observe(GameInfo const& info, Board const& board, unsigned flags)
{
	if (!(flags & flags::IsInitialPosition))
		return;

	// Die Zielstellung haengt von der Ausgangsstellung der Partie ab
	// (Schach-960); ein Zug, der dort nicht geht, laesst die Partie fallen.
	m_target = board;
	m_valid = true;

	for (unsigned i = 0; i < m_steps.size() && m_valid; ++i)
	{
		Step const& step = m_steps[i];

		// Die Figur gehoert der Seite am Zug, die Buchstaben nennen nur die
		// Art ("(Pe2-e4 Pd7-d5)" ist laut Hilfe korrekt). makeMove setzt eine
		// Figur auf dem Ausgangsfeld voraus (sonst Zusicherung: es haelt den
		// Zug fuer einen Einsatz).
		db::piece::ID moving = m_target.pieceAt(step.from);
		db::piece::ID taken = m_target.pieceAt(step.to);

		if (	moving != db::piece::piece(step.piece, m_target.sideToMove())
			|| (step.captured == db::piece::None
					? taken != db::piece::Empty
					: taken != db::piece::piece(step.captured, db::color::opposite(m_target.sideToMove()))))
		{
			m_valid = false;
			break;
		}

		db::Move move = m_target.makeMove(step.from, step.to, step.promoted);

		if (!move || !m_target.isValidMove(move, db::variant::Normal, db::move::DontAllowIllegalMove))
			m_valid = false;
		else
			m_target.doMove(move, db::variant::Normal);
	}
}


bool
LineStar::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	// gleiche Figurenstellung und Seite am Zug; Rochaderechte und
	// en-passant-Recht zaehlen nicht (Hilfe)
	return	m_valid
			&& board.sideToMove() == m_target.sideToMove()
			&& board.isSamePosition(m_target);
}


void
LineStar::reset()
{
	m_valid = false;
}




GappedSequence::~GappedSequence() { ::deleteAll(m_list.begin(), m_list.end()); }


bool
GappedSequence::memberAt(unsigned k, unsigned pos, GameInfo const& info, Variant variant)
{
	if (m_memo.size() != m_list.size())
	{
		m_memo.clear();
		m_memo.resize(m_list.size());
	}

	mstl::vector<bool>& memo = m_memo[k];

	while (memo.size() <= pos)
	{
		unsigned p = memo.size();
		GameLine::select(p);
		SequenceEntry const& e = GameLine::entry(p);
		memo.push_back(m_list[k]->match(info, e.board, variant, e.flags));
	}

	return memo[pos];
}


void
GappedSequence::reset()
{
	m_info = 0;
	m_index = 0;
	m_memo.clear();

	for (PositionList::iterator i = m_list.begin(); i != m_list.end(); ++i)
		(*i)->reset();
}


cql::Position&
GappedSequence::pushBack()
{
	// bis 26.12.12 "push_back()": ein Nullzeiger, sofort dereferenziert
	m_list.push_back(new cql::Position);
	return *m_list.back();
}


// ":gappedsequence": ab der aktuellen Stellung null oder mehr Stellungen,
// dann eine fuer das erste Glied, null oder mehr, eine fuer das zweite ...
// (Hilfe). Die frueheste Stellung je Glied zu nehmen genuegt: ein spaeterer
// Treffer liesse den folgenden Gliedern nur weniger Stellungen.
bool
GappedSequence::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	if (!GameLine::active())
		return false;

	unsigned start = GameLine::index();
	unsigned n = GameLine::size();
	unsigned j = start;
	bool ok = true;

	for (unsigned k = 0; k < m_list.size() && ok; ++k)
	{
		ok = false;

		for ( ; j < n && !ok; ++j)
			ok = memberAt(k, j, info, variant);
	}

	GameLine::select(start);
	return ok;
}


bool
MatingMaterial::match(GameInfo const& info, Board const& board, Variant variant, unsigned flags)
{
	// m_negate: ":nomatingmaterial". Bis 26.12.16-b5 "== !m_negate" -- damit
	// traf ":matingmaterial" die Stellungen, in denen KEINER Mattmaterial hat
	return board.neitherPlayerHasMatingMaterial(variant) == m_negate;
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
