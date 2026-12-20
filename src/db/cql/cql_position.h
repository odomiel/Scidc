// ======================================================================
// Author : $Author$
// Version: $Revision: 769 $
// Date   : $Date: 2013-05-10 22:26:18 +0000 (Fri, 10 May 2013) $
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

#include "cql_designator.h"

#include "m_list.h"
#include "m_vector.h"
#include "m_function.h"

namespace db
{
	class GameInfo;
	class Board;
	class Move;
}

namespace cql {

namespace board { class Designators; }
namespace board { class State; }
namespace board { class Match; }
namespace board { class MatchRay; }
namespace move  { class Match; }

class Match;
class Relation;

class Position
{
public:

	typedef error::Type Error;
	typedef db::variant::Type Variant;
	typedef db::GameInfo GameInfo;
	typedef db::Board Board;
	typedef db::Move Move;

	Position();
	~Position();

	void reset();

	bool match(GameInfo const& info, Board const& board, Variant variant, unsigned flags);

	/// Naechster Zug fuer die Zugbedingungen (Match::setNextMove).
	static void setNextMove(Move const* move);
	// Akkumulatoren (:accumulate) gelten je Stellung; vor jeder Stellung leeren
	static void clearAccumulators();
	static Move const* nextMove();

	char const* parse(Match& match, char const* s, Error& error);
	void finish(Match& match);
	void toggleNot();

	/// ":variations"/":variationsonly" (seit 26.12.19-b18); wirken an der aeusseren Stellungsliste
	bool variations() const				{ return m_variations || m_variationsOnly; }
	bool variationsOnly() const		{ return m_variationsOnly; }
	/// Ob die Liste oder eine ihrer Teillisten ":sumrange" benutzt (seit 26.12.20-b3)
	bool usesSumRange() const;

	static Position* makeLogicalAnd(Match& match, char const*& s, Error& error);
	static Position* makeLogicalOr(Match& match, char const*& s, Error& error);

	static char const* parseUnsignedRange(char const* s, Error& error, unsigned& min, unsigned& max);
	static char const* parseSignedRange(char const* s, Error& error, int& min, int& max);

private:

	typedef mstl::list<Designator> Designators;
	typedef mstl::vector<board::Match*> BoardMatchList;
	typedef mstl::vector<move::Match*> MoveMatchList;
	typedef mstl::vector<Position*> PositionList;
	typedef mstl::function<void ()> CutFunc;

	bool doMatch(GameInfo const& info, Board const& board, Variant variant, unsigned flags);
	bool doMatchSelf(GameInfo const& info, Board const& board, Variant variant, unsigned flags);
	bool countResult(bool hit, unsigned flags);
	bool accumulate(GameInfo const& info, Board const& board, Variant variant, unsigned flags);
	bool accumulateGrouped(GameInfo const& info, Board const& board, Variant variant, unsigned flags);
	int groupKey() const;
	bool checkSumRanges() const;

	void expand(Match& match, char const* s, Error& error);
	char const* setTransformation(char const* s, unsigned keywords);

	char const* adopt(Match& match, char const* s, Error& error);
	char const* parseKeyword(Match& match, char const* s, Error& error);

	char const* parseAccumulate(Match& match, char const* s, Error& error);
	char const* parseAnd(Match& match, char const* s, Error& error);
	char const* parseCond(Match& match, char const* s, Error& error);
	char const* parseGoodBishop(Match& match, char const* s, Error& error);
	char const* parseLine(Match& match, char const* s, Error& error);
	char const* parseMatchConsecutive(Match& match, char const* s, Error& error);
	char const* parsePawnCountDifference(Match& match, char const* s, Error& error);
	char const* parsePreTransformRepetitionCount(Match& match, char const* s, Error& error);
	char const* parseRepetitionCount(Match& match, char const* s, Error& error);
	char const* parseXor(Match& match, char const* s, Error& error);
	char const* parseLogical(Match& match, char const* s, Error& error, int kind);
	char const* parseAttackCount(Match& match, char const* s, Error& error);
	char const* parseBlackCannotWin(Match& match, char const* s, Error& error);
	char const* parseBlackElo(Match& match, char const* s, Error& error);
	char const* parseBlackRating(Match& match, char const* s, Error& error);
	char const* parseBlackToMove(Match& match, char const* s, Error& error);
	char const* parseCastling(Match& match, char const* s, Error& error);
	char const* parseCut(Match& match, char const* s, Error& error);
	char const* parseIsCastling(Match& match, char const* s, Error& error);
	char const* parseCheck(Match& match, char const* s, Error& error);
	char const* parseCheckCount(Match& match, char const* s, Error& error);
	char const* parseContactCheck(Match& match, char const* s, Error& error);
	char const* parseDoubleCheck(Match& match, char const* s, Error& error);
	char const* parseElo(Match& match, char const* s, Error& error);
	char const* parseEndGame(Match& match, char const* s, Error& error);
	char const* parseEndmost(Match& match, char const* s, Error& error);
	char const* parseNotImplemented(Match& match, char const* s, Error& error);
	char const* parseEnPassant(Match& match, char const* s, Error& error);
	char const* parseEvaluation(Match& match, char const* s, Error& error);
	char const* parseExchangeEvaluation(Match& match, char const* s, Error& error);
	char const* parseExclude(Match& match, char const* s, Error& error);
	char const* parseFen(Match& match, char const* s, Error& error);
	char const* parseFiftyMoveRule(Match& match, char const* s, Error& error);
	char const* parseFlip(Match& match, char const* s, Error& error);
	char const* parseFlipColor(Match& match, char const* s, Error& error);
	char const* parseFlipDiagonal(Match& match, char const* s, Error& error);
	char const* parseFlipDihedral(Match& match, char const* s, Error& error);
	char const* parseFlipHorizontal(Match& match, char const* s, Error& error);
	char const* parseFlipOffDiagonal(Match& match, char const* s, Error& error);
	char const* parseFlipVertical(Match& match, char const* s, Error& error);
	char const* parseFollowing(Match& match, char const* s, Error& error);
	char const* parseGameIsOver(Match& match, char const* s, Error& error);
	char const* parseGappedSequence(Match& match, char const* s, Error& error);
	char const* parseHalfmoveClockLimit(Match& match, char const* s, Error& error);
	char const* parseInitial(Match& match, char const* s, Error& error);
	char const* parseInside(Match& match, char const* s, Error& error);
	char const* parseLosing(Match& match, char const* s, Error& error);
	char const* parseMarkAll(Match& match, char const* s, Error& error);
	char const* parseMatchCount(Match& match, char const* s, Error& error);
	char const* parseMate(Match& match, char const* s, Error& error);
	char const* parseMatingMaterial(Match& match, char const* s, Error& error);
	char const* parseMaxSwapEvaluation(Match& match, char const* s, Error& error);
	char const* parseMoveEvaluation(Match& match, char const* s, Error& error);
	char const* parseMoveFrom(Match& match, char const* s, Error& error);
	char const* parseMoveNumber(Match& match, char const* s, Error& error);
	char const* parseMoveTo(Match& match, char const* s, Error& error);
	char const* parseNoAnnotate(Match& match, char const* s, Error& error);
	char const* parseNoCastling(Match& match, char const* s, Error& error);
	char const* parseNoCheck(Match& match, char const* s, Error& error);
	char const* parseNoContactCheck(Match& match, char const* s, Error& error);
	char const* parseNoDoubleCheck(Match& match, char const* s, Error& error);
	char const* parseNoEndGame(Match& match, char const* s, Error& error);
	char const* parseNoEnpassant(Match& match, char const* s, Error& error);
	char const* parseNoMate(Match& match, char const* s, Error& error);
	char const* parseNoMatingMaterial(Match& match, char const* s, Error& error);
	char const* parseNoStalemate(Match& match, char const* s, Error& error);
	char const* parseNot(Match& match, char const* s, Error& error);
	char const* parseOr(Match& match, char const* s, Error& error);
	char const* parsePattern(Match& match, char const* s, Error& error);
	char const* parsePieceCount(Match& match, char const* s, Error& error);
	char const* parsePawnCount(Match& match, char const* s, Error& error);
	char const* parseHalfmoveClock(Match& match, char const* s, Error& error);
	char const* parseHalfmoveNumber(Match& match, char const* s, Error& error);
	char const* parseIsCheck(Match& match, char const* s, Error& error);
	char const* parseCaptureForced(Match& match, char const* s, Error& error);
	char const* parseFivefoldRepetition(Match& match, char const* s, Error& error);
	char const* parseForced(Match& match, char const* s, Error& error);
	char const* parseInsideVariation(Match& match, char const* s, Error& error);
	char const* parseIsContactCheck(Match& match, char const* s, Error& error);
	char const* parseIsDoubleCheck(Match& match, char const* s, Error& error);
	char const* parseIsIllegal(Match& match, char const* s, Error& error);
	char const* parseIsInvalid(Match& match, char const* s, Error& error);
	char const* parseIsMate(Match& match, char const* s, Error& error);
	char const* parseIsNull(Match& match, char const* s, Error& error);
	char const* parseIsStalemate(Match& match, char const* s, Error& error);
	char const* parseMustCapture(Match& match, char const* s, Error& error);
	char const* parseOpposition(Match& match, char const* s, Error& error);
	char const* parseTakesLastPiece(Match& match, char const* s, Error& error);
	char const* parseThreefoldRepetition(Match& match, char const* s, Error& error);
	char const* parseNumberRange(Match& match, char const* s, Error& error, int kind);
	char const* addMoveMatch(Match& match, char const* s, move::Match* m);
	char const* addBoardMatch(Match& match, char const* s, board::Match* m);

public:

	/// Jede Stellung an Schluessel mit Gedaechtnis weiterreichen
	/// (board::Match::observe), bevor ausgewertet wird.
	void observe(db::GameInfo const& info, db::Board const& board, unsigned flags);

private:

	char const* parsePieceDrop(Match& match, char const* s, Error& error);
	char const* parsePower(Match& match, char const* s, Error& error);
	char const* parsePowerDifference(Match& match, char const* s, Error& error);
	char const* parsePreceding(Match& match, char const* s, Error& error);
	char const* parsePreTransformMatchCount(Match& match, char const* s, Error& error);
	char const* parsePromote(Match& match, char const* s, Error& error);
	char const* parseRay(Match& match, char const* s, Error& error);
	char const* parseRayAttack(Match& match, char const* s, Error& error);
	char const* parseRayDiagonal(Match& match, char const* s, Error& error);
	char const* parseRayHorizontal(Match& match, char const* s, Error& error);
	char const* parseRayOrthogonal(Match& match, char const* s, Error& error);
	char const* parseRayVertical(Match& match, char const* s, Error& error);
	char const* parseRelation(Match& match, char const* s, Error& error);
	char const* parseRepetition(Match& match, char const* s, Error& error);
	char const* parseReset(Match& match, char const* s, Error& error);
	char const* parseResult(Match& match, char const* s, Error& error);
	char const* parseSequence(Match& match, char const* s, Error& error);
	char const* parseShift(Match& match, char const* s, Error& error);
	char const* parseShiftDiagonal(Match& match, char const* s, Error& error);
	char const* parseShiftHorizontal(Match& match, char const* s, Error& error);
	char const* parseShiftMainDiagonal(Match& match, char const* s, Error& error);
	char const* parseShiftOffDiagonal(Match& match, char const* s, Error& error);
	char const* parseShiftVertical(Match& match, char const* s, Error& error);
	char const* parseStalemate(Match& match, char const* s, Error& error);
	char const* parseSumRange(Match& match, char const* s, Error& error);
	char const* parseTagMatch(Match& match, char const* s, Error& error);
	char const* parseTerminal(Match& match, char const* s, Error& error);
	char const* parseVariant(Match& match, char const* s, Error& error);
	char const* parseVariations(Match& match, char const* s, Error& error);
	char const* parseVariationsOnly(Match& match, char const* s, Error& error);
	char const* parseWhiteCannotWin(Match& match, char const* s, Error& error);
	char const* parseWhiteElo(Match& match, char const* s, Error& error);
	char const* parseWhiteRating(Match& match, char const* s, Error& error);
	char const* parseWhiteToMove(Match& match, char const* s, Error& error);

	char const* parseRay(Match& match, char const* s, Error& error, cql::board::MatchRay* ray);

	BoardMatchList			m_boardMatchList;
	MoveMatchList			m_moveMatchList;
	PositionList			m_positionList;
	Relation*				m_relation;
	Position*				m_cutExpression;
	Position*				m_excludeExpression;	// ":exclude (position ...)", seit 26.12.15
	board::Designators*	m_designators;
	board::State*			m_state;
	board::State*			m_finalState;
	bool						m_not;
	bool						m_preceding;
	bool						m_variations;
	bool						m_variationsOnly;
	bool						m_logicalSumRange;	// eine :and/:or/:xor/:cond-Teilliste benutzt :sumrange
	CutFunc					m_cutFunc;
	CutFunc					m_excludeFunc;
	bool						m_cutSelf;			// ":cut" ohne Teilliste: trifft die Liste, endet die Suche
	bool						m_excludeSelf;		// ":exclude" ohne Teilliste
	int						m_resetAccumulator;	// ":reset name", -1 ohne
	unsigned					m_matchCount;
	unsigned					m_minMatchCount;
	unsigned					m_maxMatchCount;
	bool						m_hasMatchCount;	// ":matchcount" ausdruecklich angegeben
	// seit 26.12.12-b14: ":accumulate[*] name" und ":sumrange name bereich"
	struct SumRange { unsigned index; unsigned min; unsigned max; };
	typedef mstl::vector<SumRange> SumRanges;
	int						m_accumulator;		// Index, -1 ohne
	bool						m_colorSwapped;	// Kopie mit Farbwechsel (fuer :accumulate*)
	SumRanges				m_sumRanges;
	// seit 26.12.12-b12: ":repetitioncount" zaehlt die laufende Folge
	// getroffener Stellungen statt aller; ":pretransform..." zaehlt je
	// transformierter Kopie getrennt
	bool						m_countRepetition;
	bool						m_pretransform;
	unsigned					m_run;
	unsigned					m_maxRun;
	unsigned					m_minMoveNumber;
	unsigned					m_maxMoveNumber;
	unsigned					m_transformations;
	// seit 26.12.12-b5: transformierte Fassungen dieser Liste (je eine neu
	// eingelesene Kopie, ODER-verknuepft); m_isCopy verhindert, dass eine
	// Kopie ihre eigenen Transformationsschluessel noch einmal ausfaltet,
	// m_dead markiert eine Kopie, deren Figurenangabe leer geworden ist
	PositionList			m_transformed;
	bool						m_isCopy;
	// seit 26.12.19-b1: ":reset" leert den Zaehler je Schritt der zuletzt
	// genannten Transformation; dafuer merkt sich jede Kopie ihre
	unsigned					m_lastTransformation;	// Bits des letzten Schluessels
	int8_t					m_dx, m_dy, m_dihedral;	// Transformation dieser Kopie
	bool						m_flipped;
	bool						m_dead;
};

} // namespace cql

// vi:set ts=3 sw=3:
