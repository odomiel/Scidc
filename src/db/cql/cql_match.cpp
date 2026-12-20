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

#include "cql_match.h"
#include "cql_transform.h"
#include "cql_match_info.h"
#include "cql_position.h"
#include "cql_match_board.h"

#include "db_game_info.h"
#include "db_board.h"

#include "m_utility.h"
#include "m_algorithm.h"
#include "m_auto_ptr.h"
#include "m_bit_functions.h"
#include "m_string.h"
#include "m_vector.h"
#include "m_bitset.h"

#include <cctype>
#include <cstring>
#include <stdio.h>
#include <cstdlib>

using namespace cql;
using namespace cql::error;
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

typedef char const* (Match::*MatchMeth)(char const* s, error::Type& error);

struct MatchPair
{
	MatchPair(char const* s, MatchMeth f) :keyword(s), func(f) {}

	bool operator<(mstl::string const& s) const { return keyword < s; }

	mstl::string	keyword;
	MatchMeth		func;
};

} // namespace


class Match::Logical
{
public:

	typedef mstl::vector<Match*> MatchList;

	virtual ~Logical() { ::deleteAll(m_list.begin(), m_list.end()); }

	Match& pushBack()
	{
		m_list.push_back(new Match(false));
		return *m_list.back();
	}

	virtual bool match(GameInfo const& info, variant::Type variant, unsigned gameNo) = 0;

	MatchList m_list;
};


// Unbenannter Namensraum: cql_position.cpp definiert eigene logical::And/Or mit
// anderem Aufbau. Bis 26.12.12 lagen beide im selben Namensraum (ODR-Verstoss);
// es fiel erst auf, als CQL tatsaechlich gebunden wurde.
namespace {
namespace logical {

struct And : public Match::Logical
{
	bool match(GameInfo const& info, variant::Type variant, unsigned gameNo)
	{
		MatchList::iterator i = m_list.begin();
		MatchList::iterator e = m_list.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(info, variant, gameNo))
				return false;
		}

		return true;
	}
};


struct Or : public Match::Logical
{
	bool match(GameInfo const& info, variant::Type variant, unsigned gameNo)
	{
		MatchList::iterator i = m_list.begin();
		MatchList::iterator e = m_list.end();

		// bis 26.12.12 "if (!...) return true": wahr, sobald eine Liste
		// nicht traf
		for ( ; i != e; ++i)
		{
			if ((*i)->match(info, variant, gameNo))
				return true;
		}

		return false;
	}
};

// Genau eine Unterliste trifft (seit 26.12.12; vorher unbekannt)
struct Xor : public Match::Logical
{
	bool match(GameInfo const& info, variant::Type variant, unsigned gameNo)
	{
		unsigned count = 0;

		for (MatchList::iterator i = m_list.begin(), e = m_list.end(); i != e; ++i)
		{
			if ((*i)->match(info, variant, gameNo) && ++count > 1)
				return false;
		}

		return count == 1;
	}
};


// Paare aus Bedingung und Ausdruck; die erste zutreffende Bedingung
// entscheidet. Bei ungerader Zahl ist die letzte Liste der Ausdruck fuer den
// Fall, dass keine Bedingung trifft (Hilfe zu :cond). Seit 26.12.12.
struct Cond : public Match::Logical
{
	bool match(GameInfo const& info, variant::Type variant, unsigned gameNo)
	{
		unsigned n = m_list.size();

		for (unsigned i = 0; i + 1 < n; i += 2)
		{
			if (m_list[i]->match(info, variant, gameNo))
				return m_list[i + 1]->match(info, variant, gameNo);
		}

		if (n % 2)
			return m_list[n - 1]->match(info, variant, gameNo);

		return false;
	}
};

} // namespace logical
} // namespace


// Farbbit fuer die einfarbigen Schluessel (":whiteelo" usw.); ein
// Farbwechsel im Kontext (":eithercolor", ":flipcolor") tauscht es
static unsigned
colorBit(color::ID color)
{
	return 1u << (transform::swapsColors() ? color ^ 1 : color);
}


namespace mstl {

inline
static bool
operator<(mstl::string const& lhs, MatchPair const& rhs)
{
	return lhs < rhs.keyword;
}

} // namespace mstl


inline static bool
isEqual(char const* s, char const* e, char const* str, unsigned len)
{
	return len == unsigned(e - s) && strncmp(s, str, len) == 0;
}


inline static bool
isDelim(char c)
{
	return isspace(c) || c == '\0' || c == '(' || c == ')' || c == ';' || c == ',';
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
		while (::isspace(*s))
			++s;

		if (*s != ';')
			return s;

		while (*s != '\n' && *s != '\0')
			++s;
	}
}


// Liest das Argument der Namensschluessel (:player, :event, ...). "..." ist
// ein Muster (Pattern-Matching), ein Wort ohne Anfuehrungszeichen eine
// Teilzeichenkette ohne Gross/Klein -- so beschreibt es die Hilfe. Liefert 0
// bei fehlendem Argument. Bis 26.12.12 hiess das skipPattern: es blieb am
// oeffnenden Anfuehrungszeichen stehen (jedes Muster: Pattern_Expected), das
// Muster begann vor den Leerzeichen, und ein Wort musste vollstaendig passen.
static char const*
readPattern(char const* s, mstl::string& pattern, bool& ignoreCase)
{
	s = skipSpaces(s);

	if (*s == '"')
	{
		char const* t = s + 1;

		while (*t && *t != '\n' && *t != '"')
			++t;

		if (*t != '"' || t == s + 1)
			return 0;

		pattern.assign(s + 1, t - s - 1);
		ignoreCase = false;
		return t + 1;
	}

	char const* t = skipToDelim(s);

	if (t == s)
		return 0;

	pattern.assign("*", 1);
	pattern.append(s, t - s);
	pattern.append("*", 1);
	ignoreCase = true;
	return t;
}


static unsigned
lengthOfKeyword(char const* s)
{
	char const* t = s;

	// Ziffern gehoeren dazu ("ischess960"); bis 26.12.12 nur Buchstaben
	while (::isalnum(*t))
		++t;

	if (*t == '*')	// ":averagerating*"
		++t;

	return t - s;
}


inline static bool
matchKeyword(char const* s, char const* word, unsigned len)
{
	return *s == ':' && ::strncmp(s + 1, word, len) == 0 && !::isalnum(s[len]);
}


// Ein Datum "JJJJ-MM-TT" mit Versaetzen (+1y, -2m, +3d), oder ein blosses
// Jahr "JJJJ" (nicht in der Hilfe beschrieben, aber im Beispiel zu
// :eventdate benutzt). Ein Jahr steht als untere Grenze fuer den ganzen
// Jahrgang einschliesslich unvollstaendiger Daten (Date(y)), als obere fuer
// den 31.12. Bis 26.12.12 nahm der Leser nur das volle Datum, und das
// Vorzeichen eines Versatzes las er ein Zeichen zu frueh (t[-1]): "+1m"
// zog einen Monat ab.
static char const*
parseDate(char const* s, error::Type& error, Date& date, bool upper)
{
	if (!::isdigit(s[0]) || !::isdigit(s[1]) || !::isdigit(s[2]) || !::isdigit(s[3]))
	{
		error = Invalid_Date;
		return s;
	}

	unsigned y = ::strtoul(s, 0, 10);

	if (s[4] != '-' || !::isdigit(s[5]))
	{
		if (!::isDelim(s[4]))
		{
			error = Invalid_Date;
			return s;
		}

		if (y < Date::MinYear || Date::MaxYear < y)
		{
			error = Illegal_Date;
			return s;
		}

		if (upper)
			date.setYMD(y, 12, 31);
		else
			date = Date(y);

		return s + 4;
	}

	if (	!::isdigit(s[6])
		|| s[7] != '-'
		|| !::isdigit(s[8])
		|| !::isdigit(s[9]))
	{
		error = Invalid_Date;
		return s;
	}

	unsigned m = ::strtoul(s + 5, 0, 10);
	unsigned d = ::strtoul(s + 8, 0, 10);

	if (!date.setYMD(y, m, d))
	{
		error = Illegal_Date;
		return s;
	}

	char const *t = s + 10;

	while (*t == '+' || *t == '-')
	{
		if (!::isdigit(t[1]))
		{
			error = Illegal_Date_Offset;
			return t;
		}

		char* e;
		int offs = int(::strtoul(t + 1, &e, 10))*(*t == '+' ? +1 : -1);
		bool ok = true;

		switch (*e)
		{
			case 'y': ok = date.addYears(offs); break;
			case 'm': ok = date.addMonths(offs); break;
			case 'd': ok = date.addDays(offs); break;

			default:
				error = Invalid_Date;
				return t;
		}

		if (!ok)
		{
			error = Illegal_Date;
			return t;
		}

		t = e + 1;
	}

	if (!::isDelim(*t) && *t != '.')
	{
		error = Invalid_Date;
		return t;
	}

	return t;
}


// Ein Datumsbereich nach der Hilfe zu :date: ein Datum, ein Datum mit
// Vergleichsoperator, zwei Daten (beide eingeschlossen, in beliebiger
// Reihenfolge), "a .. b" (a eingeschlossen, b nicht), dazu "*" (jedes
// vorhandene Datum) und "-"/Gedankenstrich (kein Datum). Bis 26.12.12 war
// nur die erste Form erreichbar: ".." musste direkt am Datum stehen, die
// Grenzen wurden bei richtiger Reihenfolge vertauscht ("max > min"), und
// Operatoren, "*" und "-" kannte der Leser nicht.
static char const*
parseDates(char const* s, error::Type& error, Date& min, Date& max)
{
	s = skipSpaces(s);

	if (*s == '*' && ::isDelim(s[1]))
	{
		min = Date(Date::MinYear);
		max = Date(Date::MaxYear, 12, 31);
		return s + 1;
	}

	if (s[0] == '-' && ::isDelim(s[1]))
	{
		min = max = Date();
		return s + 1;
	}

	if (s[0] == '\xe2' && s[1] == '\x80' && s[2] == '\x93' && ::isDelim(s[3]))
	{
		min = max = Date();
		return s + 3;
	}

	if (*s == '<' || *s == '>')
	{
		bool less = (*s == '<');
		bool equal = (s[1] == '=');
		char const* t = s + (equal ? 2 : 1);
		Date date;

		// "<" und ">=" brauchen die untere Grenze eines Jahres, "<=" und ">"
		// die obere
		t = parseDate(t, error, date, less == equal);

		if (error != No_Error)
			return t;

		if (!equal && !date.addDays(less ? -1 : +1))
		{
			error = Illegal_Date;
			return s;
		}

		if (less)
		{
			min = Date(Date::MinYear);
			max = date;
		}
		else
		{
			min = date;
			max = Date(Date::MaxYear, 12, 31);
		}

		return t;
	}

	char const* start = s;
	Date first, firstUpper;

	s = parseDate(start, error, first, false);
	if (error != No_Error)
		return s;
	parseDate(start, error, firstUpper, true);

	char const* t = skipSpaces(s);

	if (t[0] == '.' && t[1] == '.')
	{
		Date second;

		t = parseDate(skipSpaces(t + 2), error, second, false);

		if (error != No_Error)
			return t;

		if (second == first)
		{
			error = Empty_Date_Range;
			return start;
		}

		if (first < second)
		{
			second.addDays(-1);
			min = first;
			max = second;
		}
		else
		{
			second.addDays(+1);
			min = second;
			max = firstUpper;
		}

		return t;
	}

	if (::isdigit(*t))
	{
		char const* u = t;
		Date second, secondUpper;

		t = parseDate(u, error, second, false);
		if (error != No_Error)
			return t;
		parseDate(u, error, secondUpper, true);

		if (second < first)
		{
			min = second;
			max = firstUpper;
		}
		else
		{
			min = first;
			max = secondUpper;
		}

		return t;
	}

	min = first;
	max = firstUpper;
	return s;
}


// Ein ECO-Bereich: "A00" oder "B00-99" (die zweite Zahl gehoert zum selben
// Buchstaben). Bis 26.12.12 wies eine verkehrte Bedingung jeden Code ab.
static char const*
parseEco(char const* s, error::Type& error, unsigned& min, unsigned& max)
{
	if (s[0] < 'A' || 'E' < s[0] || !isdigit(s[1]) || !isdigit(s[2]))
	{
		error = Invalid_Eco_Code;
		return s;
	}

	min = max = 100*(s[0] - 'A') + 10*(s[1] - '0') + (s[2] - '0');
	s += 3;

	if (*s == '-')
	{
		if (!isdigit(s[1]) || !isdigit(s[2]) || isdigit(s[3]))
		{
			error = Invalid_Eco_Code;
			return s;
		}

		max = 100*(min/100) + 10*(s[1] - '0') + (s[2] - '0');

		if (max < min)
		{
			error = Invalid_Eco_Code;
			return s;
		}

		s += 3;
	}

	return s;
}


static char const*
parseCountryCodes(char const* s, error::Type& error, mstl::bitset& codes)
{
	mstl::string str;
	char const* t = s;

	do
	{
		s = t = skipSpaces(t);	// bis 26.12.12 skipSpaces(s): jeder weitere Code begann am Komma
		str.clear();

		while (::isalpha(*t))
			str += *t++;

		if (!::isDelim(*t))
		{
			error = Invalid_Country_Code;
			return s;
		}

		db::country::Code code = db::country::Unknown;

		switch (str.size())
		{
			case 2:
				str.tolower();

				if (str != "xx" && (code = cql::country::lookupIso3166_2(str)) == db::country::Unknown)
				{
					error = Illegal_Country_Code;
					return s;
				}
				break;

			case 3:
				str.toupper();

				if (str != "UNK" && (code = db::country::fromString(str)) == db::country::Unknown)
				{
					error = Illegal_Country_Code;
					return s;
				}
				break;

			default:
				// bis 26.12.12 still als "unbekanntes Land" genommen
				error = Invalid_Country_Code;
				return s;
		}

		codes.set(code);
		s = t = skipSpaces(t);

		if (*t == ',')
			++t;
	}
	while (t[-1] == ',');

	// bis 26.12.12 kam hier der Anfang des letzten Codes zurueck, der dann
	// als naechster Schluessel gelesen wurde (Right_Parenthesis_Expected)
	return s;
}


static char const*
parseGender(char const* s, error::Type& error, sex::ID sex)
{
	sex = sex::fromChar(*s);

	if ((sex == sex::Unspecified && *s != 'x') || !::isDelim(s[1]))
		error = Invalid_Gender;
	else
		++s;

	return s;
}


static char const*
parseTitles(char const* s, error::Type& error, unsigned& titles)
{
	titles = 0;

	do
	{
		s = skipSpaces(s);
		char const* t = ::skipToDelim(s);
		mstl::string result(s, t);

		result.toupper();

		title::ID title = title::None;

		if (result != "NONE")
		{
			// bis 26.12.12 eine neue, verdeckende Variable (und fromString
			// bekam den ganzen Resttext): in die Menge kam immer "kein Titel",
			// so dass jede Partie ohne Titel passte
			title = title::fromString(result);

			if (title == title::None || result != title::toString(title))
			{
				error = Invalid_Title;
				return s;
			}
		}

		titles |= title::fromID(title);

		s = ::skipSpaces(t);
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	return s;
}


static char const*
parseRatingType(char const* s, error::Type& error, rating::Type& ratingType)
{
	ratingType = rating::fromString(s);

	if (ratingType == rating::Any)
	{
		error = Invalid_Rating_Type;
	}
	else
	{
		mstl::string const& str = rating::toString(ratingType);
		char const* t = skipToDelim(s);

		if (unsigned(t - s) != str.size() || ::strncasecmp(s, str, str.size()) != 0)
			error = Invalid_Rating_Type;
		else
			s += str.size();
	}

	return s;
}


Match::Match()
	:m_isTopLevel(true)
	,m_not(false)
	,m_isStandard(true)
	,m_proceed(true)
	,m_hasExclude(false)
	,m_excluded(false)
	,m_eitherColor(false)
	,m_ignoreEitherColor(false)
	,m_sections(0)
	,m_idn(0)
	,m_hasRelation(false)
{
}


Match::Match(bool isTopLevel)
	:m_isTopLevel(isTopLevel)
	,m_not(false)
	,m_isStandard(true)
	,m_proceed(true)	// bis 26.12.12 uninitialisiert
	,m_hasExclude(false)
	,m_excluded(false)
	,m_eitherColor(false)
	,m_ignoreEitherColor(false)
	,m_sections(0)
	,m_idn(0)
	,m_hasRelation(false)
{
}


Match::~Match()
{
	::deleteAll(m_matchGameInfoList.begin(), m_matchGameInfoList.end());
	::deleteAll(m_matchPositionList.begin(), m_matchPositionList.end());
	::deleteAll(m_matchLogicalList.begin(), m_matchLogicalList.end());	// bis 26.12.12 nicht freigegeben
	::deleteAll(m_tagDesignators.begin(), m_tagDesignators.end());
}


unsigned
Match::countTags() const
{
	return m_tagDesignators.size();
}


Designator const&
Match::tagDesignator(unsigned i) const
{
	return *m_tagDesignators[i];
}


void
Match::setTags(db::TagSet const* tags)
{
	info::Tag::setCurrent(tags);
}


void
Match::setComments(mstl::vector<mstl::string> const* comments)
{
	info::Comment::setCurrent(comments);
}


void
Match::setInvalidMoves(int state)
{
	info::SpecialGameMarkers::setInvalidMoves(state);
}


void
Match::setAdded(bool added)
{
	info::SpecialGameMarkers::setAdded(added);
}


void
Match::setEndPly(unsigned ply)
{
	board::NumberRange::setEndPly(ply);
}


void
Match::addPosition(Position* position)
{
	m_matchPositionList.push_back(position);
	// Jede Stellungsliste wird ausgewertet. Bis 26.12.16-b5 setzten das die
	// einzelnen Schluesselwoerter, und manche vergassen es (:contactcheck,
	// :blacktomove, die aus der Suchliste uebernommenen wie :whiterating oder
	// :result): eine Liste nur aus solchen traf dann jede Partie, ohne dass
	// eine Stellung angesehen wurde.
	m_sections |= Section_Positions;
}


char const*
Match::parseAnd(char const* s, Error& error)
{
	return parseMatchList(s, error, List_And);
}


char const*
Match::parseAnnotator(char const* s, Error& error)
{
	mstl::string pattern;
	bool ignoreCase;

	s = ::skipSpaces(s);

	if (s[0] == '"' && s[1] == '"')
	{
		// Partien ohne Kommentator (Hilfe); bis 26.12.12 Pattern_Expected
		m_matchGameInfoList.push_back(new info::NoAnnotator);
		m_isStandard = false;
		m_sections |= Section_GameInfo;
		return s + 2;
	}

	char const* t = ::readPattern(s, pattern, ignoreCase);

	if (t == 0)
	{
		error = Pattern_Expected;
		return s;
	}

	m_matchGameInfoList.push_back(new info::Annotator(pattern.begin(), pattern.end(), ignoreCase));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return t;
}


char const*
Match::parseBirthYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::BirthYear((1 << White) | (1 << Black), min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseBlackBirthYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::BirthYear(colorBit(Black), min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseBlackCountry(char const* s, Error& error)
{
	mstl::bitset countries(db::country::LAST);

	s = parseCountryCodes(s, error, countries);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Country(colorBit(Black), countries));

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseBlackDeathYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::DeathYear(colorBit(Black), min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseBlackElo(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Rating(rating::Elo, min, max, colorBit(Black)));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseBlackGender(char const* s, Error& error)
{
	sex::ID sex = sex::Unspecified;

	s = ::parseGender(s, error, sex);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Gender(colorBit(Black), sex));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseBlackIsComputer(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsComputer(colorBit(Black)));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseBlackIsHuman(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsHuman(colorBit(Black)));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}

char const*
Match::parseBlackPlayer(char const* s, Error& error)
{
	mstl::string pattern;
	bool ignoreCase;
	char const* t = ::readPattern(s, pattern, ignoreCase);

	if (t == 0)
	{
		error = Pattern_Expected;
		return s;
	}

	m_matchGameInfoList.push_back(new info::Player(pattern.begin(), pattern.end(), colorBit(Black), ignoreCase));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return t;
}


char const*
Match::parseBlackRating(char const* s, Error& error)
{
	rating::Type ratingType;
	unsigned min, max;

	s = ::parseRatingType(s, error, ratingType);

	if (error == No_Error)
	{
		s = Position::parseUnsignedRange(s, error, min, max);

		if (error == No_Error)
			m_matchGameInfoList.push_back(new info::Rating(ratingType, min, max, colorBit(Black)));
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseBlackTitle(char const* s, Error& error)
{
	unsigned titles = 0;

	s = ::parseTitles(s, error, titles);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Title(titles, colorBit(Black)));

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseComment(char const* s, Error& error)
{
	if (*s != '"')
	{
		error = Double_Quote_Expected;
	}
	else
	{
		mstl::string comment;
		char const* t = s + 1;

		while (*t != '"')
		{
			switch (*t)
			{
				case '\0':
					error = Unterminated_String;
					return s;

				case '\\':
					switch (*(++t))
					{
						case '\0':
							error = Unterminated_String;
							return s;

						case 'n':	comment.append('\n'); break;
						case 't':	comment.append('\t'); break;
						default:		comment.append(*t); break;
					}
					++t;
					break;

				default:
					// bis 26.12.12 fehlte dieser Zweig: jedes gewoehnliche
					// Zeichen hielt die Schleife fest
					comment.append(*t++);
					break;
			}
		}

		if (comment.empty())
		{
			error = Empty_String_Not_Allowed;
			return s;
		}

		// seit 26.12.15 ein Spielinfo-Vergleich: :not, :or & Co. wirken wie
		// bei jedem anderen Schluessel. Die eigene Kommentarphase
		// (m_matchCommentList) rief der Treiber nie auf.
		m_matchGameInfoList.push_back(new info::Comment(comment));
		s = t + 1;
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_Comments;
	return s;
}


// ":eventcategory >=20", ":eventcategory >=XX" (seit 26.12.15): Bereich wie
// bei :elo, die Zahlen auch roemisch. Die beiden ersten Woerter werden fuer
// Position::parseUnsignedRange umgeschrieben.
char const*
Match::parseEventCategory(char const* s, Error& error)
{
	s = ::skipSpaces(s);

	mstl::string buf;
	char const* ends[2] = { s, s };
	unsigned offs[2] = { 0, 0 };
	char const* p = s;

	for (unsigned k = 0; k < 2; ++k)
	{
		p = ::skipSpaces(p);

		if (::isDelim(*p))
			break;

		char const* q = p;

		while (*q == '<' || *q == '>' || *q == '=')
			++q;

		char const* e = ::skipToDelim(q);

		// das zweite Wort nur, wenn es eine Zahl ist (sonst folgt ein
		// Schluessel wie ":not")
		if (	k
			&& !::isdigit(*q)
			&& ::strncmp(q, "unlimited", 9) != 0
			&& info::EventCategory::parseValue(q, e) == 0)
		{
			break;
		}

		if (k)
			buf.append(' ');
		buf.append(p, q - p);

		if (q < e && !::isdigit(*q) && *q != '*' && *q != '-' && ::strncmp(q, "unlimited", 9) != 0)
		{
			unsigned v = info::EventCategory::parseValue(q, e);

			if (v == 0)
			{
				error = Positive_Integer_Expected;
				return q;
			}

			char num[16];
			::snprintf(num, sizeof(num), "%u", v);
			buf.append(num);
		}
		else
		{
			buf.append(q, e - q);
		}

		ends[k] = p = e;
		offs[k] = buf.size();
	}

	unsigned min, max;
	char const* r = Position::parseUnsignedRange(buf.c_str(), error, min, max);

	if (error != No_Error)
		return s;

	unsigned used = r - buf.c_str();
	char const* t = (used > offs[0] && offs[1] > offs[0]) ? ends[1] : ends[0];

	m_matchGameInfoList.push_back(new info::EventCategory(min, max));
	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_Tags;
	return t;
}


char const*
Match::parseGoodGame(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::GoodGame);
	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseCountry(char const* s, Error& error)
{
	mstl::bitset countries(db::country::LAST);

	s = parseCountryCodes(s, error, countries);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Country((1 << White) | (1 << Black), countries));

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseDate(char const* s, Error& error)
{
	Date min, max;

	s = ::parseDates(s, error, min, max);

	if (error != No_Error)
		return s;

	m_matchGameInfoList.push_back(new info::Date(min, max));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseDeathYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::DeathYear((1 << White) | (1 << Black), min, max));

	m_sections |= Section_GameInfo;
	return s;
}


// Durch Kommas getrennte Liste von Bereichen, oder "*" (jeder Code) bzw. "-"
// (keiner); bis 26.12.12 hoechstens zwei Codes und keiner davon gueltig.
char const*
Match::parseEco(char const* s, Error& error)
{
	m_isStandard = false;
	m_sections |= Section_GameInfo;

	if (*s == '*' && ::isDelim(s[1]))
		return s + 1;	// trifft jede Partie

	unsigned special = 0;

	if (s[0] == '-' && ::isDelim(s[1]))
		special = 1;
	else if (s[0] == '\xe2' && s[1] == '\x80' && s[2] == '\x93' && ::isDelim(s[3]))
		special = 3;

	if (special)
	{
		m_matchGameInfoList.push_back(new info::Eco(1, 0));	// trifft keine
		return s + special;
	}

	mstl::auto_ptr<Logical> list(new logical::Or);

	for (;;)
	{
		unsigned min, max;

		s = ::parseEco(s, error, min, max);

		if (error != No_Error)
			return s;

		list->pushBack().m_matchGameInfoList.push_back(new info::Eco(min, max));

		if (*s != ',')
			break;

		s = ::skipSpaces(s + 1);
	}

	if (!::isDelim(*s))
	{
		error = Invalid_Eco_Code;
		return s;
	}

	if (list->m_list.size() == 1)
	{
		Match* sub = list->m_list.front();
		m_matchGameInfoList.push_back(sub->m_matchGameInfoList.back());
		sub->m_matchGameInfoList.clear();
	}
	else
	{
		m_matchLogicalList.push_back(list.release());
	}

	return s;
}


char const*
Match::parseElo(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
	{
		m_matchGameInfoList.push_back(
			new info::Rating(rating::Elo, min, max, (1 << White) | (1 << Black)));
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseEvent(char const* s, Error& error)
{
	mstl::string pattern;
	bool ignoreCase;
	char const* t = ::readPattern(s, pattern, ignoreCase);

	if (t == 0)
	{
		error = Pattern_Expected;
		return s;
	}

	m_matchGameInfoList.push_back(new info::Event(pattern.begin(), pattern.end(), ignoreCase));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return t;
}


char const*
Match::parseEventCountry(char const* s, Error& error)
{
	mstl::bitset countries(db::country::LAST);

	s = parseCountryCodes(s, error, countries);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::EventCountry(countries));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseEventDate(char const* s, Error& error)
{
	Date min, max;

	s = ::parseDates(s, error, min, max);

	if (error != No_Error)
		return s;

	m_matchGameInfoList.push_back(new info::EventDate(min, max));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseEventMode(char const* s, Error& error)
{
	unsigned modes = 0;

	do
	{
		s = skipSpaces(s);

		char const* t = ::skipToDelim(s);
		mstl::string str(s, t);

		str.tolower();

		if (str == "unknown")
		{
			modes |= 1u << event::Undetermined;
		}
		else
		{
			// Die Namen der Hilfe; event::modeFromString kennt die Kuerzel des
			// Index ("EM", "ICS", "TC"), so dass bis 26.12.12 nur "otb",
			// "corr", "analysis" und "composition" durchkamen.
			event::Mode mode = event::modeFromString(str);

			if (str == "email")
				mode = event::Email;
			else if (str == "internet")
				mode = event::Internet;
			else if (str == "tele")
				mode = event::Telecommunication;

			if (mode == event::Undetermined)
			{
				error = Invalid_Event_Mode;
				return s;
			}

			modes |= 1u << mode;
		}

		s = skipSpaces(t);
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	m_matchGameInfoList.push_back(new info::EventMode(modes));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseEventType(char const* s, Error& error)
{
	unsigned types = 0;

	do
	{
		s = skipSpaces(s);

		char const* t = ::skipToDelim(s);
		mstl::string str(s, t);

		str.tolower();

		if (str == "unknown")
		{
			types |= 1u << event::Unknown;
		}
		else
		{
			event::Type type = event::typeFromString(str);

			if (type == event::Unknown)
			{
				error = Invalid_Event_Type;
				return s;
			}

			types |= 1u << type;
		}

		s = skipSpaces(t);
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	m_matchGameInfoList.push_back(new info::EventType(types));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


// ":forany name designator" (seit 26.12.15; bis 26.12.12 eine Zusicherung,
// die das Programm beendete, danach Keyword_Not_Implemented). Nur in der
// obersten Liste, hoechstens zwei Tags, Namen alphanumerisch und eindeutig.
char const*
Match::parseForAny(char const* s, Error& error)
{
	if (!m_isTopLevel)
	{
		error = Keyword_Not_Implemented;
		return s;
	}

	s = ::skipSpaces(s);

	char const* e = s;

	while (::isalnum(*e) || *e == '_')
		++e;

	if (e == s || !::isspace(*e) || Designator::addTag(mstl::string(s, e)) < 0)
	{
		error = Invalid_Tag_Name;
		return s;
	}

	mstl::auto_ptr<Designator> designator(new Designator);
	s = designator->parse(::skipSpaces(e), error);

	if (error != No_Error)
		return s;

	if (designator->isTagged())
	{
		error = Invalid_Designator;	// "$x" als Kandidatenmenge ergibt nichts
		return s;
	}

	designator->finish();
	m_tagDesignators.push_back(designator.release());
	m_isStandard = false;
	return s;
}


char const*
Match::parseGameNumber(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::GameNumber(min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseGender(char const* s, Error& error)
{
	sex::ID sex = sex::Unspecified;

	s = ::parseGender(s, error, sex);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Gender((1 << White) | (1 << Black), sex));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseHasAnnotation(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::HasAnnotation);
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseHasComments(char const* s, Error& error)
{
	// optionale Sprachliste (Hilfe zu :hascomments); bis 26.12.12 unbekannt
	unsigned langFlags = 0;

	s = ::skipSpaces(s);

	if (::isalpha(*s))
	{
		do
		{
			char const* t = ::skipToDelim(s = ::skipSpaces(s));
			mstl::string lang(s, t);
			lang.tolower();

			if (lang.size() != 2 && lang.size() != 3)
			{
				error = Invalid_Language_Code;
				return s;
			}

			if (lang == "en" || lang == "eng")
				langFlags |= i18n::English;
			else if (lang == "xx")
				langFlags |= info::HasComments::AnyLanguage;	// sprachunabhaengig: nicht im Index
			else
				langFlags |= i18n::Other_Lang;

			s = ::skipSpaces(t);

			if (*s == ',')
				++s;
		}
		while (s[-1] == ',');
	}

	m_matchGameInfoList.push_back(new info::HasComments(langFlags));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseHasMarkers(char const* s, Error& error)
{
	unsigned flags = 0;

	// Komma-Liste (Hilfe zu :hasmarker, "w,b"); bis 26.12.12 nur Zeichen
	// ohne Trenner, das Komma war ein Begrenzer und beendete die Angabe
	s = ::skipSpaces(s);

	if (!::isDelim(*s))
	{
		do
		{
			for (s = ::skipSpaces(s); !::isDelim(*s); ++s)
			{
				unsigned flag = GameInfo::charToFlag(*s);

				if (flag == 0)
				{
					error = Invalid_Game_Flag;
					return s;
				}

				flags |= flag;
			}

			s = ::skipSpaces(s);

			if (*s == ',')
				++s;
		}
		while (s[-1] == ',');
	}

	if (flags == 0)
		flags = unsigned(-1);

	m_matchGameInfoList.push_back(new info::GameMarkers(flags));
	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_Flags;
	return s;
}


char const*
Match::parseHasSpecialMarkers(char const* s, Error& error)
{
	unsigned flags = 0;

	s = ::skipSpaces(s);

	if (!::isDelim(*s))
	{
		do
		{
			char const* t = ::skipToDelim(s = ::skipSpaces(s));

			mstl::string marker(s, t);
			marker.tolower();

			if (marker == "deleted")
			{
				flags |= GameInfo::Flag_Deleted;
			}
			else if (marker == "changed")
			{
				flags |= GameInfo::Flag_Changed;
			}
			else if (marker == "added")
			{
				flags |= info::SpecialGameMarkers::Flag_Added;
			}
			else if (marker == "illegalmove")
			{
				flags |= GameInfo::Flag_Illegal_Move;
			}
			else if (marker == "illegalcastling")
			{
				flags |= GameInfo::Flag_Illegal_Castling;
			}
			else if (marker == "invalidmove")
			{
				// seit 26.12.15; der Treiber prueft die Zuege der Partie
				flags |= info::SpecialGameMarkers::Flag_InvalidMove;
				m_sections |= Section_Invalid;
			}
			else
			{
				error = Invalid_Special_Marker;
				return s;
			}

			s = ::skipSpaces(t);

			if (*s == ',')
				++s;
		}
		while (s[-1] == ',');
	}

	if (flags == 0)
		flags = unsigned(-1);

	m_matchGameInfoList.push_back(new info::SpecialGameMarkers(flags));
	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_Flags;
	return s;
}


char const*
Match::parseHasVariations(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::HasVariation);
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseIsChess960(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsChess960);
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseIsComputer(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsComputer((1 << White) | (1 << Black)));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseIsHuman(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsHuman((1 << White) | (1 << Black)));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseIsShuffleChess(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsShuffleChess);
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseLanguage(char const* s, Error& error)
{
	// Seit 26.12.20-b2: Partien mit Kommentaren in einer der Sprachen der
	// Liste -- ":hascomments" mit Pflichtliste, dieselben Codes. Bis 26.12.12
	// eine Zusicherung, danach abgewiesen.
	s = ::skipSpaces(s);

	if (!::isalpha(*s))
	{
		error = Invalid_Language_Code;
		return s;
	}

	return parseHasComments(s, error);
}


char const*
Match::parseNot(char const* s, Error& error)
{
	char const* t = ::skipSpaces(s);

	m_isStandard = false;

	if (*t != '(')
	{
		m_not = true;	// verneint die ganze Suchliste
		return s;
	}

	char const* w = ::skipSpaces(t + 1);

	if (::strncmp(w, "position", 8) == 0 && !::isalnum(w[8]))
	{
		mstl::auto_ptr<Position> pos(new Position);

		s = pos->parse(*this, w + 8, error);

		if (error == No_Error)
		{
			pos->toggleNot();
			addPosition(pos.release());
		}

		return s;
	}

	// ":not (match ...)": bis 26.12.12 wurde auch das als Stellungsliste
	// gelesen (Invalid_Square_Designator)
	mstl::auto_ptr<Logical> list(new logical::And);
	Match& sub = list->pushBack();

	s = parseSubMatch(t, error, sub);

	if (error == No_Error)
	{
		sub.m_not = true;
		m_matchLogicalList.push_back(list.release());
	}

	return s;
}


// "(match ...)" als Unterliste ab der Klammer. Stellungen darin wertet die
// Unterliste nicht aus (Logical::match prueft nur Spielinfos) -- solche
// Abfragen werden abgewiesen statt still verfaelscht.
char const*
Match::parseSubMatch(char const* s, Error& error, Match& sub)
{
	char const* w = ::skipSpaces(s + 1);

	if (*s != '(' || ::strncmp(w, "match", 5) != 0 || ::isalnum(w[5]))
	{
		error = Keyword_Match_Expected;
		return s;
	}

	char const* t = sub.parseBody(w + 5, error);

	if (error != No_Error)
		return t;

	if (!sub.m_matchPositionList.empty())
	{
		error = Keyword_Not_Implemented;
		return s;
	}

	m_sections |= sub.m_sections;
	return t;
}


// ":and"/":or" mit "((match ...) (match ...))" oder "((position ...) ...)".
// Bis 26.12.12 verglich der Leser die Klammer statt des Wortes (jede Liste:
// Keyword_Match_Or_Position_Expected), und ":or" auf oberster Ebene las alle
// Unterlisten in die eigene Liste -- ein "und".
char const*
Match::parseMatchList(char const* s, Error& error, ListMode mode)
{
	bool isOr = (mode == List_Or);

	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	char const* t = ::skipSpaces(s + 1);
	char const* w = ::skipSpaces(t + 1);

	if (*t != '(')
	{
		error = Position_List_Expected;
		return t;
	}

	m_isStandard = false;

	if (::strncmp(w, "position", 8) == 0 && !::isalnum(w[8]))
	{
		if (mode == List_Xor)
		{
			error = Keyword_Not_Implemented;	// :xor ueber Stellungslisten
			return w;
		}

		char const* r = s;
		Position* pos = isOr ? Position::makeLogicalOr(*this, r, error)
									: Position::makeLogicalAnd(*this, r, error);
		if (error == No_Error)
			m_matchPositionList.push_back(pos);
		else
			delete pos;
		return r;
	}

	if (::strncmp(w, "match", 5) != 0 || ::isalnum(w[5]))
	{
		error = Keyword_Match_Or_Position_Expected;
		return w;
	}

	mstl::auto_ptr<Logical> list;

	switch (mode)
	{
		case List_And:	list.reset(new logical::And); break;
		case List_Or:	list.reset(new logical::Or); break;
		case List_Xor:	list.reset(new logical::Xor); break;
	}

	s = t;

	while (*s == '(')
	{
		s = ::skipSpaces(parseSubMatch(s, error, list->pushBack()));

		if (error != No_Error)
			return s;
	}

	if (*s != ')')
	{
		error = Right_Parenthesis_Expected;
		return s;
	}

	m_matchLogicalList.push_back(list.release());
	return s + 1;
}


// "!:schluessel": den zuletzt angelegten Spielinfo-Vergleich verneinen
void
Match::negateLast(Match& sub)
{
	sub.m_matchGameInfoList.push_back(m_matchGameInfoList.back());
	m_matchGameInfoList.erase(m_matchGameInfoList.end() - 1);
	sub.m_not = true;
}


char const*
Match::parseOr(char const* s, Error& error)
{
	return parseMatchList(s, error, List_Or);
}


char const*
Match::parseXor(char const* s, Error& error)
{
	return parseMatchList(s, error, List_Xor);
}


// ":cond (match <B1>) (match <A1>) ..." oder mit umschliessender Klammer
// ":cond ((match <B1>) (match <A1>) ...)" (so im Beispiel der Hilfe)
char const*
Match::parseCond(char const* s, Error& error)
{
	s = ::skipSpaces(s);

	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	bool wrapped = (*::skipSpaces(s + 1) == '(');

	if (wrapped)
		s = ::skipSpaces(s + 1);

	mstl::auto_ptr<Logical> list(new logical::Cond);

	while (*s == '(')
	{
		char const* w = ::skipSpaces(s + 1);

		// ohne Klammer: die Argumente enden vor der naechsten Stellungsliste
		if (!wrapped && (::strncmp(w, "match", 5) != 0 || ::isalnum(w[5])))
			break;

		s = ::skipSpaces(parseSubMatch(s, error, list->pushBack()));

		if (error != No_Error)
			return s;
	}

	if (list->m_list.empty())
	{
		error = Keyword_Match_Expected;
		return s;
	}

	if (wrapped)
	{
		if (*s != ')')
		{
			error = Right_Parenthesis_Expected;
			return s;
		}

		++s;
	}

	m_matchLogicalList.push_back(list.release());
	m_isStandard = false;
	return s;
}


char const*
Match::parseEitherColor(char const* s, Error& error)
{
	if (!m_ignoreEitherColor)
		m_eitherColor = true;

	m_isStandard = false;
	return s;
}


// Die Liste ab start ein zweites Mal lesen, diesmal mit Farbwechsel, und
// beide Lesarten mit "oder" verbinden. Was die Liste bis dahin selbst
// angelegt hat, wird verworfen und in der ersten Lesart neu angelegt.
char const*
Match::applyEitherColor(char const* start, Error& error, unsigned nInfo, unsigned nLogical, unsigned nPositions)
{
	m_eitherColor = false;

	if (m_matchPositionList.size() != nPositions)
	{
		error = Keyword_Not_Implemented;	// Stellungslisten mit :eithercolor
		return start;
	}

	::deleteAll(m_matchGameInfoList.begin() + nInfo, m_matchGameInfoList.end());
	m_matchGameInfoList.resize(nInfo);
	::deleteAll(m_matchLogicalList.begin() + nLogical, m_matchLogicalList.end());
	m_matchLogicalList.resize(nLogical);

	mstl::auto_ptr<Logical> list(new logical::Or);
	char const* end;

	{
		Match& sub = list->pushBack();
		sub.m_ignoreEitherColor = true;
		end = sub.parseBody(start, error);

		if (error != No_Error)
			return end;

		m_sections |= sub.m_sections;
	}
	{
		transform::Transform flip;
		flip.color = true;
		transform::Scope scope(flip);

		Match& sub = list->pushBack();
		sub.m_ignoreEitherColor = true;
		sub.parseBody(start, error);

		if (error != No_Error)
			return end;

		m_sections |= sub.m_sections;
	}

	m_matchLogicalList.push_back(list.release());
	return end;
}


// ":tag <name>|* ?<wert>?" -- Tags aus den Partiedaten (Section_Tags)
char const*
Match::parseTag(char const* s, Error& error)
{
	s = ::skipSpaces(s);

	char const* t = s;
	mstl::string name;

	if (*t == '*' && ::isDelim(t[1]))
	{
		++t;
	}
	else
	{
		while (::isalnum(*t) || *t == '_')
			++t;

		if (t == s || !::isalpha(*s) || !::isDelim(*t))
		{
			error = Invalid_Tag_Name;
			return s;
		}

		name.assign(s, t - s);
	}

	char const* v = ::skipSpaces(t);
	mstl::string pattern;
	bool ignoreCase = false;
	bool hasValue = false;

	if (*v && *v != ':' && *v != ')' && *v != '(' && !(*v == '!' && v[1] == ':'))
	{
		char const* e = ::readPattern(v, pattern, ignoreCase);

		if (e == 0)
		{
			error = Pattern_Expected;
			return v;
		}

		hasValue = true;
		t = e;
	}

	m_matchGameInfoList.push_back(new info::Tag(name, pattern, hasValue, ignoreCase));
	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_Tags;
	return t;
}


char const*
Match::parseOutput(char const* s, Error& error)
{
	return s; // does not have any meaning in Scidb
}


char const*
Match::parsePgn(char const* s, Error& error)
{
	return s; // does not have any meaning in Scidb
}


char const*
Match::parsePlayer(char const* s, Error& error)
{
	mstl::string pattern;
	bool ignoreCase;
	char const* t = ::readPattern(s, pattern, ignoreCase);

	if (t == 0)
	{
		error = Pattern_Expected;
		return s;
	}

	info::Player* match = new info::Player(pattern.begin(), pattern.end(), 1 << White | 1 << Black, ignoreCase);

	m_matchGameInfoList.push_back(match);

	if (match->pattern().is_utf8())
		m_isStandard = false;

	m_sections |= Section_GameInfo;
	return t;
}


char const*
Match::parsePlyCount(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::PlyCount(min, max));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parsePosition(char const* s, Error& error)
{
	if (m_isTopLevel)
	{
		mstl::auto_ptr<Position> position(new Position);
		s = position->parse(*this, s, error);
		if (error == No_Error)	// bis 26.12.12 "!=": nur fehlerhafte Listen kamen hinzu
		{
			position->finish(*this);
			addPosition(position.release());
		}
	}
	else
	{
		error = Position_List_Is_Not_Allowed;
	}
	return s;
}


char const*
Match::parseRating(char const* s, Error& error)
{
	rating::Type ratingType;
	unsigned min, max;

	s = ::parseRatingType(s, error, ratingType);

	if (error == No_Error)
	{
		s = Position::parseUnsignedRange(s, error, min, max);

		if (error == No_Error)
		{
			m_matchGameInfoList.push_back(
				new info::Rating(ratingType, min, max, (1 << White) | (1 << Black)));
		}
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseAverageRating(char const* s, Error& error, bool bothRequired)
{
	rating::Type ratingType;
	unsigned min, max;

	s = ::parseRatingType(s, error, ratingType);

	if (error == No_Error)
	{
		s = Position::parseUnsignedRange(s, error, min, max);

		if (error == No_Error)
			m_matchGameInfoList.push_back(new info::AverageRating(ratingType, min, max, bothRequired));
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseAverageRating(char const* s, Error& error)
{
	return parseAverageRating(s, error, false);
}


char const*
Match::parseAverageRatingBoth(char const* s, Error& error)
{
	return parseAverageRating(s, error, true);
}


char const*
Match::parseRatingDifference(char const* s, Error& error)
{
	rating::Type ratingType;
	unsigned min, max;

	s = ::parseRatingType(s, error, ratingType);

	if (error == No_Error)
	{
		s = Position::parseUnsignedRange(s, error, min, max);

		if (error == No_Error)
			m_matchGameInfoList.push_back(new info::RatingDifference(ratingType, min, max));
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseResult(char const* s, Error& error)
{
	unsigned results = 0;

	do
	{
		s = ::skipSpaces(s);	// bis 26.12.12 standen Leerzeichen nach dem Komma im Wert

		char const* t = ::skipToDelim(s);
		mstl::string result(s, t);

		if (	result == "*"
			|| result == "1-0"
			|| result == "0-1"
			|| result == "1/2"
			|| result == "1/2-1/2"
			|| result == "0-0")
		{
			result::ID r = result::fromString(result);
			M_ASSERT(r != result::Unknown);
			results |= (1u << r);
		}
		else
		{
			error = Invalid_Result;
			return s;
		}

		s = ::skipSpaces(t);
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	// Farbwechsel einer Positionsliste dreht auch :result (Hilfe,
	// "Transformationen")
	if (transform::swapsColors())
	{
		unsigned w = results & (1u << result::White);
		unsigned b = results & (1u << result::Black);
		results &= ~((1u << result::White) | (1u << result::Black));
		if (w) results |= 1u << result::Black;
		if (b) results |= 1u << result::White;
	}

	if (mstl::bf::count_bits(results) > 1 || (results & (1 << result::Lost)))
		m_isStandard = false;

	m_matchGameInfoList.push_back(new info::Result(results));
	m_sections |= Section_GameInfo;
	return s;
}


// Ein Rundenbereich (Hilfe zu :round, 0 = ohne Runde), daneben weiter die
// alte Schreibweise "3.2". Bis 26.12.12 nur eine Zahl: "(match :round 0 1)"
// endete mit Right_Parenthesis_Expected.
char const*
Match::parseRound(char const* s, Error& error)
{
	s = ::skipSpaces(s);

	char const* t = s;

	while (::isdigit(*t))
		++t;

	if (t > s && *t == '.' && ::isdigit(t[1]))
	{
		char* e;
		unsigned round = ::strtoul(s, 0, 10);
		unsigned subround = ::strtoul(t + 1, &e, 10);
		m_matchGameInfoList.push_back(new info::Round(round, round, subround));
		s = e;
	}
	else
	{
		unsigned min, max;

		s = Position::parseUnsignedRange(s, error, min, max);

		if (error == No_Error)
			m_matchGameInfoList.push_back(new info::Round(min, max));
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseSubround(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Subround(min, max));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseSite(char const* s, Error& error)
{
	mstl::string pattern;
	bool ignoreCase;
	char const* t = ::readPattern(s, pattern, ignoreCase);

	if (t == 0)
	{
		error = Pattern_Expected;
		return s;
	}

	m_matchGameInfoList.push_back(new info::Site(pattern.begin(), pattern.end(), ignoreCase));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return t;
}


char const*
Match::parseStartPosition(char const* s, Error& error)
{
	mstl::bitset positions(4096);
	char const*	t;

	do
	{
		int idn = 0;

		if (*s == '-' || ::isdigit(*s))
		{
			idn = ::strtol(s, const_cast<char**>(&t), 10);

			if (idn == 0)
			{
				positions.set(0);
			}
			else if (idn == -1)
			{
				positions.reset();
			}
			else if (idn < 1 || idn > 4*960)
			{
				// bis 26.12.12 "-1 < idn": jede positive Nummer war ungueltig,
				// und eine gueltige wurde nirgends eingetragen
				error = Invalid_IDN;
				return s;
			}
			else
			{
				positions.set(idn);
			}
		}
		else if (*s == '*' && ::isDelim(s[1]))
		{
			// jede unterstuetzte Ausgangsstellung: Shuffle-Chess-Stellung oder
			// FICS-Variante, also jede Nummer ausser 0 (seit 26.12.15; vorher
			// Position_Number_Expected)
			positions.set();
			positions.reset(0);
			t = s + 1;
		}
		else if (::isalpha(*s))
		{
			mstl::string pos(s, t = ::skipToDelim(s));

			idn = pos == "standard" ? variant::Standard : variant::idnFromString(pos);

			if (idn == variant::None)
			{
				error = Invalid_FICS_Position;
				return s;
			}

			positions.set(idn);
		}
		else
		{
			error = Position_Number_Expected;
			return s;
		}

		s = t;
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::StartPosition(positions));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseTermination(char const* s, Error& error)
{
	unsigned reasons = 0;

	do
	{
		s = skipSpaces(s);

		char const* t = ::skipToDelim(s);
		mstl::string str(s, t);

		str.tolower();

		if (str == "unknown")
		{
			reasons |= 1u << termination::Unknown;
		}
		else
		{
			termination::Reason reason = termination::fromString(str);

			// bis 26.12.12 "str != toString(reason)": klein gegen "Normal",
			// jede Angabe war ungueltig
			if (reason == termination::Unknown)
			{
				error = Invalid_Termination;
				return s;
			}

			reasons |= 1u << reason;
		}

		s = ::skipSpaces(t);
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	m_matchGameInfoList.push_back(new info::Termination(reasons));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseTimeMode(char const* s, Error& error)
{
	unsigned modes = 0;

	do
	{
		s = skipSpaces(s);

		char const* t = ::skipToDelim(s);
		mstl::string str(s, t);

		str.tolower();

		if (str == "unknown")
		{
			modes |= 1u << time::Unknown;
		}
		else
		{
			time::Mode mode = time::fromString(str);	// bis 26.12.12 (s): der ganze Resttext

			if (mode == time::Unknown || str != time::toString(mode))
			{
				error = Invalid_Time_Mode;
				return s;
			}

			modes |= 1u << mode;
		}

		s = ::skipSpaces(t);
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	m_matchGameInfoList.push_back(new info::TimeMode(modes));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseTitle(char const* s, Error& error)
{
	unsigned titles = 0;

	s = ::parseTitles(s, error, titles);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Title(titles, (1 << White) | (1 << Black)));

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseVariant(char const* s, Error& error)
{
	unsigned variants = 0;

	do
	{
		s = ::skipSpaces(s);	// bis 26.12.12 standen die Leerzeichen im Namen

		char const* t = ::skipToDelim(s);
		mstl::string str(s, t);
		str.tolower();

		// Bis 26.12.12: variant::identifier ist gross geschrieben ("Suicide")
		// und fuer Normal leer, jede Angabe war ungueltig; und toIndex()
		// verlangt eine Hauptvariante, Suicide/Giveaway verletzten das.
		// Die Bits sind die von info::Variant.
		unsigned bit = 0;

		if (str == "normal" || str == "standard")
			bit = variant::Normal;
		else if (str == "bughouse")
			bit = variant::Bughouse;
		else if (str == "crazyhouse")
			bit = variant::Crazyhouse;
		else if (str == "threecheck" || str == "three-check" || str == "3check")
			bit = variant::ThreeCheck;
		else if (str == "antichess")
			bit = variant::Antichess;
		else if (str == "losers")
			bit = variant::Losers;
		else if (str == "suicide")
			bit = info::Variant::Suicide;
		else if (str == "giveaway")
			bit = info::Variant::Giveaway;

		if (bit == 0)
		{
			error = Invalid_Variant;
			return s;
		}

		variants |= bit;

		s = t;
		if (*s == ',')
			++s;
	}
	while (s[-1] == ',');

	if (variants == 0)
		error = Missing_Parameter;
	else
		m_matchGameInfoList.push_back(new info::Variant(variants));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhiteBirthYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::BirthYear(colorBit(White), min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhiteCountry(char const* s, Error& error)
{
	mstl::bitset countries(db::country::LAST);

	s = parseCountryCodes(s, error, countries);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Country(colorBit(White), countries));

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseWhiteDeathYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::DeathYear(colorBit(White), min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhiteElo(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Rating(rating::Elo, min, max, colorBit(White)));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhiteGender(char const* s, Error& error)
{
	sex::ID sex = sex::Unspecified;

	s = ::parseGender(s, error, sex);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Gender(colorBit(White), sex));

	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhiteIsComputer(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsComputer(colorBit(White)));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhiteIsHuman(char const* s, Error& error)
{
	m_matchGameInfoList.push_back(new info::IsHuman(colorBit(White)));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parseWhitePlayer(char const* s, Error& error)
{
	mstl::string pattern;
	bool ignoreCase;
	char const* t = ::readPattern(s, pattern, ignoreCase);

	if (t == 0)
	{
		error = Pattern_Expected;
		return s;
	}

	m_matchGameInfoList.push_back(new info::Player(pattern.begin(), pattern.end(), colorBit(White), ignoreCase));
	m_isStandard = false;
	m_sections |= Section_GameInfo;
	return t;
}


char const*
Match::parseWhiteRating(char const* s, Error& error)
{
	rating::Type ratingType;
	unsigned min, max;

	s = ::parseRatingType(s, error, ratingType);

	if (error == No_Error)
	{
		s = Position::parseUnsignedRange(s, error, min, max);

		if (error == No_Error)
			m_matchGameInfoList.push_back(new info::Rating(ratingType, min, max, colorBit(White)));
	}

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseWhiteTitle(char const* s, Error& error)
{
	unsigned titles = 0;

	s = ::parseTitles(s, error, titles);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Title(titles, colorBit(White)));

	m_isStandard = false;
	m_sections |= Section_GameInfo | Section_PlayerData;
	return s;
}


char const*
Match::parseYear(char const* s, Error& error)
{
	unsigned min, max;

	s = Position::parseUnsignedRange(s, error, min, max);

	if (error == No_Error)
		m_matchGameInfoList.push_back(new info::Year(min, max));

	m_sections |= Section_GameInfo;
	return s;
}


char const*
Match::parse(char const* s, Error& error)
{
	error = No_Error;
	Designator::clearTags();

	s = ::skipSpaces(s);

	if (*s != '(')
	{
		error = Left_Parenthesis_Expected;
		return s;
	}

	// bis 26.12.12 wurde "match" an der Klammer gesucht, und das mit
	// matchKeyword, das ein ":" davor verlangt -- keine Abfrage kam durch
	s = ::skipSpaces(s + 1);

	if (::strncmp(s, "match", 5) != 0 || ::isalnum(s[5]))
	{
		error = Keyword_Match_Expected;
		return s;
	}

	s = parseBody(s + 5, error);

	// "Tags may not be used in a matchlist if a :relation occurs" (Hilfe
	// "Tagging"); seit 26.12.15
	if (error == No_Error && countTags() > 0 && m_hasRelation)
	{
		error = Tag_With_Relation;
		return s;
	}

	// Folgen sehen die Stellungen einer Linie vorab (GameLine); durch Varianten
	// fuehrt dieser Weg nicht. Abgewiesen statt still nur in der Hauptlinie
	// gesucht (seit 26.12.19-b18)
	if (	error == No_Error
		&& (m_sections & Section_Variations)
		&& (m_sections & Section_Sequence))
	{
		error = Keyword_Not_Implemented;
		return s;
	}

	if (error == No_Error)
	{
		s = ::skipSpaces(s);

		if (*s != '\0')
			error = Trailing_Characters;
	}

	return s;
}


// Rumpf einer Suchliste nach dem Wort "match" bis hinter die eigene Klammer.
// Seit 26.12.12 eigene Methode: Unterlisten (":and", ":or", ":not") riefen
// das oberste parse, das "(match" und das Textende verlangt.
char const*
Match::parseBody(char const* s, Error& error)
{
	typedef MatchPair Pair;

	static Pair const Trampolin[] =
	{
		Pair("and",						&Match::parseAnd),
		Pair("annotator",				&Match::parseAnnotator),
		Pair("averagerating",		&Match::parseAverageRating),
		Pair("averagerating*",		&Match::parseAverageRatingBoth),
		Pair("birthyear",				&Match::parseBirthYear),
		Pair("blackbirthyear",		&Match::parseBlackBirthYear),
		Pair("blackcountry",			&Match::parseBlackCountry),
		Pair("blackdeathyear",		&Match::parseBlackDeathYear),
		Pair("blackelo",				&Match::parseBlackElo),
		Pair("blackgender",			&Match::parseBlackGender),
		Pair("blackiscomputer",		&Match::parseBlackIsComputer),
		Pair("blackishuman",			&Match::parseBlackIsHuman),
		Pair("blackplayer",			&Match::parseBlackPlayer),
		Pair("blackrating",			&Match::parseBlackRating),
		Pair("blacktitle",			&Match::parseBlackTitle),
		Pair("comment",				&Match::parseComment),
		Pair("cond",					&Match::parseCond),
		Pair("country",				&Match::parseCountry),
		Pair("date",					&Match::parseDate),
		Pair("deathyear",				&Match::parseDeathYear),
		Pair("eco",						&Match::parseEco),
		Pair("eithercolor",			&Match::parseEitherColor),
		Pair("elo",						&Match::parseElo),
		Pair("event",					&Match::parseEvent),
		Pair("eventcategory",		&Match::parseEventCategory),
		Pair("eventcountry",			&Match::parseEventCountry),
		Pair("eventdate",				&Match::parseEventDate),
		Pair("eventmode",				&Match::parseEventMode),
		Pair("eventtype",				&Match::parseEventType),
		Pair("forany",					&Match::parseForAny),
		Pair("gamenumber",			&Match::parseGameNumber),
		Pair("gender",					&Match::parseGender),
		Pair("goodgame",				&Match::parseGoodGame),
		Pair("hasannotation",		&Match::parseHasAnnotation),
		Pair("hascomments",			&Match::parseHasComments),
		Pair("hasmarker",				&Match::parseHasMarkers),			// so in der Hilfe
		Pair("hasmarkers",			&Match::parseHasMarkers),
		Pair("hasspecialmarker",	&Match::parseHasSpecialMarkers),	// so in der Hilfe
		Pair("hasspecialmarkers",	&Match::parseHasSpecialMarkers),
		Pair("hasvariations",		&Match::parseHasVariations),
		Pair("ischess960",			&Match::parseIsChess960),
		Pair("iscomputer",			&Match::parseIsComputer),
		Pair("ishuman",				&Match::parseIsHuman),
		Pair("isshufflechess",		&Match::parseIsShuffleChess),
		Pair("language",				&Match::parseLanguage),
		Pair("not",						&Match::parseNot),
		Pair("or",						&Match::parseOr),
		Pair("output",					&Match::parseOutput),
		Pair("pgn",						&Match::parsePgn),
		Pair("player",					&Match::parsePlayer),
		Pair("plycount",				&Match::parsePlyCount),
		Pair("position",				&Match::parsePosition),
		// bis 26.12.12 hinter "site": die Tabelle wird binaer durchsucht
		Pair("positionnumber",		&Match::parseStartPosition),
		Pair("rating",					&Match::parseRating),
		Pair("ratingdifference",	&Match::parseRatingDifference),
		Pair("result",					&Match::parseResult),
		Pair("round",					&Match::parseRound),
		Pair("site",					&Match::parseSite),
		// so heisst der Schluessel in der Hilfe; bis 26.12.12 nur "positionnumber"
		Pair("startposition",		&Match::parseStartPosition),
		Pair("subround",				&Match::parseSubround),
		Pair("tag",						&Match::parseTag),
		Pair("termination",			&Match::parseTermination),
		Pair("timemode",				&Match::parseTimeMode),
		Pair("title",					&Match::parseTitle),
		Pair("variant",				&Match::parseVariant),
		Pair("whitebirthyear",		&Match::parseWhiteBirthYear),
		Pair("whitecountry",			&Match::parseWhiteCountry),
		Pair("whitedeathyear",		&Match::parseWhiteDeathYear),	// bis 26.12.12 "whitedeatchyear"
		Pair("whiteelo",				&Match::parseWhiteElo),
		Pair("whitegender",			&Match::parseWhiteGender),
		Pair("whiteiscomputer",		&Match::parseWhiteIsComputer),
		Pair("whiteishuman",			&Match::parseWhiteIsHuman),
		Pair("whiteplayer",			&Match::parseWhitePlayer),
		Pair("whiterating",			&Match::parseWhiteRating),
		Pair("whitetitle",			&Match::parseWhiteTitle),
		Pair("xor",						&Match::parseXor),
		Pair("year",					&Match::parseYear),
	};

	error = No_Error;

	char const*	start			= s;
	unsigned		nInfo			= m_matchGameInfoList.size();
	unsigned		nLogical		= m_matchLogicalList.size();
	unsigned		nPositions	= m_matchPositionList.size();

	for (;;)
	{
		s = ::skipSpaces(s);

		if (*s == ')')
		{
			if (m_eitherColor)
				return applyEitherColor(start, error, nInfo, nLogical, nPositions);

			return s + 1;
		}

		if (*s == '(')
		{
			char const* t = ::skipSpaces(s + 1);

			// "( :schluessel ... )": eine Gruppe in derselben Liste (Hilfe zu
			// :eithercolor); bis 26.12.12 Keyword_Position_Expected
			if (*t == ':' || (*t == '!' && t[1] == ':') || *t == ')')
			{
				s = parseBody(t, error);

				if (error != No_Error)
					return s;

				continue;
			}

			if (::strncmp(t, "position", 8) != 0 || ::isalnum(t[8]))
			{
				error = Keyword_Position_Expected;
				return s;
			}

			mstl::auto_ptr<Position> position(new Position);
			// bis 26.12.12 blieb s stehen (Endlosschleife), und finish()
			// fehlte -- anders als bei ":position"
			s = position->parse(*this, t + 8, error);

			if (error != No_Error)
				return s;

			position->finish(*this);
			addPosition(position.release());
			continue;
		}

		bool negate = (*s == '!' && s[1] == ':');

		if (negate)
			++s;

		if (*s != ':')
		{
			error = Right_Parenthesis_Expected;
			return s;
		}

		mstl::string key(s + 1, ::lengthOfKeyword(s + 1));
		Pair const* p = mstl::binary_search(Trampolin, Trampolin + U_NUMBER_OF(Trampolin), key);

		if (p == Trampolin + U_NUMBER_OF(Trampolin))
		{
			error = Invalid_Keyword;
			return s;
		}

		unsigned before = m_matchGameInfoList.size();
		char const* t = (this->*p->func)(::skipSpaces(s + key.size() + 1), error);

		if (error != No_Error)
			return t;

		if (negate)
		{
			// "!:schluessel" (CQL-S); bis 26.12.12 unbekannt
			// (Right_Parenthesis_Expected). Verneint wird ein einzelner
			// Spielinfo-Vergleich; andere Schluessel melden das.
			if (m_matchGameInfoList.size() != before + 1)
			{
				error = Keyword_Not_Implemented;
				return s;
			}

			mstl::auto_ptr<Logical> list(new logical::And);
			negateLast(list->pushBack());
			m_matchLogicalList.push_back(list.release());
			m_isStandard = false;
		}

		s = t;
	}
}


void
Match::reset()
{
	// ":cut" gilt je Partie; bis 26.12.12 blieb es nach dem ersten Treffer
	// fuer alle folgenden Partien gesetzt
	m_proceed = true;
	m_excluded = false;
	{ m_positionFound.clear(); m_positionFound.resize(m_matchPositionList.size(), false); }

	MatchPositionList::iterator i = m_matchPositionList.begin();
	MatchPositionList::iterator e = m_matchPositionList.end();

	for ( ; i != e; ++i)
		(*i)->reset();
}


bool
Match::doMatch(GameInfo const& info, variant::Type variant, unsigned gameNo)
{
	{
		MatchGameInfoList::iterator i = m_matchGameInfoList.begin();
		MatchGameInfoList::iterator e = m_matchGameInfoList.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(info, variant, gameNo))
				return false;
		}
	}
	{
		MatchLogicalList::const_iterator i = m_matchLogicalList.begin();
		MatchLogicalList::const_iterator e = m_matchLogicalList.end();

		for ( ; i != e; ++i)
		{
			if (!(*i)->match(info, variant, gameNo))
				return false;
		}
	}

	reset();

	return true;
}


bool
Match::match(GameInfo const& info, variant::Type variant, unsigned gameNo)
{
	bool match = doMatch(info, variant, gameNo);

	if (m_not)
		match = !match;

	return match;
}



bool
Match::match(GameInfo const& info, db::Board const& board, variant::Type variant, unsigned flags)
{
	MatchPositionList::iterator i = m_matchPositionList.begin();
	MatchPositionList::iterator e = m_matchPositionList.end();

	for (MatchPositionList::iterator k = i; k != e; ++k)
		(*k)->observe(info, board, flags);

	Position::clearAccumulators();

	// Jede Stellungsliste muss irgendeine Stellung der Partie treffen (Hilfe
	// "The match list"), nicht alle dieselbe. Bis 26.12.15 brach die Schleife
	// bei der ersten nicht treffenden Liste ab und verlangte so einen
	// gemeinsamen Treffer -- "(position Ra1) (position Rh1)" traf nie, wenn
	// der Turm zieht. Ausgewertet werden alle Listen in jeder Stellung, damit
	// ihr Zustand (:matchcount, Folgen) weiterlaeuft.
	if (m_positionFound.size() != m_matchPositionList.size())
		{ m_positionFound.clear(); m_positionFound.resize(m_matchPositionList.size(), false); }

	bool all = true;

	bool inside = (flags & flags::IsInsideVariation) != 0;

	// Akkumulatoren gelten fuer die ganze Abfrage, werden aber je Stellung
	// geleert. Seit 26.12.20-b3 werden Listen mit ":sumrange" erst nach den
	// uebrigen ausgewertet: vorher sah "(position :sumrange a 8) (position
	// Pa2 :shift :accumulate a)" den Akkumulator immer leer, waehrend die
	// umgekehrte Reihenfolge traf.
	for (unsigned pass = 0; pass < 2; ++pass)
	{
		i = m_matchPositionList.begin();

		for (unsigned k = 0; i != e; ++i, ++k)
		{
			if ((*i)->usesSumRange() != (pass == 1))
				continue;

			// ":variations"/":variationsonly" (seit 26.12.19-b18): eine Liste
			// ohne sieht keine Variantenstellung, eine mit ":variationsonly"
			// keine der Hauptlinie -- sie bleibt dort unausgewertet
			if (inside ? !(*i)->variations() : (*i)->variationsOnly())
			{
				if (!m_positionFound[k])
					all = false;
				continue;
			}

			if ((*i)->match(info, board, variant, flags))
				m_positionFound[k] = true;
			else if (!m_positionFound[k])
				all = false;
		}
	}

	return all;
}


void
Match::setNextMove(db::Move const* move)
{
	Position::setNextMove(move);
}


// vi:set ts=3 sw=3:
