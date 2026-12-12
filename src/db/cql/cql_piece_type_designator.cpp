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

#include "cql_piece_type_designator.h"

using namespace cql;
using namespace cql::error;
using namespace cql::piece;


// Bis 26.12.12 fiel in "[...]" das letzte Zeichen weg, zurueckgegeben wurde
// die Stelle vor der "]", und unbekannte Zeichen wurden still uebergangen --
// ":castling [KQ]" scheiterte, ":castling X" galt als "keine Rochade".
char const*
PieceTypeDesignator::parse(char const* s, Error& error)
{
	char const* p = s;
	char const* q = s;
	char const* end;

	if (*q == '[')
	{
		for (++q; *q != ']'; ++q)
		{
			if (*q == '\0')
			{
				error = Unmatched_Bracket;
				return s;
			}
		}

		++p;
		end = q + 1;

		if (p == q)
		{
			error = Empty_Piece_Designator;
			return s;
		}
	}
	else
	{
		end = ++q;
	}

	for ( ; p < q; ++p)
	{
		switch (*p)
		{
			case 'K': m_pieces |= WK; break;
			case 'Q': m_pieces |= WQ; break;
			case 'R': m_pieces |= WR; break;
			case 'B': m_pieces |= WB; break;
			case 'N': m_pieces |= WN; break;
			case 'P': m_pieces |= WP; break;
			case 'k': m_pieces |= BK; break;
			case 'q': m_pieces |= BQ; break;
			case 'r': m_pieces |= BR; break;
			case 'b': m_pieces |= BB; break;
			case 'n': m_pieces |= BN; break;
			case 'p': m_pieces |= BP; break;
			case '.': m_pieces |= E;  break;
			case 'A': m_pieces |= WK | WQ | WR | WB | WN | WP; break;
			case 'a': m_pieces |= BK | BQ | BR | BB | BN | BP; break;
			case 'M': m_pieces |= WQ | WR; break;
			case 'm': m_pieces |= BQ | BR; break;
			case 'I': m_pieces |= WB | WN; break;
			case 'i': m_pieces |= BB | BN; break;
			case 'U': m_pieces |= WK | WQ | WR | WB | WN | WP | BK | BQ | BR | BB | BN | BP; break;
			case '?': m_pieces |= WK | WQ | WR | WB | WN | WP | BK | BQ | BR | BB | BN | BP | E; break;

			default:
				error = Invalid_Designator;
				return p;
		}
	}

	return end;
}

void
PieceTypeDesignator::swapColors()
{
	// weisse Flaggen liegen in Bit 0..5, schwarze in 6..11
	m_pieces = (m_pieces & ~0xfffu) | ((m_pieces & 0x3fu) << 6) | ((m_pieces >> 6) & 0x3fu);
}

// vi:set ts=3 sw=3:
