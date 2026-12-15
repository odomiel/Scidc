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

#ifndef _cql_match_board_included
#define _cql_match_board_included

#include "cql_designator.h"
#include "cql_pawn_count.h"
#include "cql_engine.h"

#include "db_board.h"

#include "m_list.h"
#include "m_ring.h"
#include "m_vector.h"
#include "m_hash.h"

namespace db { class GameInfo; }

namespace cql {

class Position;
class PieceTypeDesignator;

namespace board {

class Match
{
public:

	typedef db::GameInfo GameInfo;
	typedef db::Board Board;
	typedef db::variant::Type Variant;

	virtual ~Match() = 0;
	virtual bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) = 0;

	// Zustand je Partie verwerfen; Position::reset reicht das weiter. Ohne
	// das behielten verschachtelte Stellungslisten (:and, :or, :sequence)
	// ihren Trefferzaehler ueber Partiegrenzen -- bis 26.12.12.
	virtual void reset() {}

	// Jede Stellung der Partie sehen, bevor ausgewertet wird. Fuer Schluessel
	// mit Gedaechtnis (:repetition): match() wird nicht fuer jede Stellung
	// gerufen, sobald eine fruehere Bedingung der Liste scheitert -- bis
	// 26.12.12 zaehlte ":halfmovenumber 8 :repetition" deshalb nie.
	virtual void observe(GameInfo const& info, Board const& board, unsigned flags) {}
};


struct MatchMinMax : public Match
{
	MatchMinMax();
	MatchMinMax(unsigned min, unsigned max);

	bool result(unsigned count);

	unsigned m_min;
	unsigned m_max;
};


class Designators : public Match
{
public:

	typedef mstl::list<Designator> List;

	void add(Designator const& designator);
	bool empty() const { return m_list.empty(); }
	uint64_t squares() const;	// Vereinigung aller Felder (fuer :pattern)

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	List m_list;
};


class AttackCount : public MatchMinMax
{
public:

	AttackCount(Designator const& fst, Designator const& snd, unsigned min, unsigned max);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator	m_fst;
	Designator	m_snd;
	bool			m_color[2];
};


// :pawncount (cql_pawn_count.h); Bereich als Anzahl oder in Prozent der
// Bauern, die der Designator auswaehlt.
class PawnCount : public Match
{
public:

	PawnCount(Designator const& designator, pawns::Spec const& spec);

	void setRange(unsigned min, unsigned max);
	void setPercent(double min, double max);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator		m_designator;
	pawns::Spec		m_spec;
	bool				m_percent;
	unsigned			m_min;
	unsigned			m_max;
	double			m_minPercent;
	double			m_maxPercent;
};


// :inside -- mindestens eine Figur der ersten Angabe steht in der Region
class Inside : public Match
{
public:

	Inside(Designator const& pieces, Designator const& region)
		:m_pieces(pieces), m_region(region) {}

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator m_pieces;
	Designator m_region;
};


// :halfmoveclock -- in Varianten immer erfuellt
struct HalfMoveClock : public MatchMinMax
{
	HalfMoveClock(unsigned min, unsigned max) :MatchMinMax(min, max) {}
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


// :halfmovenumber -- "end" trifft die Endstellung; in Varianten nie erfuellt
struct HalfMoveNumber : public MatchMinMax
{
	HalfMoveNumber(unsigned min, unsigned max, bool end) :MatchMinMax(min, max), m_end(end) {}
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
	bool m_end;
};


// :movenumber und :halfmovenumber mit "end"/"end-N" (seit 26.12.12). Eine
// Grenze mit m_*End zaehlt von der Endstellung der Hauptlinie zurueck; die
// liefert der Treiber je Partie ueber setEndPly (Match::Section_GameEnd).
// :movenumber wurde bis 26.12.12 nur bei Zugbedingungen geprueft und blieb
// sonst wirkungslos.
struct NumberRange : public Match
{
	enum Kind { Ply, MoveNumber };

	NumberRange(Kind kind, unsigned min, unsigned max, bool minEnd, bool maxEnd)
		:m_kind(kind), m_min(min), m_max(max), m_minEnd(minEnd), m_maxEnd(maxEnd) {}

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

	static void setEndPly(unsigned ply);

	Kind		m_kind;
	unsigned	m_min;
	unsigned	m_max;
	bool		m_minEnd;
	bool		m_maxEnd;
};


// :mustcapture -- Schlagpflicht (nur in den Schlagschach-Formen)
struct MustCapture : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


// :insidevariation -- die Stellung liegt in einer Variante
struct InsideVariation : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


// :opposition -- rein formal ueber den Abstand der Koenige (Hilfe):
// stehen sie auf einer Linie, Reihe oder Diagonale, hat bei ungerader Zahl
// freier Felder dazwischen die Seite die Opposition, die nicht am Zug ist,
// bei gerader die Seite am Zug.
struct Opposition : public Match
{
	// color::White/Black; Opposition::SideToMove ohne Angabe
	enum { SideToMove = 2 };
	Opposition(unsigned color) :m_color(color) {}
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
	unsigned m_color;
};


class CannotWin : public Match
{
public:

	CannotWin(db::color::ID color);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	db::color::ID m_color;
};


class Castling : public Match
{
public:

	Castling(PieceTypeDesignator const& designator);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	unsigned m_castling;
};


// :tagmatch name designator (seit 26.12.15): die gebundene Figur steht auf
// einem Feld, das der Designator trifft
class TagMatch : public Match
{
public:

	TagMatch(Designator const& tagged, Designator const& designator);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator m_tagged;
	Designator m_designator;
};


struct Check : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


class CheckCount : public Match
{
public:

	CheckCount(unsigned count);
	CheckCount(unsigned wcount, unsigned bcount);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	unsigned m_wcount;
	unsigned m_bcount;
};


struct DoubleCheck : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct NoCheck : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct NoDoubleCheck : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct ContactCheck : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct NoContactCheck : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


class State : public Match
{
public:

	State();

	void add(unsigned state);
	void sub(unsigned state);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	unsigned m_and;
	unsigned m_not;
};


class ToMove : public Match
{
public:

	ToMove(db::color::ID color);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	db::color::ID m_color;
};


class Fen : public Match
{
public:

	/// never: die (umgerechnete) Stellung gibt es nicht, trifft nie;
	/// piecesOnly: nur Figuren, Zugrecht und Reserve vergleichen (nach
	/// Spiegelung oder Verschiebung, wo Rochade und En passant keinen Sinn haben)
	Fen(Board const& board, bool never = false, bool piecesOnly = false);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Board	m_board;
	bool	m_includeHolding;
	bool	m_never;
	bool	m_piecesOnly;
};


struct FiftyMoveRule : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


class HalfmoveClockLimit : public Match
{
public:

	HalfmoveClockLimit(unsigned limit);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	unsigned m_limit;
};


class EndGame : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct NoEndGame : public Match
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


/// Eine gemerkte Stellung samt ihrem naechsten Zug (seit 26.12.12-b11): wer
/// Teillisten an frueheren Stellungen erneut auswertet, muss ihnen deren Zug
/// zeigen (Position::setNextMove).
struct SequenceEntry
{
	SequenceEntry() :hasMove(false), hasMarks(false), flags(0) {}

	db::Board	board;
	db::Move		move;
	bool			hasMove;
	bool			hasMarks;	///< marks gilt (Tagging)
	unsigned		flags;
	int			marks[64];	///< Marke je Feld, -1 leer (Tagging)

	/// Den Zug dieses Eintrags fuer die Zugbedingungen setzen.
	void select() const;
};


/// Die Stellungen der Hauptlinie einer Partie, vom Treiber vorab angelegt,
/// sobald die Abfrage eine Folge enthaelt (Match::Section_Sequence). Folgen
/// werten damit vorwaerts ab der aktuellen Stellung aus, wie in der Hilfe;
/// bis 26.12.15 schlossen sie rueckwaerts an der aktuellen Stellung ab.
struct GameLine
{
	typedef mstl::vector<SequenceEntry> Entries;

	static void set(Entries const* entries, int const* binding);
	static bool active();
	static unsigned size();
	static unsigned index();
	static SequenceEntry const& entry(unsigned i);
	/// Stellung i zur aktuellen machen: Index, naechster Zug, Marken
	static void select(unsigned i);
};


struct GappedSequence : public Match
{
	GappedSequence();
	~GappedSequence();

	virtual cql::Position& pushBack();

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
	void reset() override;
	void observe(GameInfo const& info, Board const& board, unsigned flags) override;

protected:

	typedef mstl::vector<cql::Position*> PositionList;

	/// Glied k an Stellung pos der Hauptlinie (GameLine). Jedes Glied sieht
	/// jede Stellung hoechstens einmal und in der Reihenfolge der Partie;
	/// fehlende davor werden nachgeholt, Ergebnisse gemerkt. Bis 26.12.15
	/// wurde ein Glied fuer jede Startstellung erneut ausgewertet, und
	/// Schluessel mit Zustand darin (:matchcount, :repetitioncount,
	/// :relation, Akkumulatoren) zaehlten mehrfach und ausser der Reihe.
	bool memberAt(unsigned k, unsigned pos, GameInfo const& info, Variant variant);

	GameInfo const*	m_info;
	PositionList		m_list;
	unsigned				m_index;
	mstl::vector<mstl::vector<bool> > m_memo;	// je Glied: Ergebnis je Stellung
};


class Sequence : public GappedSequence
{
public:

	virtual cql::Position& pushBack() override;

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


/// ":matchconsecutive" (seit 26.12.12-b12): die Listen treffen auf ebenso
/// viele aufeinanderfolgende Stellungen, in beliebiger Reihenfolge -- jede
/// Liste auf genau eine Stellung des Fensters.
class MatchConsecutive : public GappedSequence
{
public:

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


/// ":pawncountdifference" (seit 26.12.12-b12): Bauernzaehlung wie
/// :pawncount, als Differenz. Mit einer Angabe Weiss minus Schwarz, mit
/// zweien die erste minus die zweite.
class PawnCountDifference : public Match
{
public:

	PawnCountDifference(	Designator const& first,
								Designator const& second,
								bool twoDesignators,
								pawns::Spec const& spec,
								int min,
								int max);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator		m_first;
	Designator		m_second;
	bool				m_two;
	pawns::Spec		m_spec;
	int				m_min;
	int				m_max;
};


/// ":goodbishop" (seit 26.12.12-b12): je Laeufer die gegnerischen Bauern
/// auf seiner Feldfarbe und die eigenen Bauern auf der anderen, als Anzahl
/// oder Anteil.
class GoodBishop : public Match
{
public:

	struct Bound
	{
		Bound() :percent(false), min(0), max(unsigned(-1)), minPercent(0.0), maxPercent(100.0) {}

		bool test(unsigned count, unsigned total) const;

		bool		percent;
		unsigned	min;
		unsigned	max;
		double	minPercent;
		double	maxPercent;
	};

	GoodBishop(Designator const& bishops, Bound const& opponent, Bound const& own);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator	m_bishops;
	Bound			m_opponent;
	Bound			m_own;
};


/// ":line*" (seit 26.12.12-b12): die Stellung, die die Zuege von der
/// Ausgangsstellung der Partie aus ergeben, in beliebiger Zugfolge.
class LineStar : public Match
{
public:

	struct Step
	{
		db::Square			from;
		db::Square			to;
		db::piece::Type	piece;		// Farbe aus der Halbzugstelle (Hilfe)
		db::piece::Type	captured;	// piece::None bei "-"
		db::piece::Type	promoted;
	};

	typedef mstl::vector<Step> Steps;

	LineStar(Steps const& steps);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
	void observe(GameInfo const& info, Board const& board, unsigned flags) override;
	void reset() override;

private:

	Steps		m_steps;
	Board		m_target;
	bool		m_valid;
};


class MatingMaterial : public Match
{
public:

	MatingMaterial(bool negate);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	bool m_negate;
};


class PieceCount : public MatchMinMax
{
public:

	PieceCount(Designator const& designator, unsigned min, unsigned max);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator m_designator;
};


class Power : public MatchMinMax
{
public:

	Power(Designator const& designator, unsigned min, unsigned max);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator m_designator;
};


class PowerDifference : public Match
{
public:

	PowerDifference(Designator const& designator, int min, int max);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator	m_designator;
	int			m_min;
	int			m_max;
};


/// ":initial"/":terminal" als Bedingung der eigenen Liste (seit 26.12.12-b11).
/// Vorher setzten sie Match::setInitial/setFinal und schraenkten damit die
/// ganze Abfrage ein -- "(position :sequence (... (position :terminal)))"
/// konnte so nie treffen, und "!:terminal" verneinte nichts.
class PositionFlag : public Match
{
public:

	PositionFlag(unsigned flag);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	unsigned m_flag;
};


class Repetition : public Match
{
public:

	Repetition(unsigned count = 3);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
	void observe(GameInfo const& info, Board const& board, unsigned flags) override;
	void reset() override;

private:

	struct Position
	{
		Position();
		Position(db::board::ExactZHPosition const& board);

		db::board::ExactZHPosition m_board;
		unsigned m_count;
	};

	typedef mstl::list<Position> PositionBucket;
	typedef mstl::hash<uint64_t,PositionBucket> RepetitionMap;

	GameInfo const*	m_info;
	RepetitionMap		m_map;
	unsigned				m_count;	// 3: :repetition/:threefoldrepetition, 5: :fivefoldrepetition
	bool					m_hit;	// Ergebnis fuer die zuletzt gesehene Stellung
};


class MatchRay : public MatchMinMax
{
public:

	typedef mstl::vector<Designator> Designators;

	void add(Designator const& designator);

	Designators m_designators;
};


struct RayHorizontal : public MatchRay
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct RayVertical : public MatchRay
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct RayOrthogonal : public MatchRay
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct RayDiagonal : public MatchRay
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct Ray : public MatchRay
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


struct RayAttack : public MatchRay
{
	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;
};


class Evaluation : public Match
{
public:

	typedef Engine::Mode		Mode;
	typedef Engine::Method	Method;

	enum View { SideToMove, Absolute };

	Evaluation(Method method, Mode mode, unsigned ply);
	Evaluation(Method method, Mode mode, unsigned arg, float lower, float upper, View view);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

	void setEngine(Engine* engine);

private:

	Method	m_method;
	Mode		m_mode;
	View		m_view;
	unsigned	m_arg;
	float		m_lower;
	float		m_upper;
	Engine*	m_engine;
};


class MaxSwapEvaluation : public MatchMinMax
{
public:

	MaxSwapEvaluation(Designator const& from, Designator const& to, int minScore, int maxScore);

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags) override;

private:

	Designator	m_from;
	Designator	m_to;
	int			m_minScore;
	int			m_maxScore;
};

} // namespace board
} // namespace cql

#include "cql_match_board.ipp"

#endif // _cql_match_board_included

// vi:set ts=3 sw=3:
