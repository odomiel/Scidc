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

#ifndef _cql_match_included
#define _cql_match_included

#include "cql_common.h"

#include "m_match.h"
#include "m_list.h"
#include "m_vector.h"
#include "m_pair.h"

namespace db
{
	class GameInfo;
	class Board;
	class Move;
	class TagSet;
}

namespace cql {

namespace info { class Match; }

class Position;
class Designator;

class Match
{
public:

	enum Section
	{
		Section_None		= 0,
		Section_GameInfo	= 1 << 0,
		Section_Moves		= 1 << 1,
		Section_Positions	= 1 << 2,
		Section_Comments	= 1 << 3,
		Section_Flags		= 1 << 4,
		Section_Tags		= 1 << 5,	///< PGN-Tags der Partiedaten (:tag), seit 26.12.12
		Section_GameEnd	= 1 << 6,	///< Endstellung der Hauptlinie ("end-N"), seit 26.12.12
		Section_Invalid	= 1 << 7,	///< ungueltige Zuege der Partie (invalidmove), seit 26.12.15
		Section_Sequence	= 1 << 8,	///< Folgen: Stellungen vorab anlegen (GameLine), seit 26.12.15
		Section_Legality	= 1 << 9,	///< Zulaessigkeit der Zuege (:isillegal/:isinvalid), seit 26.12.19
		Section_PlayerData = 1 << 10,	///< Titel, Verband, Wertung ausser Elo: in Scid-Formaten nur in den Tags, seit 26.12.19-b8
		Section_Variations = 1 << 11,	///< auch in Varianten suchen (:variations/:variationsonly), seit 26.12.19-b18
	};

	typedef mstl::pair<char const*, char const*> Range;
	typedef mstl::vector<Range> Ranges;
	typedef error::Type Error;

	Match();
	~Match();

	/// Returns the affected sections for this search.
	/// May be zero if search is empty.
	unsigned sections() const;

	/// Returns whether given expression complies with CQL standard.
	bool isStandard() const;

	/// Use this method after match of initial board position. Returns false if never matching.
	bool proceed() const;

	/// ":exclude" kommt vor (seit 26.12.15): der Treiber laeuft die Partie
	/// auch nach einem Treffer bis zum Ende ab, denn ein spaeteres
	/// ":exclude" schliesst sie trotzdem aus.
	bool hasExclude() const;
	/// Ein ":exclude" hat in dieser Partie getroffen: die Partie scheidet aus.
	bool excluded() const;

	/// PGN-Tags der aktuellen Partie fuer ":tag" (Section_Tags); gilt bis
	/// zum naechsten Aufruf. Ohne Tags trifft ":tag" nie.
	static void setTags(db::TagSet const* tags);
	/// Kommentare der aktuellen Partie fuer ":comment" (Section_Comments)
	static void setComments(mstl::vector<mstl::string> const* comments);
	/// Ob die aktuelle Partie einen ungueltigen Zug enthaelt (Section_Invalid;
	/// -1 = unbekannt)
	static void setInvalidMoves(int state);
	/// Ob die aktuelle Partie in dieser Sitzung angefuegt wurde ("added")
	static void setAdded(bool added);

	/// Tags aus ":forany" (hoechstens zwei, nur in der obersten Liste; seit
	/// 26.12.15). Der Treiber laeuft die Abfrage je Bindung einmal.
	unsigned countTags() const;
	Designator const& tagDesignator(unsigned i) const;
	/// Halbzugnummer der Endstellung der Hauptlinie (Section_GameEnd).
	static void setEndPly(unsigned ply);

	/// Der naechste Zug der Stellung, die als naechstes ausgewertet wird
	/// (0 in der Endstellung). Zugbedingungen beziehen sich auf ihn, wie es
	/// die Hilfe beschreibt -- bis 26.12.12-b10 galten sie dem Zug, der zur
	/// Stellung fuehrte.
	static void setNextMove(db::Move const* move);

	/// Use this method at start of game. Returns false if never matching.
	/// Use only if game information section is involved.
	bool match(db::GameInfo const& info, db::variant::Type variant, unsigned gameNo);

	/// Use this method for intial board and each board position after making
	/// a move. Use only if board (position) section is involved. Set the
	/// next move with setNextMove() before.
	bool match(	db::GameInfo const& info,
					db::Board const& board,
					db::variant::Type variant,
					unsigned flags);

	/// Use this method after starting a variation. Returns false if
	/// variation cannot match.
	bool beginVariation();

	/// Use this method before ending a variation.
	void endVariation();

	/// Parse given expression, and either return the string position
	/// where first error is detected, or the position after expression.
	char const* parse(char const* s, Error& error);

	/// Returns all sub-expressions which do not comply with CQL standard.
	Ranges const& nonStandardRanges() const;

	friend class Position;
	class Logical;

private:

	typedef mstl::vector<info::Match*> MatchGameInfoList;
	typedef mstl::vector<Position*> MatchPositionList;
	typedef mstl::vector<Match::Logical*> MatchLogicalList;

	Match(bool isTopLevel);

	bool doMatch(db::GameInfo const& info, db::variant::Type variant, unsigned gameNo);

	void reset();
	void addPosition(Position* position);
	void cut();
	void exclude();

	char const* parseAnd(char const* s, Error& error);
	char const* parseBody(char const* s, Error& error);
	enum ListMode { List_And, List_Or, List_Xor };

	char const* parseMatchList(char const* s, Error& error, ListMode mode);
	char const* parseXor(char const* s, Error& error);
	char const* parseCond(char const* s, Error& error);
	char const* parseEitherColor(char const* s, Error& error);
	char const* parseTag(char const* s, Error& error);
	char const* applyEitherColor(char const* start, Error& error,
											unsigned nInfo, unsigned nLogical, unsigned nPositions);
	char const* parseSubMatch(char const* s, Error& error, Match& sub);
	void negateLast(Match& sub);
	char const* parseAnnotator(char const* s, Error& error);
	char const* parseBirthYear(char const* s, Error& error);
	char const* parseBlackBirthYear(char const* s, Error& error);
	char const* parseBlackCountry(char const* s, Error& error);
	char const* parseBlackDeathYear(char const* s, Error& error);
	char const* parseBlackElo(char const* s, Error& error);
	char const* parseBlackGender(char const* s, Error& error);
	char const* parseBlackIsComputer(char const* s, Error& error);
	char const* parseBlackIsHuman(char const* s, Error& error);
	char const* parseBlackPlayer(char const* s, Error& error);
	char const* parseBlackRating(char const* s, Error& error);
	char const* parseBlackTitle(char const* s, Error& error);
	char const* parseComment(char const* s, Error& error);
	char const* parseCountry(char const* s, Error& error);
	char const* parseDate(char const* s, Error& error);
	char const* parseDeathYear(char const* s, Error& error);
	char const* parseEco(char const* s, Error& error);
	char const* parseElo(char const* s, Error& error);
	char const* parseEventCategory(char const* s, Error& error);
	char const* parseGoodGame(char const* s, Error& error);
	char const* parseEvent(char const* s, Error& error);
	char const* parseEventCountry(char const* s, Error& error);
	char const* parseEventDate(char const* s, Error& error);
	char const* parseEventMode(char const* s, Error& error);
	char const* parseEventType(char const* s, Error& error);
	char const* parseForAny(char const* s, Error& error);
	char const* parseGameNumber(char const* s, Error& error);
	char const* parseGender(char const* s, Error& error);
	char const* parseHasAnnotation(char const* s, Error& error);
	char const* parseHasComments(char const* s, Error& error);
	char const* parseHasMarkers(char const* s, Error& error);
	char const* parseHasSpecialMarkers(char const* s, Error& error);
	char const* parseHasVariations(char const* s, Error& error);
	char const* parseIsChess960(char const* s, Error& error);
	char const* parseIsComputer(char const* s, Error& error);
	char const* parseIsHuman(char const* s, Error& error);
	char const* parseIsShuffleChess(char const* s, Error& error);
	char const* parseLanguage(char const* s, Error& error);
	char const* parseNot(char const* s, Error& error);
	char const* parseOr(char const* s, Error& error);
	char const* parseOutput(char const* s, Error& error);
	char const* parsePgn(char const* s, Error& error);
	char const* parsePlayer(char const* s, Error& error);
	char const* parsePlyCount(char const* s, Error& error);
	char const* parsePosition(char const* s, Error& error);
	char const* parseRating(char const* s, Error& error);
	char const* parseResult(char const* s, Error& error);
	char const* parseRound(char const* s, Error& error);
	char const* parseSubround(char const* s, Error& error);
	char const* parseAverageRating(char const* s, Error& error);
	char const* parseAverageRatingBoth(char const* s, Error& error);
	char const* parseAverageRating(char const* s, Error& error, bool bothRequired);
	char const* parseRatingDifference(char const* s, Error& error);
	char const* parseSite(char const* s, Error& error);
	char const* parseStartPosition(char const* s, Error& error);
	char const* parseTermination(char const* s, Error& error);
	char const* parseTimeMode(char const* s, Error& error);
	char const* parseTitle(char const* s, Error& error);
	char const* parseVariant(char const* s, Error& error);
	char const* parseWhiteBirthYear(char const* s, Error& error);
	char const* parseWhiteCountry(char const* s, Error& error);
	char const* parseWhiteDeathYear(char const* s, Error& error);
	char const* parseWhiteElo(char const* s, Error& error);
	char const* parseWhiteGender(char const* s, Error& error);
	char const* parseWhiteIsComputer(char const* s, Error& error);
	char const* parseWhiteIsHuman(char const* s, Error& error);
	char const* parseWhitePlayer(char const* s, Error& error);
	char const* parseWhiteRating(char const* s, Error& error);
	char const* parseWhiteTitle(char const* s, Error& error);
	char const* parseYear(char const* s, Error& error);

	bool						m_isTopLevel;
	mstl::vector<Designator*>	m_tagDesignators;
	bool						m_hasRelation;	// eine Stellungsliste nutzt :relation
	bool						m_not;
	bool						m_isStandard;
	bool						m_proceed;
	bool						m_hasExclude;
	bool						m_excluded;
	bool						m_eitherColor;			// :eithercolor in der laufenden Liste
	bool						m_ignoreEitherColor;	// Liste ist schon eine der beiden Farben
	unsigned					m_sections;
	unsigned					m_idn;
	MatchLogicalList		m_matchLogicalList;
	MatchGameInfoList		m_matchGameInfoList;
	MatchPositionList		m_matchPositionList;
	mstl::vector<bool>	m_positionFound;	// je Stellungsliste: hat in dieser Partie getroffen
	Ranges					m_ranges;
};

} // namespace cql

#include "cql_match.ipp"

#endif // _cql_match_included

// vi:set ts=3 sw=3:
