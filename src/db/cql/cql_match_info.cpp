// ======================================================================
// Author : $Author$
// Version: $Revision: 1382 $
// Date   : $Date: 2017-08-06 10:19:27 +0000 (Sun, 06 Aug 2017) $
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

#include "cql_match_info.h"

#include "db_game_info.h"
#include "db_player.h"
#include "db_tag_set.h"

#include "m_utility.h"

#include <ctype.h>
#include <stdlib.h>

using namespace cql;


// Ein Wort ohne Anfuehrungszeichen ist nach der Hilfe eine Teilzeichenkette
// ohne Unterscheidung von Gross- und Kleinschreibung; cql::Match liefert es
// als "*wort*" mit ignoreCase (seit 26.12.12).
static bool
matchName(mstl::pattern const& pattern, bool ignoreCase, mstl::string const& name)
{
	return ignoreCase ? pattern.match_ignore_case(name) : pattern.match(name);
}
using namespace cql::info;
using namespace db;
using namespace db::color;


Match::~Match() {}


bool
Annotator::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (NamebaseEntry const* annotator = info.annotatorEntry())
		return ::matchName(m_pattern, m_ignoreCase, annotator->name());

	return false;
}


bool
info::Player::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if ((m_colors & (1 << i)) && ::matchName(m_pattern, m_ignoreCase, info.playerEntry(color::ID(i))->name()))
			return true;
	}

	return false;
}


bool
Event::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return ::matchName(m_pattern, m_ignoreCase, info.eventEntry()->name());
}


bool
info::Site::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return ::matchName(m_pattern, m_ignoreCase, info.eventEntry()->site()->name());
}


// Wertung genau der verlangten Art. GameInfo::findRating faellt sonst auf
// die Elo zurueck (gewollt fuer Partienliste und Sortierung); bis 26.12.16
// traf damit ":rating ECF 1500 1600" Partien, die nur Elo fuehren, und
// ":goodgame" hielt jeden mit Elo >= 220 ueber "ECF >= 220" fuer stark.
//
// Scid-Formate (si3/si4/si5) fuehren Titel, Verband und Wertungen ausser Elo
// nicht im Index; nach dem Wiederoeffnen stehen sie nur noch in den Tags der
// Partie (Titel und Wertungen; den Verband schreibt der si3-Encoder nicht).
// Der Treiber reicht die Tags dann ueber Match::setTags herein
// (Section_PlayerData); bis 26.12.19-b8 fand ":title GM" dort nichts.
static uint16_t
strictRating(GameInfo const& info, db::color::ID color, db::rating::Type type)
{
	uint16_t score = info.findRating(color, type, false);

	if (score == 0 && type < rating::Any)
	{
		if (db::TagSet const* tags = Tag::current())
		{
			tag::ID id = color == White ? rating::toWhiteTag(type) : rating::toBlackTag(type);

			if (tags->contains(id))
				score = rating::clip(::strtoul(tags->value(id).c_str(), nullptr, 10));
		}
	}

	return score;
}


static title::ID
playerTitle(GameInfo const& info, db::color::ID color)
{
	title::ID t = info.title(color);

	if (t == title::None)
	{
		if (db::TagSet const* tags = Tag::current())
		{
			tag::ID id = color == White ? tag::WhiteTitle : tag::BlackTitle;

			if (tags->contains(id))
				t = title::fromString(tags->value(id).c_str());
		}
	}

	return t;
}


static country::Code
playerFederation(GameInfo const& info, db::color::ID color)
{
	country::Code c = info.federation(color);

	if (c == country::Unknown)
	{
		if (db::TagSet const* tags = Tag::current())
		{
			tag::ID id = color == White ? tag::WhiteCountry : tag::BlackCountry;

			if (tags->contains(id))
				c = country::fromString(tags->value(id));
		}
	}

	return c;
}


bool
Rating::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		uint16_t score = ::strictRating(info, color::ID(i), m_ratingType);

		// leerer Bereich ("-"): ohne Wertung; bis 26.12.12 passte nie etwas
		if ((m_colors & (1 << i)) && (m_minScore > m_maxScore ? score == 0 : mstl::is_between(score, m_minScore, m_maxScore)))
		{
			return true;
		}
	}

	return false;
}


bool
info::Date::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	db::Date date(info.date());
	return m_min <= date && date <= m_max;
}


bool
info::Eco::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	mstl::string eco(db::Eco(info.eco(variant)).asShortString());

	if (eco.size() < 3)
		return false;	// ohne ECO-Code

	unsigned code = 100*(eco[0] - 'A') + 10*(eco[1] - '0') + (eco[2] - '0');
	return m_min <= code && code <= m_max;
}


bool
EventCountry::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return m_countries.test(info.eventCountry());
}


bool
EventDate::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return m_min <= info.eventDate() && info.eventDate() <= m_max;
}


bool
EventMode::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return bool(m_modes & (1 << info.eventMode()));	// bis 26.12.12 "|": immer wahr
}


bool
EventType::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return bool(m_types & (1 << info.eventType()));	// bis 26.12.12 "|": immer wahr
}


bool
Country::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		// bis 26.12.12 das Land des Turniers statt des Verbands des Spielers
		if ((m_colors & (1 << i)) && m_countries.test(::playerFederation(info, color::ID(i))))
			return true;
	}

	return false;
}


bool
GameNumber::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return m_min <= gameNumber && gameNumber <= m_max;
}


bool
HasAnnotation::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return info.countAnnotations() > 0;
}


bool
HasComments::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (info.countComments() == 0)
		return false;

	return m_langFlags == 0 || (m_langFlags & AnyLanguage) || (info.langFlags() & m_langFlags);
}


bool
HasVariation::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return info.countVariations() > 0;
}


bool
GameMarkers::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	// "eine der Marken" (Hilfe zu :hasmarker); bis 26.12.12 alle, und ohne
	// Angabe (alle Bits gesetzt) passte damit nie eine Partie
	return info.flags() & m_flags;
}


bool
Gender::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if ((m_colors & (1 << i)) && info.sex(db::color::ID(i)) == m_sex)
			return true;
	}

	return false;
}


bool
IsComputer::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if ((m_colors & (1 << i)) && info.playerType(db::color::ID(i)) == species::Program)
			return true;
	}

	return false;
}


bool
IsHuman::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if ((m_colors & (1 << i)) && info.playerType(db::color::ID(i)) == species::Human)
			return true;
	}

	return false;
}


bool
IsChess960::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return variant::isChess960(info.idn());
}


bool
IsShuffleChess::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return variant::isShuffleChess(info.idn());
}


bool
PlyCount::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return m_min <= info.plyCount() && info.plyCount() <= m_max;
}


bool
StartPosition::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (m_none)
		return info.idn() == 0;

	if (m_positions.test(0))
		return info.idn() == 0 || info.idn() > 4*960;

	if (m_positions.test(info.idn()))
		return true;

	if (!isAntichessExceptLosers(variant))
		return false;

	if (info.idn() > 3*960)
		return m_positions.test(info.idn() - 3*960);

	return false;
}


bool
Result::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return (1u << info.result()) & m_results;
}


bool
Round::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (m_subround && m_subround != info.subround())
		return false;

	return m_min <= info.round() && info.round() <= m_max;
}


bool
Subround::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return info.round() && m_min <= info.subround() && info.subround() <= m_max;
}


bool
AverageRating::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	unsigned w = ::strictRating(info, White, m_ratingType);
	unsigned b = ::strictRating(info, Black, m_ratingType);

	if (m_min > m_max)
		return w == 0 && b == 0;

	unsigned avg;

	if (w && b)
		avg = (w + b + 1)/2;
	else if (m_bothRequired || (w == 0 && b == 0))
		return false;
	else
		avg = w + b;

	return m_min <= avg && avg <= m_max;
}


bool
RatingDifference::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	unsigned w = ::strictRating(info, White, m_ratingType);
	unsigned b = ::strictRating(info, Black, m_ratingType);

	if (w == 0 || b == 0)
		return false;

	unsigned diff = w > b ? w - b : b - w;
	return m_min <= diff && diff <= m_max;
}


db::TagSet const* info::Tag::m_current = 0;


info::Tag::Tag(mstl::string const& name, mstl::string const& value, bool hasValue, bool ignoreCase)
	:m_name(name)
	,m_value(value)
	,m_hasValue(hasValue)
	,m_ignoreCase(ignoreCase)
{
}


void
info::Tag::setCurrent(db::TagSet const* tags)
{
	m_current = tags;
}


bool
info::Tag::matchValue(mstl::string const& value) const
{
	return !m_hasValue || ::matchName(m_value, m_ignoreCase, value);
}


bool
info::Tag::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (!m_current)
		return false;

	for (tag::ID id = m_current->findFirst(); id < tag::ExtraTag; id = m_current->findNext(id))
	{
		// beim Laden berechnete Tags (Opening aus der ECO-Einordnung) stehen
		// nicht in der Partie
		if (!m_current->isUserSupplied(id))
			continue;

		if ((m_name.empty() || m_name == tag::toName(id)) && matchValue(m_current->value(id)))
			return true;
	}

	for (unsigned i = 0, n = m_current->countExtra(); i < n; ++i)
	{
		TagSet::Tag const& t = m_current->extra(i);

		if ((m_name.empty() || m_name == t.name) && matchValue(t.value))
			return true;
	}

	return false;
}


bool
NoAnnotator::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	NamebaseEntry const* annotator = info.annotatorEntry();
	return annotator == 0 || annotator->name().empty();
}


int SpecialGameMarkers::m_invalidMoves = -1;
bool SpecialGameMarkers::m_added = false;


void
SpecialGameMarkers::setInvalidMoves(int state)
{
	m_invalidMoves = state;
}


// "added" (seit 26.12.20-b1): die Partieangaben wissen nicht, ob eine Partie
// in dieser Sitzung angefuegt wurde -- das weiss nur die Datenbank, der
// Treiber reicht es je Partie herein. Bis dahin traf "added" nie.
void
SpecialGameMarkers::setAdded(bool added)
{
	m_added = added;
}


bool
SpecialGameMarkers::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return	((m_flags & Flag_InvalidMove) && m_invalidMoves == 1)
			|| ((m_flags & Flag_Added) && m_added)
			|| ((m_flags & GameInfo::Flag_Deleted) && info.isDeleted())
			|| ((m_flags & GameInfo::Flag_Changed) && info.isChanged())
			|| ((m_flags & GameInfo::Flag_Illegal_Castling) && info.containsIllegalCastlings())
			|| ((m_flags & GameInfo::Flag_Illegal_Move) && info.containsIllegalMoves());
}


info::Comment::Comments const* info::Comment::m_current = 0;


// Teilzeichenkette (Hilfe): das Muster wird in "*...*" gehuellt und ueber den
// ganzen Kommentar verglichen. mstl::pattern::search ist dafuer unbrauchbar --
// der einfache Zweig arbeitet mit einem Nullzeiger weiter, wenn das erste
// Zeichen fehlt, und beendete das Programm (gemessen 26.12.15).
info::Comment::Comment(mstl::string const& pattern)
	:m_pattern("*" + pattern + "*")
{
}


void
info::Comment::setCurrent(Comments const* comments)
{
	m_current = comments;
}


bool
info::Comment::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (!m_current)
		return false;

	for (unsigned i = 0; i < m_current->size(); ++i)
	{
		mstl::string const& c = (*m_current)[i];

		if (m_pattern.match(c))
			return true;
	}

	return false;
}


info::EventCategory::EventCategory(unsigned min, unsigned max)
	:m_min(min)
	,m_max(max)
{
}


// Arabische oder roemische Zahl (I..C); 0, wenn keine
unsigned
info::EventCategory::parseValue(char const* s, char const* e)
{
	if (s == e)
		return 0;

	if (::isdigit(*s))
	{
		unsigned v = 0;

		for ( ; s < e; ++s)
		{
			if (!::isdigit(*s) || v > 1000)
				return 0;
			v = 10*v + (*s - '0');
		}

		return v;
	}

	unsigned v = 0;
	unsigned prev = 0;

	for (char const* p = e; p > s; )
	{
		unsigned d;

		switch (*--p)
		{
			case 'I': case 'i': d = 1; break;
			case 'V': case 'v': d = 5; break;
			case 'X': case 'x': d = 10; break;
			case 'L': case 'l': d = 50; break;
			case 'C': case 'c': d = 100; break;
			default: return 0;
		}

		if (d < prev)
			v -= d;
		else
			v += (prev = d);
	}

	return v;
}


bool
info::EventCategory::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	db::TagSet const* tags = Tag::current();
	unsigned v = 0;

	if (tags && tags->contains(tag::EventCategory))
	{
		mstl::string const& s = tags->value(tag::EventCategory);
		v = parseValue(s.begin(), s.end());
	}

	return m_min <= v && v <= m_max;
}


bool
info::GoodGame::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	if (info.timeMode() != time::Normal && info.timeMode() != time::Corr)
		return false;

	if (info.eventType() == event::Simultan)
		return false;

	unsigned plies = info.plyCount();

	if (plies < 16)
		return false;

	if (info.result() == result::Draw && plies < 40)
		return false;

	unsigned const Titles =	title::fromID(title::IM) | title::fromID(title::GM)
								 | title::fromID(title::WIM) | title::fromID(title::WGM)
								 | title::fromID(title::CIM) | title::fromID(title::CGM);

	for (unsigned i = 0; i < 2; ++i)
	{
		color::ID c = color::ID(i);

		if (title::fromID(::playerTitle(info, c)) & Titles)
			return true;

		if (	::strictRating(info, c, rating::Elo) >= 2350
			|| ::strictRating(info, c, rating::DWZ) >= 2350
			|| ::strictRating(info, c, rating::ECF) >= 220
			|| ::strictRating(info, c, rating::ICCF) >= 2350
			|| ::strictRating(info, c, rating::USCF) >= 2375)
		{
			return true;
		}
	}

	return false;
}


bool
Termination::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return m_reasons & (1u << info.terminationReason());
}


bool
TimeMode::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	return m_modes & (1u << info.timeMode());
}


bool
Title::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if ((m_colors & (1 << i)) && (m_titles & title::fromID(::playerTitle(info, db::color::ID(i)))))
			return true;
	}

	return false;
}


bool
Variant::match(GameInfo const& info, Match::Variant variant, unsigned gameNumber)
{
	if (isAntichessExceptLosers(variant))
	{
		if (m_variants & variant::Antichess)
			return true;

		// bis 26.12.12 mit variant::Giveaway/Suicide, die das Antichess-Bit
		// enthalten: jede der beiden passte auf beide Spielarten
		if ((m_variants & Giveaway) && info.isGiveaway())
			return true;

		if ((m_variants & Suicide) && info.isSuicide())
			return true;

		return false;
	}

	return m_variants & variant;
}


bool
Year::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	unsigned year = info.date().year();
	return m_min <= year && year <= m_max;
}


bool
BirthYear::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if (m_colors & (1 << i))
		{
			// ohne Eintrag im Spielerlexikon kein Player (bis 26.12.12: Absturz)
			db::Player const* player = info.player(db::color::ID(i));

			if (!player)
				continue;

			db::Date const& date = player->dateOfBirth();

			if (date && mstl::is_between(unsigned(date.year()), m_min, m_max))
				return true;
		}
	}

	return false;
}


bool
DeathYear::match(GameInfo const& info, Variant variant, unsigned gameNumber)
{
	static_assert((White | Black) == 1, "loop not working");

	for (unsigned i = 0; i < 2; ++i)
	{
		if (m_colors & (1 << i))
		{
			// wie BirthYear: eine der Farben genuegt; bis 26.12.12 entschied die
			// erste allein, und ohne Lexikoneintrag stuerzte das Programm ab
			db::Player const* player = info.player(db::color::ID(i));

			if (!player)
				continue;

			db::Date const& date = player->dateOfDeath();

			if (date && mstl::is_between(unsigned(date.year()), m_min, m_max))
				return true;
		}
	}

	return false;
}

// vi:set ts=3 sw=3:
