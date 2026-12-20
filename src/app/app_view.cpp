// ======================================================================
// Author : $Author$
// Version: $Revision: 1522 $
// Date   : $Date: 2018-09-16 13:56:42 +0000 (Sun, 16 Sep 2018) $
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

#include "app_view.h"
#include "app_cursor.h"
#include "app_application.h"

#include "db_database.h"
#include "db_filter.h"
#include "db_game.h"
#include "db_move_node.h"
#include "db_pgn_writer.h"
#include "db_log.h"
#include "db_exception.h"

#include "sci_codec.h"
#include "sci_consumer.h"
#include "sci_encoder.h"

#include "si3_codec.h"
#include "si3_consumer.h"

#include "cql_match.h"
#include "cql_common.h"
#include "cql_designator.h"
#include "cql_match_board.h"

#include "u_misc.h"
#include "u_zstream.h"
#include "u_progress.h"

#include "sys_utf8_codec.h"
#include "sys_file.h"
#include "sys_info.h"

#include "m_vector.h"
#include "m_assert.h"

#include <cstring>

using namespace db;
using namespace app;


enum { MaxRandom = 2097152 };


inline
static Filter::ResizeMode
map(View::UpdateMode mode)
{
	return mode == View::AddNewGames ? Filter::AddNewIndices : Filter::LeaveEmpty;
}


namespace {

struct WriteGuard
{
	void release() { m_app.setIsWriting(); }

	WriteGuard(Application& app, Database const& base)
		:m_app(app)
	{
		if (!base.isMemoryOnly())
			m_app.setIsWriting(base.name());
	}

	WriteGuard(Application& app, mstl::string const& name) :m_app(app) { m_app.setIsWriting(name); }

	~WriteGuard() { release(); }

	Application& m_app;
};

} // namespace


View::View(Application& app, Cursor& cursor)
	:m_app(app)
	,m_cursor(cursor)
{
	initialize();

	for (unsigned i = 0; i < table::LAST; ++i)
		m_updateMode[i] = NotNeeded;

	m_updateMode[table::Games  ] = AddNewGames;
	m_updateMode[table::Players] = AddNewGames;
	m_updateMode[table::Events ] = AddNewGames;
}


View::View(View& view)
	:m_app(view.m_app)
	,m_cursor(view.m_cursor)
{
	::memcpy(m_updateMode, view.m_updateMode, sizeof(m_updateMode));

	for (unsigned i = 0; i < table::LAST; ++i)
	{
		m_filter[i].swap(view.m_filter[i]);
		m_selector[i].swap(view.m_selector[i]);
	}
}


View::View(Application& app, Cursor& cursor, UpdateModeList const& updateMode)
	:m_app(app)
	,m_cursor(cursor)
{
	::memcpy(m_updateMode, updateMode, sizeof(updateMode));
	initialize();
}


Database const&
View::database() const
{
	return *m_cursor.m_db;
}


Database&
View::database()
{
	return *m_cursor.m_db;
}


void
View::initialize()
{
	for (unsigned i = 0; i < table::LAST; ++i)
	{
		switch (i)
		{
			case table::Annotators:
			case table::Positions:
				break; // nothing to do

			default:
				m_filter[i].resize(m_cursor.m_db->count(table::Type(i)), Filter::LeaveEmpty);
				m_filter[i].set();
				break;
		}
	}
}


void
View::update()
{
	for (unsigned i = 0; i < table::LAST; ++i)
	{
		if (m_updateMode[i] != NotNeeded)
		{
			switch (i)
			{
				case table::Annotators:
				case table::Positions:
					break; // nothing to do

				default:
					m_filter[i].resize(m_cursor.m_db->count(table::Type(i)), ::map(m_updateMode[i]));
					m_selector[i].update(m_cursor.m_db->count(table::Type(i)));
					break;
			}
		}
	}
}


unsigned
View::count(table::Type type) const
{
	M_REQUIRE(isUsed(type));

	switch (type)
	{
		case table::Annotators:			return m_cursor.m_db->countAnnotators();
		case table::Positions:			return m_cursor.m_db->countPositions();
		default:								return m_filter[type].count();
	}

	return 0; // never reached
}


unsigned
View::total(table::Type type) const
{
	M_REQUIRE(isUsed(type));

	switch (type)
	{
		case table::Annotators:			return m_cursor.m_db->countAnnotators();
		case table::Positions:			return m_cursor.m_db->countPositions();
		default:								return m_filter[type].size();
	}

	return 0; // never reached
}


unsigned
View::index(table::Type type, unsigned index) const
{
	M_REQUIRE(isUsed(type));
	M_REQUIRE(index < count(type));

	return m_selector[type].lookup(index);
}


int
View::lookupGameIndex(unsigned number) const
{
	M_REQUIRE(isUsed(table::Games));
	M_REQUIRE(number < total(table::Games));

	return m_filter[table::Games].contains(number) ? int(m_selector[table::Games].find(number)) : -1;
}


int
View::lookupPlayer(mstl::string const& name) const
{
	M_REQUIRE(isUsed(table::Players));
	return m_selector[table::Players].findPlayer(*m_cursor.m_db, name);
}


int
View::lookupPlayerIndex(unsigned number) const
{
	M_REQUIRE(isUsed(table::Players));
	return m_filter[table::Players].contains(number) ? int(m_selector[table::Players].find(number)) : -1;
}


int
View::lookupEvent(mstl::string const& name) const
{
	M_REQUIRE(isUsed(table::Events));
	return m_selector[table::Events].findEvent(*m_cursor.m_db, name);
}


int
View::lookupEventIndex(unsigned number) const
{
	M_REQUIRE(isUsed(table::Events));
	return m_filter[table::Events].contains(number) ? int(m_selector[table::Events].find(number)) : -1;
}


int
View::lookupSite(mstl::string const& name) const
{
	M_REQUIRE(isUsed(table::Sites));
	return m_selector[table::Sites].findSite(*m_cursor.m_db, name);
}


int
View::lookupSiteIndex(unsigned number) const
{
	M_REQUIRE(isUsed(table::Sites));
	return m_filter[table::Sites].contains(number) ? int(m_selector[table::Sites].find(number)) : -1;
}


int
View::lookupPositionIndex(unsigned number) const
{
	M_REQUIRE(isUsed(table::Positions));
	return m_selector[table::Positions].find(number);
}


int
View::lookupAnnotator(mstl::string const& name) const
{
	M_REQUIRE(isUsed(table::Annotators));
	return m_selector[table::Annotators].findAnnotator(*m_cursor.m_db, name);
}


int
View::lookupPosition(uint16_t idn) const
{
	M_REQUIRE(isUsed(table::Positions));
	return m_selector[table::Positions].findPosition(*m_cursor.m_db, idn);
}


int
View::findPlayer(util::Pattern const& pattern, unsigned startIndex) const
{
	M_REQUIRE(isUsed(table::Players));
	return m_selector[table::Players].searchPlayer(*m_cursor.m_db, pattern, startIndex);
}


int
View::findEvent(util::Pattern const& pattern, unsigned startIndex) const
{
	M_REQUIRE(isUsed(table::Events));
	return m_selector[table::Events].searchEvent(*m_cursor.m_db, pattern, startIndex);
}


int
View::findSite(util::Pattern const& pattern, unsigned startIndex) const
{
	M_REQUIRE(isUsed(table::Sites));
	return m_selector[table::Sites].searchSite(*m_cursor.m_db, pattern, startIndex);
}


int
View::findAnnotator(util::Pattern const& pattern, unsigned startIndex) const
{
	M_REQUIRE(isUsed(table::Annotators));
	return m_selector[table::Annotators].searchAnnotator(*m_cursor.m_db, pattern, startIndex);
}


void
View::sort(attribute::game::ID attr, order::ID order, rating::Type ratingType)
{
	M_REQUIRE(isUsed(table::Games));
	m_selector[table::Games].sort(*m_cursor.m_db, attr, order, ratingType);
}


void
View::sort(attribute::player::ID attr, order::ID order, rating::Type ratingType)
{
	M_REQUIRE(isUsed(table::Players));
	m_selector[table::Players].sort(*m_cursor.m_db, attr, order, ratingType);
}


void
View::sort(attribute::event::ID attr, order::ID order)
{
	M_REQUIRE(isUsed(table::Events));
	m_selector[table::Events].sort(*m_cursor.m_db, attr, order);
}


void
View::sort(attribute::site::ID attr, order::ID order)
{
	M_REQUIRE(isUsed(table::Sites));
	m_selector[table::Sites].sort(*m_cursor.m_db, attr, order);
}


void
View::sort(attribute::annotator::ID attr, order::ID order)
{
	M_REQUIRE(isUsed(table::Annotators));
	m_selector[table::Annotators].sort(*m_cursor.m_db, attr, order);
}


void
View::sort(attribute::position::ID attr, order::ID order)
{
	M_REQUIRE(isUsed(table::Positions));
	m_selector[table::Positions].sort(*m_cursor.m_db, attr, order);
}


void
View::reverseOrder(table::Type type)
{
	M_REQUIRE(isUsed(type));
	m_selector[type].reverse(*m_cursor.m_db);
}


void
View::resetOrder(table::Type type)
{
	M_REQUIRE(isUsed(type));
	m_selector[type].reset(*m_cursor.m_db);
}


void
View::updateSelector(table::Type type)
{
	M_REQUIRE(isUsed(type));

	switch (type)
	{
		case table::Annotators:
		case table::Positions:
			m_selector[type].update();
			break;

		default:
			m_selector[type].update(m_filter[type]);
			break;
	}
}


void
View::searchGames(Query const& query)
{
	M_REQUIRE(isUsed(table::Games));

	m_filter[table::Games].search(query, m_cursor.m_db->content());
	m_selector[table::Games].update(m_filter[table::Games]);
}


// CQL ist seit 26.12.12 erreichbar. Bis dahin gab es keinen Treiber, der eine
// Abfrage auf die Partien einer Datenbank anwendet: cql::Match wurde
// uebersetzt, aber nirgends aufgerufen. Abgedeckt sind Partieangaben, Zuege
// und Stellungen der Hauptvariante; eine Partie trifft, sobald eine ihrer
// Stellungen trifft.
// Tagging (seit 26.12.15): jede Figur der Ausgangsstellung erhaelt eine Marke,
// die ihr ueber Zuege und Umwandlung folgt; eingesetzte Figuren (Crazyhouse)
// erhalten neue. Gefuehrt wird nur die Hauptlinie, wie bei der Suche selbst.
namespace {

struct Marks
{
	int	sq[64];
	int	next;

	void init(Board const& board)
	{
		next = 0;

		for (unsigned i = 0; i < 64; ++i)
			sq[i] = board.piece(Square(i)) == piece::None ? -1 : next++;
	}

	void apply(Move const& move)
	{
		if (move.isNull())
			return;

		if (move.isPieceDrop())
		{
			sq[move.to()] = next++;
		}
		else if (move.isCastling())
		{
			int k = sq[move.castlingKingFrom()];
			int r = sq[move.castlingRookFrom()];

			sq[move.castlingKingFrom()] = sq[move.castlingRookFrom()] = -1;
			sq[move.castlingKingTo()] = k;
			sq[move.castlingRookTo()] = r;
		}
		else
		{
			if (move.isEnPassant())
				sq[move.enPassantSquare()] = -1;

			sq[move.to()] = sq[move.from()];
			sq[move.from()] = -1;
		}
	}
};


// Bit 6*Farbe + Art - 1, wie Designator::typeMask
void
noteTypes(Board const& board, Marks const& marks, mstl::vector<unsigned>& seen)
{
	for (unsigned i = 0; i < 64; ++i)
	{
		int m = marks.sq[i];

		if (m < 0)
			continue;

		if (unsigned(m) >= seen.size())
			seen.resize(m + 1, 0);

		piece::Type type = board.piece(Square(i));

		if (type != piece::None)
			seen[m] |= 1u << (6*board.color(Square(i)) + type - 1);
	}
}

// Schneller Lesepfad der CQL-Suche (seit 26.12.19-b3): braucht die Abfrage
// nur Stellungen und Zuege der Hauptlinie, liest der Decoder die Zuege als
// Zugnummern in einen Puffer (wie die Zugliste, app_move_list_thread.cpp),
// statt die Partie samt Baum, Kommentaren und Tags als Game aufzubauen.
// Seit 26.12.19-b6 liest der Decoder Zug fuer Zug (db::LineCursor), bis die
// Abfrage entschieden ist: fast die ganze Zeit ging ins Dekodieren, nicht
// ins Lesen des Satzes (gemessen an 20 000 Partien: "Qd1" mit 2 Halbzuegen
// 0,14 s, mit der ganzen Hauptlinie 2,0 s). b5 las dafuer erst 8 Halbzuege
// und dann noch einmal alles.
struct MainlineReader
{
	enum { Capacity = 1 << 14, Chunk = 4 };

	// ueber den Leser der Datenbank, nicht den asynchronen der Zugliste: der
	// liest von der Platte und sieht frisch importierte Partien noch nicht
	// (gemessen: "read error", danach scheiterte das Schliessen)
	MainlineReader(Database& db)
		:m_db(db)
		,m_line(Capacity)
		,m_cursor(0)
		,m_length(0)
		,m_ended(true)
	{
	}

	~MainlineReader() { close(); }

	// die ganze Hauptlinie ("end-N" braucht ihre Laenge, die alten
	// SCI-Fassungen haben keinen Cursor); false: der volle Pfad muss es tun
	// (Fehler, leere oder ueberlange Hauptlinie -- 0 ist beim Decoder
	// zugleich die Fehlermeldung)
	bool load(unsigned index, Board& start, unsigned& length, variant::Type& variant)
	{
		close();
		m_length = length = m_db.loadMainline(index, m_line.begin(), Capacity, start, variant);
		m_ended = true;
		return 0 < length && length < Capacity;
	}

	// Zug fuer Zug; false: dieser Codec kann es nicht, oder die Partie war
	// nicht zu oeffnen
	bool open(unsigned index, Board& start, variant::Type& variant)
	{
		close();
		m_cursor = m_db.openMainline(index, start, variant);
		m_length = 0;
		m_ended = false;
		return m_cursor != 0;
	}

	// 1: Zug i ist da; 0: die Hauptlinie endet vor ihm; -1: Fehler in den
	// Partiedaten oder ueberlange Hauptlinie
	int fetch(unsigned i)
	{
		while (i >= m_length)
		{
			if (m_ended)
				return 0;
			if (m_length + Chunk >= Capacity)
				return -1;

			unsigned n;

			try
			{
				n = m_cursor->next(m_line.begin() + m_length, Chunk);
			}
			catch (...)
			{
				return -1;
			}

			if (n < Chunk)
				m_ended = true;

			m_length += n;
		}

		return 1;
	}

	// vor dem Lesen der naechsten Partie (der Cursor zeigt in den Puffer)
	void close()
	{
		delete m_cursor;
		m_cursor = 0;
	}

	uint16_t operator[](unsigned i) const { return m_line[i]; }

	Database&					m_db;
	mstl::vector<uint16_t>	m_line;
	db::LineCursor*			m_cursor;
	unsigned						m_length;
	bool							m_ended;
};


// Folgen sehen voraus: ausgewertet wird ueber die vorab angelegten
// Stellungen der Hauptlinie (gemeinsam fuer den schnellen und den vollen
// Pfad, seit 26.12.20-b4).
static bool
matchGameLine(cql::Match& match, GameInfo const& info, variant::Type variant,
				  cql::board::GameLine::Entries const& entries, int const* binding)
{
	cql::board::GameLine::set(&entries, binding);

	bool found = false;

	// mit ":exclude" bis zum Ende oder zum Ausschluss weiter
	for (unsigned i = 0; i < entries.size() && (!found || match.hasExclude()); ++i)
	{
		cql::board::GameLine::select(i);
		cql::board::SequenceEntry const& e = entries[i];

		if (match.match(info, e.board, variant, e.flags))
			found = true;

		if (!match.proceed())	// ":cut", ":exclude"
			break;
	}

	cql::Match::setNextMove(0);
	cql::board::GameLine::set(0, 0);
	return found && !match.excluded();
}


// Die Abfrage braucht nur Brett und Zuege der Hauptlinie. Folgen ohne
// Tagging gehen seit 26.12.20-b4 auch diesen Weg (vorher den vollen Pfad,
// gut fuenfmal langsamer -- die Zeit ging ins Laden der Partie, nicht ins
// Kopieren der Bretter).
static bool
fitsMainlineReader(cql::Match const& match, Database const& db)
{
	unsigned sections = match.sections();

	if (sections & (	cql::Match::Section_Tags
						 | cql::Match::Section_Variations
						 | cql::Match::Section_Comments
						 | cql::Match::Section_Invalid
						 | cql::Match::Section_Legality))
	{
		return false;
	}

	// Spielerangaben stehen in Scid-Formaten nur in den Tags
	if ((sections & cql::Match::Section_PlayerData) && format::isScidFormat(db.format()))
		return false;

	// Dreischach in Scid-Datenbanken (Tag "Variant") meldet loadMainline
	// seit 26.12.19-b4 mit; bis dahin gingen alle Scid-Formate den vollen Pfad
	return match.countTags() == 0;
}


// Wie die Schleife in matchGameCql, nur auf einem Brett statt einem Game.
// Gibt -1 zurueck, wenn der volle Pfad uebernehmen muss.
static int
matchMainlineCql(	cql::Match& match,
						GameInfo const& info,
						variant::Type variant,
						MainlineReader& reader,
						unsigned index)
{
	Board board;
	variant::Type boardVariant;	// wie Game: Dreischach (Scid), Antichess-Art
	unsigned sections = match.sections();

	// "end-N" braucht die Laenge der Hauptlinie vorab
	if ((sections & cql::Match::Section_GameEnd) || !reader.open(index, board, boardVariant))
	{
		unsigned length;

		if (!reader.load(index, board, length, boardVariant))
			return -1;

		if (sections & cql::Match::Section_GameEnd)
			cql::Match::setEndPly(board.plyNumber() + length);
	}

	// leere Hauptlinie oder Fehler gleich am Anfang: der volle Pfad, noch
	// ist keine Stellung ausgewertet
	if (reader.fetch(0) <= 0)
	{
		reader.close();
		return -1;
	}

	unsigned flags = cql::flags::IsInitialPosition;
	bool found = false;

	if (sections & cql::Match::Section_Sequence)
	{
		cql::board::GameLine::Entries entries;

		for (unsigned i = 0; ; ++i)
		{
			int available = reader.fetch(i);

			if (available < 0)
			{
				// noch keine Stellung ausgewertet: der volle Pfad faengt sauber an
				reader.close();
				return -1;
			}

			bool atEnd = available == 0;

			entries.push_back(cql::board::SequenceEntry());
			cql::board::SequenceEntry& e = entries.back();

			e.board = board;
			e.flags = flags | (atEnd ? unsigned(cql::flags::IsFinalPosition) : 0u);
			e.hasMove = !atEnd;

			if (atEnd)
				break;

			// wie unten
			e.move = board.makeMove(reader[i]);
			board.prepareUndo(e.move);
			e.move.setColor(board.sideToMove());
			e.move.setLegalMove();
			board.doMove(e.move, boardVariant);
			flags = 0;
		}

		reader.close();
		return matchGameLine(match, info, variant, entries, 0);
	}

	for (unsigned i = 0; ; ++i)
	{
		int available = reader.fetch(i);

		if (available < 0)
		{
			// es sind schon Stellungen ausgewertet: Zustand der Abfrage
			// zuruecksetzen (doMatch -> reset), dann faengt der volle Pfad
			// sauber an. Das Spielinfo passte eben schon.
			reader.close();
			match.match(info, variant, index);
			return -1;
		}

		bool atEnd = available == 0;
		Move next;

		if (atEnd)
		{
			flags |= cql::flags::IsFinalPosition;
		}
		else
		{
			// wie der Decoder (sci_decoder.cpp, decodeMove): Rueckzug
			// vorbereiten, Farbe setzen, als zulaessig kennzeichnen
			next = board.makeMove(reader[i]);
			board.prepareUndo(next);
			next.setColor(board.sideToMove());
			next.setLegalMove();
		}

		cql::Match::setNextMove(atEnd ? 0 : &next);
		bool hit = match.match(info, board, variant, flags);
		cql::Match::setNextMove(0);

		if (hit)
		{
			if (!match.hasExclude())
			{
				reader.close();
				return 1;
			}
			found = true;
		}

		if (atEnd || !match.proceed())
		{
			reader.close();
			return found && !match.excluded();
		}

		board.doMove(next, boardVariant);
		flags = 0;
	}

	return 0;
}

} // namespace


// Varianten (seit 26.12.19-b18, ":variations"/":variationsonly"): Hauptlinie
// und alle Varianten, Tiefe zuerst -- an jeder Verzweigung erst die
// Varianten, dann weiter in der Linie. Die Ausgangsstellung einer Variante
// (die Stellung der Elternlinie) wird fuer jede Variante noch einmal
// ausgewertet, mit deren erstem Zug als naechstem Zug und als
// Variantenstellung gekennzeichnet -- sonst saehe keine Zugbedingung den
// ersten Zug einer Variante. Folgen (GameLine) gehen diesen Weg nicht,
// Match::parse weist die Verbindung ab.
namespace {

struct VariationWalk
{
	cql::Match&			match;
	GameInfo const&	info;
	variant::Type		variant;
	int const*			binding;
	bool					found;
	bool					stop;
};

} // namespace


static void
walkLine(VariationWalk& w, MoveNode const* node, Board board, Marks marks, unsigned flags, bool inside)
{
	for (;;)
	{
		MoveNode const* next = node->next();
		bool atEnd = !next || next->atLineEnd();

		{
			unsigned f = flags;

			if (inside)
				f |= cql::flags::IsInsideVariation | (atEnd ? unsigned(cql::flags::IsLineEnd) : 0u);
			else if (atEnd)
				f |= cql::flags::IsFinalPosition;	// ":terminal": Ende der Partie, nicht einer Variante

			cql::Match::setNextMove(atEnd ? 0 : &next->move());
			if (w.binding)
				cql::Designator::setTagState(marks.sq, &board, w.binding);
			bool hit = w.match.match(w.info, board, w.variant, f);
			cql::Match::setNextMove(0);

			if (hit)
			{
				w.found = true;

				if (!w.match.hasExclude())
				{
					w.stop = true;
					return;
				}
			}

			if (!w.match.proceed())	// ":cut", ":exclude"
			{
				w.stop = true;
				return;
			}
		}

		if (atEnd)
			return;

		for (unsigned i = 0; i < next->variationCount(); ++i)
		{
			walkLine(w, next->variation(i), board, marks, 0, true);

			if (w.stop)
				return;
		}

		if (w.binding)
			marks.apply(next->move());

		board.doMove(next->move(), w.variant);
		node = next;
		flags = 0;
	}
}


static bool
matchGameCql(	cql::Match& match,
					Database& db,
					unsigned index,
					variant::Type variant,
					Game& game,
					bool loaded,
					int const* binding,
					MainlineReader* reader = 0)
{
	GameInfo const& info = db.gameInfo(index);
	unsigned sections = match.sections();
	TagSet tags;
	Marks marks;

	// ":tag" (seit 26.12.12) braucht die Tags der Partiedaten; uebergeben
	// werden nur die, die der Index nicht fuehrt. Ebenso Titel, Verband und
	// Wertungen ausser Elo in Scid-Formaten: deren Index fuehrt sie nicht
	// (seit 26.12.19-b8, cql_match_info.cpp)
	if (	(sections & cql::Match::Section_Tags)
		|| ((sections & cql::Match::Section_PlayerData) && format::isScidFormat(db.format())))
	{
		if (!loaded && db.loadGame(index, game) != load::Ok)
			return false;

		loaded = true;
		tags = game.tags();
		db.removeInfoTags(index, tags);
	}

	cql::Match::setTags(loaded ? &tags : 0);

	// ":comment" und ":hasspecialmarker invalidmove" (seit 26.12.15) brauchen
	// die Partiedaten; bis dahin wies die Bruecke jede Kommentarsuche ab
	mstl::vector<mstl::string> comments;

	if (sections & (cql::Match::Section_Comments | cql::Match::Section_Invalid))
	{
		if (!loaded)
		{
			if (db.loadGame(index, game) != load::Ok)
				return false;
			loaded = true;
		}

		if (sections & cql::Match::Section_Comments)
			game.collectComments(comments);
		if (sections & cql::Match::Section_Invalid)
			cql::Match::setInvalidMoves(game.containsInvalidMoves() ? 1 : 0);
	}

	cql::Match::setComments((sections & cql::Match::Section_Comments) ? &comments : 0);

	cql::Match::setAdded(db.isAdded(index));

	// setzt auch den Zustand der Stellungslisten zurueck
	bool matches = match.match(info, variant, index);
	cql::Match::setAdded(false);
	cql::Match::setTags(0);
	cql::Match::setComments(0);
	cql::Match::setInvalidMoves(-1);

	if (!matches)
		return false;

	if (!(sections & (cql::Match::Section_Positions | cql::Match::Section_Moves)))
		return true;

	if (reader && !loaded && !binding)
	{
		// -1 nur, wenn die Partie nicht zu lesen war -- dann ist noch keine
		// Stellung ausgewertet und der volle Pfad faengt sauber an
		int result = matchMainlineCql(match, info, variant, *reader, index);

		if (result >= 0)
			return result;
	}

	if (!loaded && db.loadGame(index, game) != load::Ok)
		return false;

	game.moveToMainlineStart();

	if (binding)
		marks.init(game.currentBoard());

	// "end-N" (seit 26.12.12) zaehlt von der Endstellung der Hauptlinie
	if (sections & cql::Match::Section_GameEnd)
		cql::Match::setEndPly(game.currentBoard().plyNumber() + game.countHalfMoves());

	if (sections & cql::Match::Section_Variations)
	{
		VariationWalk w = { match, info, variant, binding, false, false };

		walkLine(w, game.startNode(), game.startBoard(), marks, cql::flags::IsInitialPosition, false);
		return w.found && !match.excluded();
	}

	// Jede Stellung der Hauptlinie wird einmal ausgewertet, Brett- und
	// Zugbedingungen zusammen; Zugbedingungen gelten dem naechsten Zug (wie in
	// der Hilfe). Bis 26.12.12-b10 galten sie dem Zug, der zur Stellung
	// fuehrte, und wurden in einer eigenen Phase geprueft.
	unsigned flags = cql::flags::IsInitialPosition;
	bool found = false;

	// Folgen sehen voraus (seit 26.12.15): die Stellungen der Hauptlinie
	// werden vorab angelegt, ausgewertet wird dann wie unten je Stellung
	if (sections & cql::Match::Section_Sequence)
	{
		cql::board::GameLine::Entries entries;

		for (;;)
		{
			bool atEnd = game.atLineEnd();

			entries.push_back(cql::board::SequenceEntry());
			cql::board::SequenceEntry& e = entries.back();

			e.board = game.currentBoard();
			e.flags = flags | (atEnd ? unsigned(cql::flags::IsFinalPosition) : 0u);
			e.hasMove = !atEnd;

			if (!atEnd)
				e.move = game.nextMove();

			if (binding)
			{
				e.hasMarks = true;
				::memcpy(e.marks, marks.sq, sizeof(e.marks));
			}

			if (atEnd)
				break;

			if (binding)
				marks.apply(e.move);

			game.forward();
			flags = 0;
		}

		return matchGameLine(match, info, variant, entries, binding);
	}

	for (;;)
	{
		bool atEnd = game.atLineEnd();
		Move next;

		if (atEnd)
			flags |= cql::flags::IsFinalPosition;
		else
			next = game.nextMove();

		cql::Match::setNextMove(atEnd ? 0 : &next);
		if (binding)
			cql::Designator::setTagState(marks.sq, &game.currentBoard(), binding);
		bool hit = match.match(info, game.currentBoard(), variant, flags);
		cql::Match::setNextMove(0);

		// ":exclude" (seit 26.12.15) kann eine Partie noch nach dem Treffer
		// ausschliessen: dann bis zum Ende oder zum Ausschluss weiter
		if (hit)
		{
			if (!match.hasExclude())
				return true;
			found = true;
		}

		// ":cut": die Suche in dieser Partie endet (bis 26.12.12 nur nach der
		// Ausgangsstellung abgefragt)
		if (atEnd || !match.proceed())
			return found && !match.excluded();

		if (binding)
			marks.apply(next);

		game.forward();
		flags = 0;
	}

	return false;
}


// Ohne Tags ein Lauf; mit ":forany" einer je Bindung der Tags an Marken,
// deren Figur irgendwann eine der Arten des Designators hat (Felder
// unbeachtet), zwei Tags nie an dieselbe Marke (Hilfe "Tagging").
static bool
matchGameCql(	cql::Match& match,
					Database& db,
					unsigned index,
					variant::Type variant,
					MainlineReader* reader)
{
	Game game;

	if (match.countTags() == 0)
		return matchGameCql(match, db, index, variant, game, false, 0, reader);

	if (db.loadGame(index, game) != load::Ok)
		return false;

	mstl::vector<unsigned> seen;
	Marks marks;

	game.moveToMainlineStart();
	marks.init(game.currentBoard());
	noteTypes(game.currentBoard(), marks, seen);

	while (!game.atLineEnd())
	{
		marks.apply(game.nextMove());
		game.forward();
		noteTypes(game.currentBoard(), marks, seen);
	}

	mstl::vector<int> cand[2];

	for (unsigned t = 0; t < match.countTags(); ++t)
	{
		unsigned mask = match.tagDesignator(t).typeMask();

		for (unsigned m = 0; m < seen.size(); ++m)
		{
			if (seen[m] & mask)
				cand[t].push_back(m);
		}
	}

	bool found = false;
	int binding[2] = { -1, -1 };

	for (unsigned i = 0; i < cand[0].size() && !found; ++i)
	{
		binding[0] = cand[0][i];

		if (match.countTags() == 1)
		{
			found = matchGameCql(match, db, index, variant, game, true, binding);
			continue;
		}

		for (unsigned k = 0; k < cand[1].size() && !found; ++k)
		{
			if (cand[1][k] == binding[0])
				continue;

			binding[1] = cand[1][k];
			found = matchGameCql(match, db, index, variant, game, true, binding);
		}
	}

	cql::Designator::setTagState(0, 0, 0);
	return found;
}


unsigned
View::searchGames(cql::Match& match)
{
	M_REQUIRE(isUsed(table::Games));
	Database&		db			= *m_cursor.m_db;
	Filter&			filter	= m_filter[table::Games];
	variant::Type	variant	= db.variant();

	// Die Ansicht kann hinter der Datenbank zurueckliegen (Import ohne
	// Aktualisieren der Ansichten); der Filter wird ohnehin ersetzt.
	if (filter.size() != db.countGames())
		filter.resize(db.countGames(), Filter::LeaveEmpty);

	filter.reset();

	mstl::auto_ptr<MainlineReader> reader;

	if (fitsMainlineReader(match, db))
		reader.reset(new MainlineReader(db));

	for (unsigned i = 0, n = db.countGames(); i < n; ++i)
	{
		if (matchGameCql(match, db, i, variant, reader.get()))
			filter.add(i);
	}

	m_selector[table::Games].update(filter);
	return filter.count();
}


void
View::filterOnGames(table::Type type)
{
	M_REQUIRE(isUsed(type));

	switch (type)
	{
		case table::Players:
		{
			mstl::bitset f(m_cursor.m_db->namebase(Namebase::Player).nextId());
			{
				Filter& filter = m_filter[table::Games];

				for (int i = filter.next(); i != Filter::Invalid; i = filter.next(i))
				{
					f.set(m_cursor.m_db->gameInfo(i).playerEntry(color::White)->id());
					f.set(m_cursor.m_db->gameInfo(i).playerEntry(color::Black)->id());
				}
			}
			{
				Filter& filter = m_filter[table::Players];

				filter.reset();

				for (unsigned i = 0; i < m_cursor.m_db->countPlayers(); ++i)
				{
					if (f.test(m_cursor.m_db->player(i).id()))
						filter.add(i);
				}
			}
			break;
		}

		case table::Events:
		{
			mstl::bitset f(m_cursor.m_db->namebase(Namebase::Event).nextId());
			{
				Filter& filter = m_filter[table::Games];

				for (int i = filter.next(); i != Filter::Invalid; i = filter.next(i))
					f.set(m_cursor.m_db->gameInfo(i).eventEntry()->id());
			}
			{
				Filter& filter = m_filter[table::Events];

				filter.reset();

				for (unsigned i = 0; i < m_cursor.m_db->countEvents(); ++i)
				{
					if (f.test(m_cursor.m_db->event(i).id()))
						filter.add(i);
				}
			}
			break;
		}

		case table::Sites:
		{
			mstl::bitset f(m_cursor.m_db->namebase(Namebase::Site).nextId());
			{
				Filter& filter = m_filter[table::Games];

				for (int i = filter.next(); i != Filter::Invalid; i = filter.next(i))
					f.set(m_cursor.m_db->gameInfo(i).eventEntry()->site()->id());
			}
			{
				Filter& filter = m_filter[table::Sites];

				filter.reset();

				for (unsigned i = 0; i < m_cursor.m_db->countSites(); ++i)
				{
					if (f.test(m_cursor.m_db->site(i).id()))
						filter.add(i);
				}
			}
			break;
		}

		case table::Games:
			return;

		case table::Annotators:
		{
			mstl::bitset f(m_cursor.m_db->namebase(Namebase::Annotator).nextId());
			{
				Filter& filter = m_filter[table::Games];

				for (int i = filter.next(); i != Filter::Invalid; i = filter.next(i))
				{
					M_REQUIRE(m_cursor.m_db->gameInfo(i).annotatorEntry());
					f.set(m_cursor.m_db->gameInfo(i).annotatorEntry()->id());
				}
			}
			{
				Filter& filter = m_filter[table::Annotators];

				filter.reset();

				for (unsigned i = 0; i < m_cursor.m_db->countAnnotators(); ++i)
				{
					if (f.test(m_cursor.m_db->annotator(i).id()))
						filter.add(i);
				}
			}
			break;
		}

		case table::Positions:
		{
			Filter& filter	= m_filter[table::Positions];
			Filter& games	= m_filter[table::Games];

			filter.reset();

			for (int i = games.next(); i != Filter::Invalid; i = games.next(i))
				filter.add(m_cursor.m_db->gameInfo(i).idn());

			break;
		}
	}
}


void
View::setGameFilter(Filter const& filter)
{
	M_REQUIRE(isUsed(table::Games));
	M_REQUIRE(filter.size() == m_cursor.m_db->countGames());

	m_filter[table::Games] = filter;
	m_selector[table::Games].update(m_filter[table::Games]);
}


TournamentTable*
View::makeTournamentTable() const
{
	M_REQUIRE(isUsed(table::Games));
	return m_cursor.m_db->makeTournamentTable(m_filter[table::Games]);
}


unsigned
View::stripMoveInformation(unsigned types, util::Progress& progress)
{
	M_REQUIRE(isUsed(table::Games));
	return m_cursor.m_db->stripMoveInformation(m_filter[table::Games], types, progress);
}


unsigned
View::stripTags(TagMap const& tags, util::Progress& progress)
{
	M_REQUIRE(isUsed(table::Games));
	return m_cursor.m_db->stripTags(m_filter[table::Games], tags, progress);
}


void
View::findTags(TagMap& tags, util::Progress& progress) const
{
	M_REQUIRE(isUsed(table::Games));
	m_cursor.m_db->findTags(m_filter[table::Games], tags, progress);
}


View::Result
View::dumpGame(unsigned index, mstl::string const& fen, mstl::string& result) const
{
	M_REQUIRE(isUsed(table::Games));

	Game game;

	load::State state = m_cursor.m_db->loadGame(this->index(table::Games, index), game);

	if (state != load::Ok)
		return Result(state, 0);

	if (!fen.empty())
		game.goToPosition(fen);

	// NOTE: we like to use flag UseZeroWidthSpace, but Tk cannot handle this character.
	return Result(state, game.dumpMoves(result, Game::SuppressSpace | Game::WhiteNumbers));
}


View::Result
View::dumpGame(unsigned index,
					unsigned split,
					mstl::string const& fen,
					StringList& result,
					StringList& positions) const
{
	M_REQUIRE(isUsed(table::Games));

	typedef mstl::vector<unsigned> LengthList;

	Game game;
	mstl::string encoding;

	load::State state = m_cursor.m_db->loadGame(this->index(table::Games, index), game);

	if (state != load::Ok)
		return Result(state, 0);

	if (!fen.empty())
		game.goToPosition(fen);

	unsigned		moves = game.countHalfMoves();
	unsigned		count	= 0;
	LengthList	lengths;

	if (moves == 0)
	{
		lengths.push_back(0);
		result.resize(1);
	}
	else if (!fen.empty() || game.startBoard().isStandardPosition(game.variant()))
	{
		unsigned	size	= mstl::min(moves, split);
		double	delta	= double(moves)/double(size);

		result.resize(size);
		lengths.resize(size);

		for (unsigned i = 0; i < size; ++i)
		{
			// NOTE: we like to use flag UseZeroWidthSpace, but Tk cannot handle this character.
			count += (lengths[i] = game.dumpMoves(
												result[i],
												unsigned((i + 1)*delta + 0.5) - count,
												Game::SuppressSpace | Game::WhiteNumbers));
		}
	}
	else
	{
		unsigned	size	= mstl::min(moves + 1, split);
		double	delta	= double(moves)/double(mstl::min(moves, split - 1));

		result.resize(size);
		lengths.resize(size);

		lengths[0] = 0;

		for (unsigned i = 1; i < size; ++i)
		{
			count += (lengths[i] = game.dumpMoves(
												result[i],
												unsigned(i*delta + 0.5) - count,
												Game::SuppressSpace | Game::WhiteNumbers));
		}
	}

	if (fen.empty())
		game.moveToMainlineStart();
	else
		game.goToPosition(fen);

	for (unsigned i = 0; i < lengths.size(); ++i)
	{
		game.forward(lengths[i]);
		positions.push_back();
		game.currentBoard().toFen(positions.back(), game.variant());
	}

	return Result(state, count);
}


unsigned
View::copyGames(	Cursor& destination,
						TagBits const& allowedTags,
						bool allowExtraTags,
						unsigned* illegalRejected,
						Log& log,
						util::Progress& progress)
{
	M_REQUIRE(isUsed(table::Games));

	progress.message("copy-game");

	WriteGuard guard(m_app, destination.database());

	unsigned count = m_cursor.m_db->copyGames(destination.base(),
															m_filter[table::Games],
															m_selector[table::Games],
															allowedTags,
															allowExtraTags,
															illegalRejected,
															log,
															progress);

	guard.release();
	m_app.startUpdateTree(destination);
	return count;
}


unsigned
View::exportGames(Database& destination,
						unsigned* illegalRejected,
						Log& log,
						util::Progress& progress) const
{
	M_REQUIRE(isUsed(table::Games));

	return m_cursor.m_db->exportGames(	destination,
													m_filter[table::Games],
													m_selector[table::Games],
													illegalRejected,
													log,
													progress);
}


unsigned
View::exportGames(Consumer& destination,
						db::variant::Type variant,
						unsigned* illegalRejected,
						Log& log,
						util::Progress& progress) const
{
	M_REQUIRE(isUsed(table::Games));

	destination.setupVariant(variant);

	return m_cursor.m_db->exportGames(	destination,
													m_filter[table::Games],
													m_selector[table::Games],
													illegalRejected,
													log,
													progress);
}


unsigned
View::exportGames(mstl::string const& filename,
						mstl::string const& encoding,
						mstl::string const& description,
						uint32_t creationTime,
						type::ID type,
						unsigned flags,
						TagBits const& allowedTags,
						bool allowExtraTags,
						Languages const* languages,
						unsigned significantLanguages,
						unsigned* illegalRejected,
						Log& log,
						util::Progress& progress,
						FileMode fmode) const
{
	M_REQUIRE(isUsed(table::Games));
	M_REQUIRE(!application().contains(filename));

	if (m_cursor.m_db->size() == 0)
		return 0;

	mstl::string	ext		= util::misc::file::suffix(filename);
	format::Type	format	= format::fromString(ext);
	unsigned			count		= 0;

	if (format == format::Scidb)
	{
		Database destination(filename,
									sys::utf8::Codec::utf8(),
									storage::OnDisk,
									m_cursor.m_db->variant(),
									type);
		destination.setupDescription(description, creationTime);
		progress.message("write-game");

		WriteGuard guard(m_app, destination);

		if (	m_cursor.m_db->format() == format::Scidb
			&& !languages
			&& fmode != Upgrade
			&& allowExtraTags
			&& (allowedTags | sci::Encoder::infoTags()).any())
		{
			count = m_cursor.m_db->copyGames(destination,
														m_filter[table::Games],
														m_selector[table::Games],
														allowedTags,
														allowExtraTags,
														illegalRejected,
														log,
														progress);
		}
		else
		{
			sci::Consumer::Codecs codecs(&dynamic_cast<sci::Codec&>(destination.codec()));
			sci::Consumer consumer(	m_cursor.m_db->format(),
											codecs,
											allowedTags,
											allowExtraTags,
											languages,
											significantLanguages);
			count = exportGames(consumer, m_cursor.m_db->variant(), illegalRejected, log, progress);
		}

		progress.message("write-index");
		destination.save(progress);
		destination.close();
	}
	else if (format::isScidFormat(format))
	{
		// NOTE: we cannot use storage class Temporary because si3/si4 is using
		// a shadow namebase (index file must be written after namebase is written).
		Database destination(filename,
									sys::utf8::Codec::utf8(),
									storage::OnDisk,
									m_cursor.m_db->variant(),
									type);
		destination.setupDescription(description, creationTime);

		WriteGuard guard(m_app, destination);

		if (m_cursor.m_db->variant() == variant::Normal || m_cursor.m_db->variant() == variant::ThreeCheck)
		{
//			We do not use speed up because the scid bases created with the Scid application
//			may contain some broken data. The exporting will fix the data.
//			if (	m_cursor.m_db->format() == format::Scid
//				&& !languages
//				&& (format == format::Scid4||dynamic_cast<si3::Codec&>(m_cursor.m_db->codec()).isFormat3()))
//			{
//				count = exportGames(destination, illegalRejected, log, progress, "write-game");
//			}
//			else
			{
				si3::Consumer consumer(	format,
												dynamic_cast<si3::Codec&>(destination.codec()),
												encoding,
												allowedTags,
												allowExtraTags,
												languages,
												significantLanguages);
				progress.message("write-game");
				count = exportGames(consumer, variant::Normal, illegalRejected, log, progress);
			}
		}

		progress.message("write-index");
		destination.save(progress);
		destination.close();
	}
	else if (format::isPGNArchive(format))
	{
		util::ZStream::Type type;

		if (format::isGZIPFile(ext))
			type = util::ZStream::GZip;
		else if (format::isZIPFile(ext))
			type = util::ZStream::Zip;
		else
			type = util::ZStream::Text;

		if (flags & (PgnWriter::Flag_Use_Scidb_Import_Format | PgnWriter::Flag_Use_ChessBase_Format))
			flags |= PgnWriter::Flag_Use_UTF8;

		mstl::ios_base::openmode mode = mstl::ios_base::out;
		mstl::string internalName(sys::file::internalName(filename));

		if (fmode == Append)
		{
			mode |= mstl::ios_base::app;

			if (type != util::ZStream::Zip)
			{
				flags |= PgnWriter::Flag_Append_Games;

				if (util::ZStream::testByteOrderMark(internalName))
					flags |= PgnWriter::Flag_Use_UTF8;
				else
					flags &= ~PgnWriter::Flag_Use_UTF8;
			}
		}
		else
		{
			mode |= mstl::ios_base::trunc;
		}

		mstl::string useEncoding;

		if (flags & PgnWriter::Flag_Use_UTF8)
			useEncoding = sys::utf8::Codec::utf8();
		else if (encoding == sys::utf8::Codec::utf8())
			useEncoding = sys::utf8::Codec::latin1();
		else
			useEncoding = encoding;

		PgnWriter::LineEnding lineEnding = PgnWriter::Unix;

		if (util::ZStream::isWindowsLineEnding(internalName))
			lineEnding = PgnWriter::Windows;

		util::ZStream strm(internalName, type, mode);
		strm.exceptions(mstl::ios_base::badbit | mstl::ios_base::failbit);

		try
		{
			// Die Sprachauswahl gilt auch hier, nicht nur fuer SCI/SI3/SI4.
			PgnWriter writer(	format::Pgn,
									strm,
									useEncoding,
									lineEnding,
									flags,
									languages,
									significantLanguages);
			progress.message("write-game");
			WriteGuard guard(m_app, filename);
			count = exportGames(writer, m_cursor.m_db->variant(), illegalRejected, log, progress);
		}
		catch (mstl::ios_base::failure const& exc)
		{
			static uint32_t const MaxFileSize = (uint32_t(2) << 31) - 1;
			IOException::ErrorType error = IOException::Write_Failed;
			if (unsigned(sys::file::size(filename)) == MaxFileSize)
				error = IOException::Max_File_Size_Exceeded;
			M_THROW(IOException(IOException::PgnFile, error, "write failed"));
		}
	}
	else
	{
		M_RAISE("unsupported extension: %s", ext.c_str());
	}

	return count;
}


int
View::nextIndex(db::table::Type type, unsigned index) const
{
	M_REQUIRE(isUsed(type));

	if (index >= m_filter[type].size())
		return -1;

	int i = lookupGameIndex(index);

	if (i == -1 || i + 1 == int(m_filter[type].count()))
		return -1;

	return m_selector[type].lookup(i + 1);
}


int
View::prevIndex(db::table::Type type, unsigned index) const
{
	M_REQUIRE(isUsed(type));

	if (index >= m_filter[type].size())
		return -1;

	int i = lookupGameIndex(index);

	if (i <= 0)
		return -1;

	return m_selector[type].lookup(i - 1);
}


int
View::firstIndex(db::table::Type type) const
{
	M_REQUIRE(isUsed(type));

	if (m_filter[type].isEmpty())
		return -1;

	return m_selector[type].lookup(0);
}


int
View::lastIndex(db::table::Type type) const
{
	M_REQUIRE(isUsed(type));

	unsigned count = m_filter[type].count();

	if (count == 0)
		return -1;

	return m_selector[type].lookup(count - 1);
}


int
View::randomGameIndex() const
{
	M_REQUIRE(isUsed(table::Games));

	unsigned count = m_filter[table::Games].count();

	if (count == 0)
		return -1;

	if (count == 1)
		return 0;

	unsigned index;

	if (count > MaxRandom)
	{
		index = m_app.rand32(count);
	}
	else
	{
		if (m_used.size() != count)
			m_used.resize(count, true);

		unsigned free = m_used.count();

		if (free == 0)
		{
			m_used.set();
			index = m_app.rand32(count);
		}
		else
		{
			index = m_used.index(m_app.rand32(free));
		}

		m_used.reset(index);
	}

	return m_filter[table::Games].toIndex(index);
}


void
View::add(db::table::Type type, unsigned index)
{
	M_REQUIRE(isUsed(type));
	M_REQUIRE(index < total(type));

	m_filter[type].add(index);
	m_selector[type].update(m_filter[type]);
}

// vi:set ts=3 sw=3:
