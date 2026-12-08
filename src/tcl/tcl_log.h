// ======================================================================
// Author : $Author$
// Version: $Revision: 609 $
// Date   : $Date: 2013-01-02 17:35:19 +0000 (Wed, 02 Jan 2013) $
// Url    : $URL$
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

#ifndef _tcl_log_included
#define _tcl_log_included

#include "db_log.h"

extern "C" { struct Tcl_Obj; }

namespace tcl {

class Log : public ::db::Log
{
public:

	Log(Tcl_Obj* cmd, Tcl_Obj* arg);
	~Log() noexcept;

	bool error(::db::save::State code, unsigned gameNumber) override;
	void warning(Warning code, unsigned gameNumber) override;

private:

	Tcl_Obj* m_cmd;
	Tcl_Obj* m_arg;

	void report(char const* type, char const* msg, unsigned gameNumber);

	// Meldungen je Partie, nach denen der Vorgang weiterlaeuft, werden je Art
	// hoechstens MaxErrors-mal gemeldet, dann einmal MaximalErrorCountExceeded
	// -- wie im PGN-Leser (db_pgn_reader.cpp). Bis 26.12.08-b4 kam jede.
	enum { MaxErrors = 40 };

	bool m_tooManyRounds;
	unsigned m_count[::db::save::TooManyAnnotatorNames + 1];
};

} // namespace tcl

#endif // _tcl_log_included

// vi:set ts=3 sw=3:
