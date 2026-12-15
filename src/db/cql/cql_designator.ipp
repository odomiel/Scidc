// ======================================================================
// Author : $Author$
// Version: $Revision: 719 $
// Date   : $Date: 2013-04-19 16:40:59 +0000 (Fri, 19 Apr 2013) $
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

inline bool Designator::isTagged() const									{ return m_tag >= 0; }
inline int Designator::tag() const											{ return m_tag; }

inline cql::Board const& Designator::board() const
{
	if (m_tag >= 0)
		syncTag();
	return m_board;
}

inline uint64_t Designator::kings(db::color::ID color) const	{ return board().pieces[color].kings; }
inline uint64_t Designator::queens(db::color::ID color) const	{ return board().pieces[color].queens; }
inline uint64_t Designator::rooks(db::color::ID color) const	{ return board().pieces[color].rooks; }
inline uint64_t Designator::bishops(db::color::ID color) const	{ return board().pieces[color].bishops; }
inline uint64_t Designator::knights(db::color::ID color) const	{ return board().pieces[color].knights; }
inline uint64_t Designator::pawns(db::color::ID color) const	{ return board().pieces[color].pawns; }
inline uint64_t Designator::pieces(db::color::ID color) const	{ return board().pieces[color].any; }
inline uint64_t Designator::empty() const								{ return board().empty; }

inline
bool
Designator::hasPromotionRestriction() const
{
	return m_promoted[0] | m_promoted[1] | m_unpromoted[0] | m_unpromoted[1];
}





inline
unsigned
Designator::different(db::Board const& p1, db::Board const& p2) const
{
	return m_diff(m_board, p1, p2);
}


inline
unsigned
Designator::same(db::Board const& p1, db::Board const& p2) const
{
	return m_same(m_board, p1, p2);
}

} // namespace cql

// vi:set ts=3 sw=3:
