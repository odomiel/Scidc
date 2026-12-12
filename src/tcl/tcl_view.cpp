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
// Copyright: (C) 2009-2013 Gregor Cramer
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#include "tcl_view.h"

#include "tcl_progress.h"
#include "tcl_application.h"
#include "tcl_pgn_reader.h"
#include "tcl_game.h"
#include "tcl_exception.h"
#include "tcl_log.h"
#include "tcl_obj.h"
#include "tcl_base.h"

#include "app_application.h"
#include "app_cursor.h"
#include "app_view.h"

#include "db_query.h"
#include "db_search.h"
#include "db_database.h"
#include "db_game.h"
#include "db_line.h"

#include "cql/cql_match.h"
#include "cql/cql_common.h"

#include "u_match.h"


#include "sys_utf8_codec.h"
#include "sys_file.h"
#include "sys_compat_tcl9.h"

#include "m_ofstream.h"
#include "m_sstream.h"
#include "m_vector.h"
#include "m_algorithm.h"
#include "m_tuple.h"
#include "m_map.h"
#include "m_ref_counted_ptr.h"
#include "m_assert.h"

#include <tcl.h>
#include <cctype>

using namespace db;
using namespace app;
using namespace tcl;
using namespace tcl::app;

static char const* CmdClose			= "::scidc::view::close";
static char const* CmdCopy				= "::scidc::view::copy";
static char const* CmdCount			= "::scidc::view::count";
static char const* CmdEnumTags		= "::scidc::view::enumTags";
static char const* CmdExport			= "::scidc::view::export";
static char const* CmdFind				= "::scidc::view::find";
static char const* CmdMap				= "::scidc::view::map";
static char const* CmdNew				= "::scidc::view::new";
static char const* CmdOpen				= "::scidc::view::open?";
static char const* CmdSearch			= "::scidc::view::search";
static char const* CmdCql				= "::scidc::view::cql";
static char const* CmdStrip			= "::scidc::view::strip";
static char const* CmdSubscribe		= "::scidc::view::subscribe";
static char const* CmdUnsubscribe	= "::scidc::view::unsubscribe";


namespace {

struct MySubscriber : public Cursor::Subscriber
{
	typedef mstl::tuple<Obj,Obj,Obj,variant::Type> Tuple;

	void addProc(Tcl_Obj* base, variant::Type variant, Tcl_Obj* proc, Tcl_Obj* arg)
	{
		M_ASSERT(base);
		M_ASSERT(proc);

		m_list.push_back(Tuple(proc, arg, base, variant));
		m_list.back().get<0>().ref();
		m_list.back().get<1>().ref();
		m_list.back().get<2>().ref();
	}

	void removeProc(Tcl_Obj* base, variant::Type variant, Tcl_Obj* proc, Tcl_Obj* arg)
	{
		List::iterator i = mstl::find(m_list.begin(), m_list.end(), Tuple(proc, arg, base, variant));

		if (i == m_list.end())
		{
			fprintf(stderr, "Warning: view::unsubscribe failed\n");
		}
		else
		{
			i->get<0>().deref();
			i->get<1>().deref();
			i->get<2>().deref();
			m_list.erase(i);
		}
	}

	void close(mstl::string const& name, variant::Type variant, unsigned view) override
	{
		Tcl_Obj* u = tcl::game::objFromVariant(variant);
		Tcl_Obj* v = Tcl_NewIntObj(view);

		Tcl_IncrRefCount(v);

		for (unsigned i = 0; i < m_list.size(); ++i)
		{
			Tuple const& data = m_list[i];

			if (name == Tcl_GetString(data.get<2>()) && variant == data.get<3>())
			{
				if (data.get<1>())
					invoke(__func__, data.get<0>()(), data.get<1>()(), data.get<2>()(), u, v, nullptr);
				else
					invoke(__func__, data.get<0>()(), data.get<2>()(), u, v, nullptr);
			}
		}

		Tcl_DecrRefCount(v);
	}

	typedef mstl::vector<Tuple> List;

	List m_list;
};


typedef mstl::ref_counted_ptr<MySubscriber> SubscriberP;
typedef mstl::map<mstl::string, SubscriberP> SubscriberMap;
typedef mstl::ref_counted_ptr<Search> SearchP;

static SubscriberMap subscriberMap;

} // namespace


static SearchP
buildSearch(Database const& db, Tcl_Interp* ti, Tcl_Obj* query)
{
	Tcl_Size objc;
	Tcl_Obj** objv;

	Tcl_ListObjGetElements(ti, query, &objc, &objv);

	if (objc < 2)
	{
		error(CmdSearch, 0, 0, "invalid query");
		return SearchP();
	}

	static char const* subcommands[] =
	{
		"OR", "AND", "NOT", "REMOVE", "RESET", "NULL",
		"player", "event", "site", "gameevent", "annotator", "position",
		"board", nullptr
	};
	static char const* args[] =
	{
		"<query>+", "<query>+", "<query>+", "<string>", "<string>", "<string>", "<string>", "<string>", "<string>", "<int>", "current",
		nullptr
	};
	enum
	{
		Or, And, Not, Remove, Reset, Null, Player, Event, Site, GameEvent, Annotator, Position, Board
	};

	SearchP search;

	int index = tcl::uniqueMatchObj(objv[0], subcommands);

	switch (index)
	{
		case Or:
		case And:
		case Remove:
		case Reset:
		case Null:
			// Linked searches are not implemented (see Query/SearchOp* in
			// db_search.h). The interface never sends these heads -- only
			// player, event, gameevent, site and annotator, as measured
			// 26.12.08 --, but up to 26.12.08-b1 the command failed here
			// without any message.
			error(CmdSearch, subcommands[index], 0, "not implemented");
			return search;

		case Not:
		{
			if (objc != 2)
			{
				error(CmdSearch, "NOT", 0, "invalid query");
				return search;
			}
			// An invalid inner query used to reach SearchOpNot as a null
			// pointer (precondition violation, a crash with -DNREQ).
			SearchP inner = buildSearch(db, ti, objv[1]);
			if (!inner)
				return search;
			search = new SearchOpNot(inner);
			break;
		}

		case Player:
			if (objc != 2)
			{
				error(CmdSearch, "player", 0, "invalid query");
				return search;
			}
			search = new SearchPlayer(&db.player(unsignedFromObj(2, objv, 1)));
			break;

		case Event:
			if (objc != 2)
			{
				error(CmdSearch, "event", 0, "invalid query");
				return search;
			}
			search = new SearchEvent(&db.event(unsignedFromObj(2, objv, 1)));
			break;

		case GameEvent:
		{
			if (objc != 2)
			{
				error(CmdSearch, "gameevent", 0, "invalid query");
				return search;
			}
			GameInfo const& info = db.gameInfo(unsignedFromObj(2, objv, 1));
			search = new SearchGameEvent(info.eventEntry(), info.date());
			break;
		}

		case Site:
			if (objc != 2)
			{
				error(CmdSearch, "event", 0, "invalid query");
				return search;
			}
			search = new SearchSite(&db.site(unsignedFromObj(2, objv, 1)));
			break;

		case Annotator:
			if (objc != 2)
			{
				error(CmdSearch, "annotator", 0, "invalid query");
				return search;
			}
			search = new SearchAnnotator(Tcl_GetString(objv[1]));
			break;

		case Position:
		{
			if (objc != 2)
			{
				error(CmdSearch, "position", 0, "invalid query");
				return search;
			}
			int idn;
			if (Tcl_GetIntFromObj(ti, objv[1], &idn) != TCL_OK || idn < 0)
			{
				error(CmdSearch, "position", 0, "invalid query, positive IDN expected");
				return search;
			}
			search = new SearchPosition(idn);
			break;
		}

		case Board:
		{
			// board current: die Stellung der aktuellen Partie auf dem Brett,
			// gesucht in der Hauptvariante (siehe SearchBoard)
			if (objc != 2 || ::strcmp(Tcl_GetString(objv[1]), "current") != 0)
			{
				error(CmdSearch, "board", 0, "invalid query, 'current' expected");
				return search;
			}
			if (!scidb->haveCurrentGame())
			{
				error(CmdSearch, "board", 0, "no current game");
				return search;
			}
			Game& game = scidb->game();
			uint16_t buf[opening::Max_Line_Length];
			Line line(buf);
			uint16_t hpSig = game.currentLine(line);
			search = new SearchBoard(	const_cast<Database&>(db),
												game.currentBoard(),
												game.idn() != 0,
												hpSig);
			break;
		}

		default:
			usage(CmdSearch, Tcl_GetString(objv[0]), nullptr, subcommands, args);
			return search;
	}

	return search;
}


bool
tcl::view::buildTagSet(Tcl_Interp* ti, char const* cmd, Tcl_Obj* allowedTags, ::db::tag::TagSet& tagBits)
{
	Tcl_Obj**	tags;
	Tcl_Size			tagCount;
	bool			extraTags	= false;

	if (Tcl_ListObjGetElements(ti, allowedTags, &tagCount, &tags) != TCL_OK)
		error(cmd, 0, 0, "invalid tag list");

	if (tagCount == 0)
	{
		tagBits.set();
		extraTags = true;
	}
	else
	{
		for (Tcl_Size i = 0; i < tagCount; ++i)
		{
			if (*Tcl_GetString(tags[i]))
			{
				tag::ID tag = tag::fromName(Tcl_GetString(tags[i]));

				if (tag == tag::ExtraTag)
					extraTags = true;
				else
					tagBits.set(tag);
			}
		}
	}

	return extraTags;
}


int
tcl::view::makeLangList(Tcl_Interp* ti,
								char const* cmd,
								Tcl_Obj* languageList,
								mstl::vector<mstl::string>& langs)
{
	mstl::vector<mstl::string> languages;

	int			significant;
	Tcl_Obj**	objv;
	Tcl_Size			objc;

	if (Tcl_ListObjGetElements(ti, languageList, &objc, &objv) != TCL_OK)
		error(cmd, 0, 0, "invalid language list");

	for (Tcl_Size i = 0; i < objc; ++i)
	{
		Tcl_Obj** objs;
		Tcl_Size n;

		if (Tcl_ListObjGetElements(ti, objv[i], &n, &objs) != TCL_OK || n != 2)
		{
			error(cmd, 0, 0, "invalid language list");
			return -1;
		}

		char const* lang = Tcl_GetString(objs[0]);

		if (*lang == '*')
			return 0;

		if (boolFromObj(n, objs, 1))
			langs.push_back(lang);
		else
			languages.push_back(lang);
	}

	significant = langs.size();
	langs += languages;

	return significant;
}


static int
cmdNew(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	char const*		base		= stringFromObj(objc, objv, 1);
	variant::Type	variant	= variant::Undetermined;
	unsigned			n			= 2;

	if (objc > 8)
		variant = tcl::game::variantFromObj(objv[n++]);

	::app::View::UpdateModeList updateMode;

	for (unsigned i = 0; i < U_NUMBER_OF(updateMode); ++i)
	{
		char const* arg = stringFromObj(objc, objv, i + n);

		if (::strcmp(arg, "master") == 0)
			updateMode[i] = View::AddNewGames;
		else if (::strcmp(arg, "slave") == 0)
			updateMode[i] = View::LeaveEmpty;
		else if (::strcmp(arg, "unused") == 0)
			updateMode[i] = View::NotNeeded;
		else
			error(CmdNew, 0, 0, "unknown resize mode '%s'", arg);
	}

	setResult(scidb->cursor(base, variant).newView(updateMode));
	return TCL_OK;
}


static int
cmdClose(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	if (objc != 3 && objc != 4)
	{
		Tcl_WrongNumArgs(ti, 1, objv, "<database> ?<variant>? <view>");
		return TCL_ERROR;
	}

	int view = intFromObj(objc, objv, objc > 3 ? 3 : 2);
	variant::Type variant = objc > 3 ? tcl::game::variantFromObj(objv[2]) : variant::Undetermined;

	scidb->cursor(Tcl_GetString(objv[1]), variant).closeView(view);
	return TCL_OK;
}


static int
cmdOpen(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	static char const* subcommands[] = { "games", "players", "annotators", "events", "sites", 0 };
	static char const* args[] = { "<database> <variant> <view>" };
	enum { Cmd_Games, Cmd_Players, Cmd_Annotators, Cmd_Events, Cmd_Sites };

	if (objc != 5)
		return usage(CmdCount, nullptr, nullptr, subcommands, args);

	char const*		database	= stringFromObj(objc, objv, 2);
	variant::Type	variant	= tcl::game::variantFromObj(objc, objv, 3);

	int index	= tcl::uniqueMatchObj(objv[1], subcommands);
	int view		= intFromObj(objc, objv, 4);

	switch (index)
	{
		case Cmd_Games:
			setResult(Scidb->cursor(database, variant).isViewOpen(view));
			return TCL_OK;

		case Cmd_Players:
			setResult(Scidb->cursor(database, variant).isViewOpen(view));
			return TCL_OK;

		case Cmd_Annotators:
			setResult(Scidb->cursor(database, variant).isViewOpen(view));
			return TCL_OK;

		case Cmd_Events:
			setResult(Scidb->cursor(database, variant).isViewOpen(view));
			return TCL_OK;

		case Cmd_Sites:
			setResult(Scidb->cursor(database, variant).isViewOpen(view));
			return TCL_OK;
	}

	return usage(CmdCount, nullptr, nullptr, subcommands, args);
}


static int
cmdCount(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	static char const* subcommands[] =
	{
		"games", "players", "annotators", "positions", "events", "sites", nullptr
	};
	static char const* args[] = { "<database> <variant> <view>" };
	enum { Cmd_Games, Cmd_Players, Cmd_Annotators, Cmd_Positions, Cmd_Events, Cmd_Sites };

	if (objc < 5)
		return usage(CmdCount, nullptr, nullptr, subcommands, args);

	char const* database = stringFromObj(objc, objv, 2);
	variant::Type variant = tcl::game::variantFromObj(objc, objv, 3);

	int index	= tcl::uniqueMatchObj(objv[1], subcommands);
	int view		= intFromObj(objc, objv, 4);

	table::Type type;

	switch (index)
	{
		case Cmd_Games:		type = table::Games; break;
		case Cmd_Players:		type = table::Players; break;
		case Cmd_Annotators:	type = table::Annotators; break;
		case Cmd_Positions:	type = table::Positions; break;
		case Cmd_Events:		type = table::Events; break;
		case Cmd_Sites:		type = table::Sites; break;
		default:					return usage(CmdCount, nullptr, nullptr, subcommands, args);
	}

	setResult(Scidb->cursor(database, variant).view(view).count(type));
	return TCL_OK;
}


static int
cmdFind(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	static char const* subcommands[] = { "player", "event", "site", "annotator", 0 };
	static char const* args[] = { "<database> <variant> <view>" };
	enum { Cmd_Player, Cmd_Event, Cmd_Site, Cmd_Annotator };

	if (objc != 6 && objc != 7)
	{
		Tcl_WrongNumArgs(
			ti,
			1,
			objv,
			"player|event|site|annotator <database> <variant> <view> <string> ?<start-index>?");
		return TCL_ERROR;
	}

	int index = tcl::uniqueMatchObj(objv[1], subcommands);

	char const*		database(stringFromObj(objc, objv, 2));
	variant::Type	variant(tcl::game::variantFromObj(objv[3]));
	int				view(intFromObj(objc, objv, 4));
	util::Pattern 	pattern(stringFromObj(objc, objv, 5));
	int				startIndex(objc == 6 ? 0 : intFromObj(objc, objv, 6) + 1);

	View const& v = Scidb->cursor(database, variant).view(view);

	switch (index)
	{
		case Cmd_Player:
			setResult(v.findPlayer(pattern, startIndex));
			break;

		case Cmd_Event:
			setResult(v.findEvent(pattern, startIndex));
			break;

		case Cmd_Site:
			setResult(v.findSite(pattern, startIndex));
			break;

		case Cmd_Annotator:
			setResult(v.findAnnotator(pattern, startIndex));
			break;

		default:
			return usage(CmdCount, nullptr, nullptr, subcommands, args);
	}

	return TCL_OK;
}


static int
cmdSearch(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	if (objc < 5 || 7 < objc)
	{
		Tcl_WrongNumArgs(
			ti,
			1,
			objv,
			"<database> ?<variant>? <view> <operator> <none|events|sites|players> ?<query>?");
		return TCL_ERROR;
	}

	unsigned n = *Tcl_GetString(objv[2]) == '-' || isdigit(*Tcl_GetString(objv[2])) ? 0 : 1;

	char const*		database	= Tcl_GetString(objv[1]);
	char const*		ops		= Tcl_GetString(objv[3 + n]);
	variant::Type	variant	= n ? tcl::game::variantFromObj(objv[2]) : variant::Undetermined;

	Query::Operator op;

	if (strcmp(ops, "null") == 0)
		op = Query::Null;
	else if (strcmp(ops, "or") == 0)
		op = Query::Or;
	else if (strcmp(ops, "and") == 0)
		op = Query::And;
	else if (strcmp(ops, "not") == 0)
		op = Query::Not;
	else if (strcmp(ops, "reset") == 0)
		op = Query::Reset;
	else if (strcmp(ops, "remove") == 0)
		op = Query::Remove;
	else
		return error(CmdSearch, 0, 0, "invalid operator %s", ops);

	char const* f = Tcl_GetString(objv[4 + n]);
	unsigned filter = Application::None;

	switch (f[0])
	{
		case 'n': break;												// none
		case 'e': filter |= Application::Events; break;		// events
		case 'p': filter |= Application::Players; break;	// players
		case 's': filter |= Application::Sites; break;		// sites

		default:  return error(CmdSearch, 0, 0, "invalid filter argument %s", f);
	}

	int view;

	if (Tcl_GetIntFromObj(ti, objv[2 + n], &view) != TCL_OK)
		return error(CmdSearch, 0, 0, "unsigned integer expected for view");

	// NOTE: we don't like to interrupt tree search!
	Cursor const& cursor = Scidb->cursor(database, variant);

	SearchP search;

	// Die Abfrage ist das letzte, optionale Argument und steht auf objv[5 + n];
	// vorhanden ist sie also genau dann, wenn objc >= 6 + n. Die frühere
	// Bedingung "objc + n >= 6" traf auch ohne Abfrage zu, sobald eine Variante
	// angegeben war (n = 1, objc = 6), und las dann objv[6] hinter dem Ende des
	// Argumentfelds -- mit Speicherzugriffsfehler. Die Prüfung darunter benutzt
	// bereits die richtige Form.
	if (objc >= int(6 + n))
		search = buildSearch(cursor.database(), ti, objv[5 + n]);

	if (!search && objc == int(6 + n))
		return TCL_ERROR;

	scidb->searchGames(	const_cast<Cursor&>(cursor),
								Query(mstl::ref_counted_ptr<Search>(search), op),
								view,
								filter);

	return TCL_OK;
}


// Name einer Fehlerart des CQL-Parsers; die Reihenfolge folgt cql::error::Type.
static char const*
cqlErrorName(cql::error::Type error)
{
	static char const* const Names[] =
	{
		"No_Error",
		"Unexpected_Comma",
		"Missing_Parameter",
		"Invalid_Keyword",
		"Invalid_Relation_Keyword",
		"Range_Expected",
		"Pattern_Expected",
		"Integer_Expected",
		"Invalid_Square_Designator",
		"Invalid_Evaluation_Mode",
		"Positive_Integer_Expected",
		"Double_Quote_Expected",
		"Unterminated_String",
		"Empty_String_Not_Allowed",
		"Invalid_Date",
		"Syntax_Error_In_Date",
		"Empty_Date_Range",
		"Illegal_Date",
		"Illegal_Date_Offset",
		"Invalid_Eco_Code",
		"Invalid_Rating_Type",
		"Invalid_Country_Code",
		"Illegal_Country_Code",
		"Invalid_Event_Mode",
		"Invalid_Event_Type",
		"Invalid_Game_Flag",
		"Invalid_Tag_Name",
		"Invalid_Gender",
		"Invalid_Result",
		"Invalid_Termination",
		"Invalid_Time_Mode",
		"Invalid_Title",
		"Invalid_Variant",
		"Invalid_Fen",
		"Invalid_Promotion_Ranks",
		"Invalid_FICS_Position",
		"Invalid_IDN",
		"Invalid_Range_Argument",
		"Invalid_Evaluation_View",
		"Invalid_Special_Marker",
		"Position_Number_Expected",
		"Integer_Out_Of_Range",
		"Unexpected_Token",
		"Left_Parenthesis_Expected",
		"Right_Parenthesis_Expected",
		"Trailing_Characters",
		"Keyword_Match_Expected",
		"Keyword_Position_Expected",
		"Position_List_Expected",
		"Keyword_Match_Or_Position_Expected",
		"Relation_List_Expected",
		"Position_List_Is_Not_Allowed",
		"Unmatched_Bracket",
		"Empty_Piece_Designator",
		"Invalid_Designator",
		"Any_Fyle_Not_Allowed_In_Range",
		"Any_Rank_Not_Allowed_In_Range",
		"Invalid_Fyle_In_Square_Designator",
		"Invalid_Rank_In_Square_Designator",
		"Missing_Rank_In_Square_Designator",
		"Keyword_Not_Implemented",
		"Invalid_Pawn_Attribute",
		"Invalid_Language_Code",
		"Invalid_Line_Move",
		"Ambiguous_Line_Move",
	};

	return unsigned(error) < U_NUMBER_OF(Names) ? Names[error] : "Unknown_Error";
}


// ::scidc::view::cql <database> ?<variant>? <view> <query>
//
// Wendet eine CQL-Abfrage ("(match ...)") auf die Datenbank an, ersetzt den
// Partienfilter der Ansicht und liefert die Zahl der Treffer. Ein Fehler in
// der Abfrage endet mit "CQL <Fehlerart> at <Stelle>" (Stelle ab 0). Seit
// 26.12.12; vorher war die CQL-Maschine von nirgends erreichbar.
static int
cmdCql(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	if (objc != 4 && objc != 5)
	{
		Tcl_WrongNumArgs(ti, 1, objv, "<database> ?<variant>? <view> <query>");
		return TCL_ERROR;
	}

	unsigned n = objc == 5 ? 1 : 0;

	char const*		database	= Tcl_GetString(objv[1]);
	variant::Type	variant	= n ? tcl::game::variantFromObj(objv[2]) : variant::Undetermined;
	char const*		query		= Tcl_GetString(objv[3 + n]);

	int view;

	if (Tcl_GetIntFromObj(ti, objv[2 + n], &view) != TCL_OK)
		return error(CmdCql, 0, 0, "unsigned integer expected for view");

	cql::Match			match;
	cql::error::Type	err;
	char const*			pos = match.parse(query, err);

	if (err != cql::error::No_Error)
	{
		return error(	CmdCql, 0, 0,
							"CQL %s at %u", cqlErrorName(err), unsigned(pos ? pos - query : 0));
	}

	if (match.sections() & cql::Match::Section_Comments)
		return error(CmdCql, 0, 0, "CQL Keyword_Not_Implemented at 0 (comment search)");

	Cursor const& cursor = Scidb->cursor(database, variant);
	unsigned count = scidb->searchGames(const_cast<Cursor&>(cursor), match, view);

	setResult(count);
	return TCL_OK;
}


static int
cmdCopy(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	if (objc != 10)
	{
		Tcl_WrongNumArgs(
			ti, 1, objv,
			"<source> <view> <destination> <variant> <tag-set> "
			"<progress-cmd> <progress-arg> <log-cmd> <log-arg>");
		return TCL_ERROR;
	}


	View::TagBits	tagBits;
	mstl::string	source(stringFromObj(objc, objv, 1));
	unsigned			viewNo(unsignedFromObj(objc, objv, 2));
	mstl::string	destination(stringFromObj(objc, objv, 3));
	variant::Type	variant(tcl::game::variantFromObj(objc, objv, 4));
	bool				extraTags(tcl::view::buildTagSet(ti, CmdCopy, objv[5], tagBits));
	Tcl_Obj*			progressCmd(objectFromObj(objc, objv, 6));
	Tcl_Obj*			progressArg(objectFromObj(objc, objv, 7));
	Tcl_Obj*			logCmd(objectFromObj(objc, objv, 8));
	Tcl_Obj*			logArg(objectFromObj(objc, objv, 9));
	Progress			progress(progressCmd, progressArg);
	tcl::Log			log(logCmd, logArg);
	View&				view(scidb->cursor(source, variant).view(viewNo));
	unsigned			accepted[variant::NumberOfVariants];
	unsigned			rejected[variant::NumberOfVariants];
	unsigned			n;

	::memset(accepted, 0, sizeof(accepted));
	::memset(rejected, 0, sizeof(rejected));

	Cursor&		dst(scidb->cursor(destination, variant));
	unsigned		variantIndex(variant::toIndex(variant));
	unsigned		illegalRejected(0);
	unsigned		numGames(dst.count(table::Games));
	unsigned*	illegalPtr(::db::format::isScidFormat(dst.format()) ? &illegalRejected : nullptr);

	n = view.copyGames(dst, tagBits, extraTags, illegalPtr, log, progress);
	accepted[variantIndex] = n;
	rejected[variantIndex] = dst.count(table::Games) - numGames - n;

	if (progress.interrupted())
		n = -n - 1;

	tcl::PgnReader::setResult(n, illegalRejected, accepted, rejected);
	return TCL_OK;
}


static int
cmdExport(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	if (objc != 15)
	{
		Tcl_WrongNumArgs(
			ti, 1, objv,
			"<database> <variant> <view> <file> <flags> <mode> <encoding> <exclude-illegal-games-flag> "
			"<exported-tags> <languages> <progress-cmd> <progress-arg> <log-cmd> <log-arg>");
		return TCL_ERROR;
	}

	View::TagBits	tagBits;
	char const*		database			= stringFromObj(objc, objv, 1);
	variant::Type	variant			= tcl::game::variantFromObj(objc, objv, 2);
	unsigned			view				= unsignedFromObj(objc, objv, 3);
	char const*		filename			= stringFromObj(objc, objv, 4);
	unsigned			flags				= unsignedFromObj(objc, objv, 5);
	View::FileMode	mode				= boolFromObj(objc, objv, 6) ? View::Append : View::Create;
	mstl::string	encoding			= stringFromObj(objc, objv, 7);
	bool				excludeIllegal	= boolFromObj(objc, objv, 8);
	bool				extraTags		= tcl::view::buildTagSet(ti, CmdExport, objv[9], tagBits);
	Tcl_Obj*			languageList	= objectFromObj(objc, objv, 10);

	Progress				progress(objv[11], objv[12]);
	tcl::Log				log(objv[13], objv[14]);
	Cursor&				cursor(scidb->cursor(database, variant));
	Database const&	db(cursor.database());
	View&					v(cursor.view(view));
	type::ID				type(db.type());
	unsigned				illegalRejected(0);
	View::Languages	languages;
	int					significant;

	if (type == type::PGNFile)
		type = type::Unspecific;

	significant = view::makeLangList(ti, CmdExport, languageList, languages);

	if (significant == -1)
		return TCL_ERROR;

	int n = v.exportGames(	filename,
									encoding,
									db.description(),
									0,
									type,
									flags,
									tagBits,
									extraTags,
									significant == 0 ? nullptr : &languages,
									significant,
									excludeIllegal ? &illegalRejected : nullptr,
									log,
									progress,
									mode);

	if (progress.interrupted())
		n = -n - 1;

	Tcl_Obj* objs[2];
	objs[0] = Tcl_NewIntObj(n);
	objs[1] = Tcl_NewIntObj(illegalRejected);
	setResult(2, objs);

	return TCL_OK;
}


static int
cmdMap(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	char const*		attr		= stringFromObj(objc, objv, 1);
	char const*		database	= stringFromObj(objc, objv, 2);
	variant::Type	variant	= objc > 5 ? tcl::game::variantFromObj(objv[3]) : variant::Undetermined;
	Cursor const&	cursor	= Scidb->cursor(database, variant);
	View const&		view		= cursor.view(unsignedFromObj(objc, objv, objc > 5 ? 4 : 3));
	unsigned			index		= unsignedFromObj(objc, objv, objc > 5 ? 5 : 4);

	if (::strcmp(attr, "player") == 0)
		setResult(view.lookupPlayerIndex(index));
	else if (::strcmp(attr, "event") == 0)
		setResult(view.lookupEventIndex(index));
	else if (::strcmp(attr, "site") == 0)
		setResult(view.lookupSiteIndex(index));
	else if (::strcmp(attr, "game") == 0)
		setResult(view.lookupGameIndex(index));
	else if (::strcmp(attr, "position") == 0)
		setResult(view.lookupPositionIndex(index));
	else
		error(CmdMap, 0, 0, "unexpected attribute '%s'", attr);

	return TCL_OK;
}


static int
cmdSubscribe(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	Tcl_Obj*			proc		= objectFromObj(objc, objv, 1);
	Tcl_Obj*			base		= objectFromObj(objc, objv, 2);
	variant::Type	variant	= game::variantFromObj(objc, objv, 3);
	Tcl_Obj*			arg		= objc > 4 ? objv[4] : 0;

	mstl::string basename(Tcl_GetString(base));
	Cursor const& cursor = Scidb->cursor(basename); // don't cancel tree search

	SubscriberP& subscriber = ::subscriberMap[basename];

	if (!subscriber)
	{
		subscriber = new MySubscriber;
		const_cast<Cursor&>(cursor).setSubscriber(subscriber);
	}

	subscriber->addProc(base, variant, proc, arg);

	return TCL_OK;
}


static int
cmdUnsubscribe(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	Tcl_Obj*			proc		= objectFromObj(objc, objv, 1);
	Tcl_Obj*			base		= objectFromObj(objc, objv, 2);
	variant::Type	variant	= game::variantFromObj(objc, objv, 3);
	Tcl_Obj*			arg		= objc > 4 ? objv[4] : 0;

	mstl::string basename(Tcl_GetString(base));
	SubscriberMap::iterator i = ::subscriberMap.find(basename);

	if (i != subscriberMap.end())
	{
		i->second->removeProc(base, variant, proc, arg);

		if (i->second->m_list.empty())
			::subscriberMap.erase(i);
	}

	return TCL_OK;
}


static int
cmdStrip(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	if (objc != 8)
	{
		Tcl_WrongNumArgs(
			ti, 1, objv,
			"<what> <database> <variant> <view> <attributes> <progress-cmd> <progress-arg> ");
		return TCL_ERROR;
	}

	char const*		what		= stringFromObj(objc, objv, 1);
	char const*		database	= stringFromObj(objc, objv, 2);
	variant::Type	variant	= tcl::game::variantFromObj(objc, objv, 3);
	Cursor&			cursor	= scidb->cursor(database, variant);
	View&				view		= cursor.view(unsignedFromObj(objc, objv, 4));
	Tcl_Obj*			attrs		= objectFromObj(objc, objv, 5);
	Progress			progress(objv[6], objv[7]);

	if (::strcmp(what, "moveInfo") == 0)
	{
		Tcl_Obj** objs;
		Tcl_Size nobjc;

		if (Tcl_ListObjGetElements(ti, attrs, &nobjc, &objs) != TCL_OK)
			return error(CmdStrip, 0, 0, "list of attributes expected");

		unsigned types = 0;

		for (Tcl_Size i = 0; i < nobjc; ++i)
		{
			char const* attr = Tcl_GetString(objs[i]);

			if (::strcasecmp(attr, "evaluation") == 0)
				types |= 1 << MoveInfo::Evaluation;
			else if (::strcasecmp(attr, "playersClock") == 0)
				types |= 1 << MoveInfo::PlayersClock;
			else if (::strcasecmp(attr, "elapsedGameTime") == 0)
				types |= 1 << MoveInfo::ElapsedGameTime;
			else if (::strcasecmp(attr, "elapsedMoveTime") == 0)
				types |= 1 << MoveInfo::ElapsedMoveTime;
			else if (::strcasecmp(attr, "elapsedMilliSecs") == 0)
				types |= 1 << MoveInfo::ElapsedMilliSeconds;
			else if (::strcasecmp(attr, "clockTime") == 0)
				types |= 1 << MoveInfo::ClockTime;
			else if (::strcasecmp(attr, "corrChessSent") == 0)
				types |= 1 << MoveInfo::CorrespondenceChessSent;
			else if (::strcasecmp(attr, "videoTime") == 0)
				types |= 1 << MoveInfo::VideoTime;
			else
				return error(CmdStrip, 0, 0, "unknown attribute '%s'", attr);
		}

		setResult(scidb->stripMoveInformation(view, types, progress, Application::DontUpdateGameInfo));
	}
	else if (::strcmp(what, "tags") == 0)
	{
		typedef Application::TagMap TagMap;

		Tcl_Obj**	objs;
		Tcl_Size nobjc2;
		TagMap		tags;

		if (Tcl_ListObjGetElements(ti, attrs, &nobjc2, &objs) != TCL_OK)
			return error(CmdStrip, 0, 0, "list of attributes expected");

		for (Tcl_Size i = 0; i < nobjc2; ++i)
			tags[Tcl_GetString(objs[i])] = 1;

		setResult(scidb->stripTags(view, tags, progress, Application::UpdateGameInfo));
	}
	else
	{
		return error(CmdStrip, 0, 0, "unexpected attribute '%s'", what);
	}

	return TCL_OK;
}


static int
cmdEnumTags(ClientData, Tcl_Interp* ti, int objc, Tcl_Obj* const objv[])
{
	typedef View::TagMap TagMap;

	if (objc != 6)
	{
		Tcl_WrongNumArgs(
			ti, 1, objv,
			"<database> <variant> <view> <progress-cmd> <progress-arg> ");
		return TCL_ERROR;
	}

	char const*		database	= stringFromObj(objc, objv, 1);
	variant::Type	variant	= tcl::game::variantFromObj(objc, objv, 2);
	Cursor&			cursor	= scidb->cursor(database, variant);
	View&				view		= cursor.view(unsignedFromObj(objc, objv, 3));
	Progress			progress(objv[4], objv[5]);

	TagMap tags;
	view.findTags(tags, progress);

	if (progress.interrupted())
	{
		setResult("interrupted");
	}
	else
	{
		Tcl_Obj* objs[tags.size()];
		unsigned n = 0;

		for (TagMap::const_iterator i = tags.begin(); i != tags.end(); ++i)
		{
			Tcl_Obj* v[2];

			v[0] = Tcl_NewStringObj(i->first, Tcl_SizeFromSizeT(i->first.size()));
			v[1] = Tcl_NewIntObj(i->second);

			M_ASSERT(n < tags.size());
			objs[n++] = Tcl_NewListObj(2, v);
		}

		M_ASSERT(n == tags.size());
		setResult(tags.size(), objs);
	}

	return TCL_OK;
}


namespace tcl {
namespace view {

void
init(Tcl_Interp* ti)
{
	createCommand(ti, CmdClose,			cmdClose);
	createCommand(ti, CmdCopy,				cmdCopy);
	createCommand(ti, CmdCount,			cmdCount);
	createCommand(ti, CmdEnumTags,		cmdEnumTags);
	createCommand(ti, CmdExport,			cmdExport);
	createCommand(ti, CmdFind,				cmdFind);
	createCommand(ti, CmdMap,				cmdMap);
	createCommand(ti, CmdNew,				cmdNew);
	createCommand(ti, CmdOpen,				cmdOpen);
	createCommand(ti, CmdSearch,			cmdSearch);
	createCommand(ti, CmdCql,				cmdCql);
	createCommand(ti, CmdStrip,			cmdStrip);
	createCommand(ti, CmdSubscribe,		cmdSubscribe);
	createCommand(ti, CmdUnsubscribe,	cmdUnsubscribe);
}

} // namespace view
} // namespace tcl

// vi:set ts=3 sw=3:
