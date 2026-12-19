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

#ifndef _cql_match_info_included
#define _cql_match_info_included

#include "db_game_info.h"

#include "m_match.h"
#include "m_bitset.h"
#include "m_vector.h"
#include "m_string.h"

namespace db   { class GameInfo; class TagSet; }
namespace mstl { class bitset; }

namespace cql {
namespace info {

class Match
{
public:

	typedef db::GameInfo GameInfo;
	typedef db::variant::Type Variant;

	virtual ~Match() = 0;
	virtual bool match(GameInfo const& info, Variant variant, unsigned gameNumber) = 0;
};


class Annotator : public Match
{
public:

	Annotator(char const* s, char const* e, bool ignoreCase);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	mstl::pattern m_pattern;
	bool m_ignoreCase;
};


class Player : public Match
{
public:

	Player(char const* s, char const* e, unsigned colors, bool ignoreCase);

	mstl::pattern const& pattern() const;

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	mstl::pattern	m_pattern;
	unsigned			m_colors;
	bool				m_ignoreCase;
};


class Event : public Match
{
public:

	Event(char const* s, char const* e, bool ignoreCase);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	mstl::pattern m_pattern;
	bool m_ignoreCase;
};


class Site : public Match
{
public:

	Site(char const* s, char const* e, bool ignoreCase);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	mstl::pattern m_pattern;
	bool m_ignoreCase;
};


class Rating : public Match
{
public:

	Rating(db::rating::Type ratingType, uint16_t minScore, uint16_t maxScore, unsigned colors);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	db::rating::Type	m_ratingType;
	unsigned				m_colors;
	uint16_t				m_minScore;
	uint16_t				m_maxScore;
};


class Date : public Match
{
public:

	Date(db::Date const& min, db::Date const& max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	db::Date m_min;
	db::Date m_max;
};


class Eco : public Match
{
public:

	// Grundcodes als Zahl 0..499 (A00 = 0, E99 = 499); erweiterte Codes
	// zaehlen zu ihrem Grundcode
	Eco(unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_min;
	unsigned m_max;
};


class EventCountry : public Match
{
public:

	EventCountry(mstl::bitset const& countries);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	mstl::bitset m_countries;
};


class EventDate : public Match
{
public:

	EventDate(db::Date const& min, db::Date const& max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	db::Date m_min;
	db::Date m_max;
};


class EventMode : public Match
{
public:

	EventMode(unsigned modes);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_modes;
};


class EventType : public Match
{
public:

	EventType(unsigned types);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_types;
};


class Country : public Match
{
public:

	Country(unsigned colors, mstl::bitset const& countries);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned			m_colors;
	mstl::bitset 	m_countries;
};


class GameNumber : public Match
{
public:

	GameNumber(unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_min;
	unsigned m_max;
};


struct HasAnnotation : public Match
{
	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;
};


// Mit Sprachliste: der Index fuehrt nur zwei Bits je Partie (Englisch,
// andere Sprache). "en" prueft das erste, jede andere Sprache und "yy" das
// zweite -- ein Vorfilter, keine genaue Pruefung. langFlags == 0 heisst
// "irgendein Kommentar".
class HasComments : public Match
{
public:

	// sprachunabhaengige Kommentare ("xx") fuehrt der Index nicht: jede
	// kommentierte Partie passt
	enum { AnyLanguage = 1u << 31 };

	HasComments(unsigned langFlags = 0);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_langFlags;
};


struct HasVariation : public Match
{
	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;
};


class GameMarkers : public Match
{
public:

	GameMarkers(unsigned flags);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_flags;
};


class Gender : public Match
{
public:

	Gender(unsigned colors, db::sex::ID sex);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned		m_colors;
	db::sex::ID	m_sex;
};


class IsComputer : public Match
{
public:

	IsComputer(unsigned colors);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_colors;
};


class IsHuman : public Match
{
public:

	IsHuman(unsigned colors);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_colors;
};


struct IsChess960 : public Match
{
	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;
};


struct IsShuffleChess : public Match
{
	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;
};


class PlyCount : public Match
{
public:

	PlyCount(unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_min;
	unsigned m_max;
};


class StartPosition : public Match
{
public:

	typedef mstl::bitset Positions;

	StartPosition(Positions positions);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	Positions	m_positions;
	bool			m_none;
};


class Result : public Match
{
public:

	Result(unsigned results);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_results;
};


// Runde im Bereich [min, max]; 0 heisst "ohne Rundenangabe". Mit subround
// != 0 die alte Schreibweise "3.2" (eine Runde, eine Unterrunde).
class Round : public Match
{
public:

	Round(unsigned min, unsigned max, unsigned subround = 0);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_min;
	unsigned m_max;
	unsigned m_subround;
};

// Unterrunde im Bereich [min, max]; 0 heisst "ohne Unterrunde". Partien ohne
// Runde passen nie (Hilfe zu :subround).
class Subround : public Match
{
public:

	Subround(unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_min;
	unsigned m_max;
};

// Durchschnitt der Wertungen beider Spieler (:averagerating). Hat nur einer
// eine Wertung, gilt diese -- ausser bei bothRequired (:averagerating*).
// Ein leerer Bereich ("-") verlangt Partien, in denen keiner eine hat.
class AverageRating : public Match
{
public:

	AverageRating(db::rating::Type ratingType, unsigned min, unsigned max, bool bothRequired);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	db::rating::Type	m_ratingType;
	unsigned				m_min;
	unsigned				m_max;
	bool					m_bothRequired;
};

// Betrag des Wertungsunterschieds; beide Spieler brauchen eine Wertung.
class RatingDifference : public Match
{
public:

	RatingDifference(db::rating::Type ratingType, unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	db::rating::Type	m_ratingType;
	unsigned				m_min;
	unsigned				m_max;
};

// :tag -- ein Tag der Partiedaten, dessen Name passt (leer = jeder) und
// dessen Wert das Muster trifft (ohne Muster: jeder Wert). Die Tags setzt
// der Treiber je Partie ueber Match::setTags (Section_Tags).
class Tag : public Match
{
public:

	Tag(mstl::string const& name, mstl::string const& value, bool hasValue, bool ignoreCase);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

	static void setCurrent(db::TagSet const* tags);
	static db::TagSet const* current() { return m_current; }

private:

	bool matchValue(mstl::string const& value) const;

	mstl::string	m_name;
	mstl::pattern	m_value;
	bool				m_hasValue;
	bool				m_ignoreCase;

	static db::TagSet const* m_current;
};

// :comment "muster" -- ein Kommentar der Partie enthaelt das Muster (seit
// 26.12.15; vorher eine eigene Kommentarphase, die der Treiber nie aufrief).
// Die Kommentare setzt der Treiber je Partie (Section_Comments).
class Comment : public Match
{
public:

	typedef mstl::vector<mstl::string> Comments;

	Comment(mstl::string const& pattern);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

	static void setCurrent(Comments const* comments);

private:

	mstl::pattern m_pattern;

	static Comments const* m_current;
};

// :eventcategory -- FIDE-Kategorie aus dem Tag "EventCategory" (arabisch oder
// roemisch); 0 heisst "ohne Angabe". Seit 26.12.15, braucht Section_Tags.
class EventCategory : public Match
{
public:

	EventCategory(unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

	static unsigned parseValue(char const* s, char const* e);

private:

	unsigned m_min;
	unsigned m_max;
};

// :goodgame -- die Abkuerzung aus der Hilfe (Bedenkzeit, keine Simultan-
// partie, Laenge, kein kurzes Remis, Titel oder Wertung). Seit 26.12.15.
struct GoodGame : public Match
{
	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;
};

// :annotator "" -- Partien ohne Kommentator
struct NoAnnotator : public Match
{
	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;
};


class SpecialGameMarkers : public Match
{
public:

	enum
	{
		Flag_Added			= ::db::GameInfo::Flag_Last << 1,
		Flag_InvalidMove	= Flag_Added << 1,	///< seit 26.12.15, Treiber (Section_Moves)
	};

	SpecialGameMarkers(unsigned flags);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

	/// Ob die aktuelle Partie einen ungueltigen Zug enthaelt; -1 = unbekannt
	static void setInvalidMoves(int state);
	/// Ob die aktuelle Partie in dieser Sitzung angefuegt wurde (Database::isAdded); seit 26.12.20-b1
	static void setAdded(bool added);

private:

	unsigned m_flags;

	static int m_invalidMoves;
	static bool m_added;
};


class Termination : public Match
{
public:

	Termination(unsigned reasons);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_reasons;
};


class TimeMode : public Match
{
public:

	TimeMode(unsigned modes);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_modes;
};


class Title : public Match
{
public:

	Title(unsigned titles, unsigned colors);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_titles;
	unsigned m_colors;
};


class Variant : public Match
{
public:

	// Bits: die Hauptvarianten (variant::Normal ... variant::Losers), dazu
	// eigene fuer die beiden Antichess-Spielarten
	enum
	{
		Suicide	= 1 << db::variant::NumberOfVariants,
		Giveaway	= 1 << (db::variant::NumberOfVariants + 1),
	};

	Variant(unsigned variants);

	bool match(GameInfo const& info, Match::Variant variant, unsigned gameNumber) override;

private:

	unsigned m_variants;
};


class Year : public Match
{
public:

	Year(unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_min;
	unsigned m_max;
};


class BirthYear : public Match
{
public:

	BirthYear(unsigned colors, unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_colors;
	unsigned m_min;
	unsigned m_max;
};


class DeathYear : public Match
{
public:

	DeathYear(unsigned colors, unsigned min, unsigned max);

	bool match(GameInfo const& info, Variant variant, unsigned gameNumber) override;

private:

	unsigned m_colors;
	unsigned m_min;
	unsigned m_max;
};

} // namespace info
} // namespace cql

#include "cql_match_info.ipp"

#endif // _cql_match_info_included

// vi:set ts=3 sw=3:
