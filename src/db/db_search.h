// ======================================================================
// Author : $Author$
// Version: $Revision: 1453 $
// Date   : $Date: 2017-12-11 14:27:52 +0000 (Mon, 11 Dec 2017) $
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
// Copyright: (C) 2009-2017 Gregor Cramer
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#ifndef _db_search_included
#define _db_search_included

#include "db_date.h"
#include "db_board.h"

#include "m_string.h"
#include "m_ref_counter.h"
#include "m_ref_counted_ptr.h"

namespace db {

class GameInfo;
class NamebasePlayer;
class NamebaseEvent;
class NamebaseSite;
class NamebaseAnnotator;
class Database;

class Search : public mstl::ref_counter
{
public:

	virtual ~Search() noexcept = 0;
	virtual bool match(GameInfo const& info) const = 0;
};

class SearchOpAnd : public Search
{
public:

	bool match(GameInfo const& info) const override;
	void append(Search* search);
};

class SearchOpOr : public Search
{
public:

	bool match(GameInfo const& info) const override;
	void append(Search* search);
};

class SearchOpNot : public Search
{
public:

	typedef mstl::ref_counted_ptr<Search> SearchP;

	SearchOpNot(SearchP const& search);
	~SearchOpNot() noexcept;

#if HAVE_C11_MOVE_CONSTRCUTOR_AND_ASSIGMENT_OPERATOR
	SearchOpNot(SearchOpNot&& search);
	SearchOpNot& operator=(SearchOpNot&& search);
#endif

	bool match(GameInfo const& info) const override;

private:

	SearchP m_search;
};

class SearchPlayer : public Search
{
public:

	SearchPlayer(NamebasePlayer const* entry);

	bool match(GameInfo const& info) const override;

private:

	NamebasePlayer const* m_entry;
};

class SearchEvent : public Search
{
public:

	SearchEvent(NamebaseEvent const* entry);

	bool match(GameInfo const& info) const override;

private:

	NamebaseEvent const* m_entry;
};

class SearchGameEvent : public Search
{
public:

	SearchGameEvent(NamebaseEvent const* entry, Date const& gameDate);

	bool match(GameInfo const& info) const override;

private:

	NamebaseEvent const* m_entry;
	Date m_firstDate;
	Date m_lastDate;
};

class SearchSite : public Search
{
public:

	SearchSite(NamebaseSite const* entry);

	bool match(GameInfo const& info) const override;

private:

	NamebaseSite const* m_entry;
};

class SearchAnnotator : public Search
{
public:

	SearchAnnotator(mstl::string const& name);

	bool match(GameInfo const& info) const override;

private:

	mstl::string m_name;
};

class SearchPosition : public Search
{
public:

	SearchPosition(uint16_t idn);

	bool match(GameInfo const& info) const override;

private:

	uint16_t m_idn;
};

/// Partien, in deren Hauptvariante die Stellung vorkommt (Lage der
/// Figuren, Zugrecht, Rochaderechte, en passant). Vorgefiltert wird wie im
/// Zugbaum ueber die Signatur des Partieendes; dekodiert wird nur, was die
/// Stellung erreichen kann.
///
/// Nur die Hauptvariante: die Decoder brechen findExactPosition ab, sobald
/// die Hauptvariante die Bauernstruktur nicht mehr erreichen kann, und
/// sehen anstehende Varianten dann nicht mehr an (sci_decoder.cpp,
/// searchForPosition). Darum ist auch die Variantensuche im Zugbaum
/// abgeschaltet (app-tree.tcl, "not yet working").
class SearchBoard : public Search
{
public:

	/// hpSig ist die Heimbauern-Signatur der Zugfolge zur Stellung
	/// (Game::currentLine); ohne Zugfolge aus der Grundstellung
	/// useHpSig = false, dann wird nur Material und Bauernstruktur verglichen.
	SearchBoard(Database& db, Board const& position, bool useHpSig, uint16_t hpSig);

	bool match(GameInfo const& info) const override;

private:

	Database*	m_db;
	Board			m_position;
	bool			m_useHpSig;
	uint16_t		m_hpSig;
};

#if 0
class SearchRating : public Search
{
public:

	Search(unsigned minRatingW, unsigned maxRatingW, unsigned minRatingB, unsigned maxRatingB);

	Type type() const;
	bool match(GameInfo const& info) override;

private:

	unsigned m_minW;
	unsigned m_maxW;
	unsigned m_minB;
	unsigned m_maxB;
};
#endif

} // namespace db

#endif // _db_search_included

// vi:set ts=3 sw=3:
