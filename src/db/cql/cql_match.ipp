// ======================================================================
// Author : $Author$
// Version: $Revision: 743 $
// Date   : $Date: 2013-04-26 15:55:35 +0000 (Fri, 26 Apr 2013) $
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

namespace cql {

inline bool Match::isStandard() const		{ return m_ranges.empty(); }
inline bool Match::proceed() const			{ return m_proceed; }

inline Match::Ranges const& Match::nonStandardRanges() const { return m_ranges; }

inline unsigned Match::sections() const { return m_sections; }

inline void Match::cut()			{ m_proceed = false; }
inline void Match::exclude()		{ m_excluded = true; m_proceed = false; }
inline bool Match::hasExclude() const	{ return m_hasExclude; }
inline bool Match::excluded() const		{ return m_excluded; }

} // namespace cql

// vi:set ts=3 sw=3:
