// ======================================================================
// Author : Mirik
// ======================================================================

// ======================================================================
// CQL-Transformationen (seit 26.12.12-b5), siehe cql_transform.h.
// Felder: a1 = 0, b1 = 1, ..., h8 = 63.
// ======================================================================

#include "cql_transform.h"
#include "cql_common.h"
#include "cql_board.h"

#include "m_utility.h"

using namespace cql;
using namespace cql::transform;

namespace {

uint64_t const FileA = 0x0101010101010101ull;
uint64_t const FileH = 0x8080808080808080ull;
uint64_t const Rank1 = 0x00000000000000ffull;
uint64_t const Rank8 = 0xff00000000000000ull;

// Der Kontext beim Einlesen; innen liegt oben
List Context;


unsigned
mapSquare(unsigned sq, unsigned index)
{
	unsigned f = sq & 7;
	unsigned r = sq >> 3;

	if (index & 4)
		mstl::swap(f, r);
	if (index & 1)
		f = 7 - f;
	if (index & 2)
		r = 7 - r;

	return 8*r + f;
}


// Index von a nach b (erst b, dann a)
unsigned
compose(unsigned a, unsigned b)
{
	for (unsigned c = 0; c < 8; ++c)
	{
		bool same = true;

		for (unsigned sq = 0; sq < 64 && same; ++sq)
			same = mapSquare(sq, c) == mapSquare(mapSquare(sq, b), a);

		if (same)
			return c;
	}

	M_ASSERT(!"unreachable");
	return 0;
}

} // namespace


uint64_t
transform::dihedral(uint64_t set, unsigned index)
{
	if (index == 0)
		return set;

	uint64_t result = 0;

	for ( ; set; set &= set - 1)
		result |= uint64_t(1) << mapSquare(__builtin_ctzll(set), index);

	return result;
}


uint64_t
transform::shiftHorizontal(uint64_t set, int dx)
{
	for ( ; dx > 0; --dx)
		set = ((set & ~FileH) << 1) | (set & FileA);
	for ( ; dx < 0; ++dx)
		set = ((set & ~FileA) >> 1) | (set & FileH);

	return set;
}


uint64_t
transform::shiftVertical(uint64_t set, int dy)
{
	for ( ; dy > 0; --dy)
		set = (set << 8) | (set & Rank1);
	for ( ; dy < 0; ++dy)
		set = (set >> 8) | (set & Rank8);

	return set;
}


uint64_t
transform::flipRanks(uint64_t set)
{
	return __builtin_bswap64(set);
}


Transform::Transform() :dihedral(0), dx(0), dy(0), color(false) {}


bool
Transform::isIdentity() const
{
	return dihedral == 0 && dx == 0 && dy == 0 && !color;
}


uint64_t
Transform::squares(uint64_t set) const
{
	set = transform::dihedral(set, dihedral);
	set = shiftHorizontal(set, dx);
	set = shiftVertical(set, dy);

	if (color)
		set = flipRanks(set);

	return set;
}


int
Transform::square(int sq) const
{
	unsigned s = mapSquare(sq, dihedral);
	int f = int(s & 7) + dx;
	int r = int(s >> 3) + dy;

	if (f < 0 || f > 7 || r < 0 || r > 7)
		return -1;

	if (color)
		r = 7 - r;

	return 8*r + f;
}


bool
Transform::isColorOnly() const
{
	return dihedral == 0 && dx == 0 && dy == 0;
}


void
transform::enumerate(unsigned keywords, List& result)
{
	using namespace cql::transformation;

	// diedrischer Anteil: die von den Spiegelungen erzeugte Gruppe
	bool group[8] = { true, false, false, false, false, false, false, false };
	unsigned gens[4];
	unsigned ngens = 0;

	if (keywords & Flip_Vertical)			gens[ngens++] = 1;	// Linien: f6 -> c6
	if (keywords & Flip_Horizontal)		gens[ngens++] = 2;	// Reihen: f6 -> f3
	if (keywords & Flip_Main_Diagonal)	gens[ngens++] = 4;	// a8 -> h1
	if (keywords & Flip_Off_Diagonal)	gens[ngens++] = 7;	// b2 -> g7

	for (bool grown = true; grown; )
	{
		grown = false;

		for (unsigned i = 0; i < 8; ++i)
		{
			if (!group[i])
				continue;

			for (unsigned k = 0; k < ngens; ++k)
			{
				unsigned c = compose(gens[k], i);

				if (!group[c])
					group[c] = grown = true;
			}
		}
	}

	// Verschiebungen: alle Summen der Schrittrichtungen im Bereich -7..7
	bool shift[15][15] = {};
	int steps[4][2];
	unsigned nsteps = 0;

	shift[7][7] = true;

	if (keywords & Shift_Horizontal)		{ steps[nsteps][0] = 1; steps[nsteps++][1] =  0; }
	if (keywords & Shift_Vertical)		{ steps[nsteps][0] = 0; steps[nsteps++][1] =  1; }
	if (keywords & Shift_Main_Diagonal)	{ steps[nsteps][0] = 1; steps[nsteps++][1] =  1; }
	if (keywords & Shift_Off_Diagonal)	{ steps[nsteps][0] = 1; steps[nsteps++][1] = -1; }

	for (bool grown = true; grown; )
	{
		grown = false;

		for (int x = 0; x < 15; ++x)
		{
			for (int y = 0; y < 15; ++y)
			{
				if (!shift[x][y])
					continue;

				for (unsigned k = 0; k < nsteps; ++k)
				{
					for (int sign = -1; sign <= 1; sign += 2)
					{
						int u = x + sign*steps[k][0];
						int v = y + sign*steps[k][1];

						if (0 <= u && u < 15 && 0 <= v && v < 15 && !shift[u][v])
							shift[u][v] = grown = true;
					}
				}
			}
		}
	}

	unsigned ncolors = (keywords & Flip_Color) ? 2 : 1;

	result.clear();

	for (unsigned c = 0; c < ncolors; ++c)
	{
		for (unsigned d = 0; d < 8; ++d)
		{
			if (!group[d])
				continue;

			for (int x = 0; x < 15; ++x)
			{
				for (int y = 0; y < 15; ++y)
				{
					if (!shift[x][y])
						continue;

					Transform t;
					t.dihedral = d;
					t.dx = x - 7;
					t.dy = y - 7;
					t.color = c == 1;

					if (!t.isIdentity())
						result.push_back(t);
				}
			}
		}
	}
}


bool
transform::active()
{
	return !Context.empty();
}


bool
transform::swapsColors()
{
	bool swap = false;

	for (unsigned i = 0; i < Context.size(); ++i)
		swap ^= Context[i].color;

	return swap;
}


uint64_t
transform::apply(uint64_t set)
{
	for (unsigned i = Context.size(); i > 0; --i)
		set = Context[i - 1].squares(set);

	return set;
}


int
transform::applySquare(int sq)
{
	for (unsigned i = Context.size(); i > 0 && sq >= 0; --i)
		sq = Context[i - 1].square(sq);

	return sq;
}


bool
transform::colorOnly()
{
	for (unsigned i = 0; i < Context.size(); ++i)
	{
		if (!Context[i].isColorOnly())
			return false;
	}

	return true;
}


void
transform::apply(cql::Board& board)
{
	if (Context.empty())
		return;

	for (unsigned c = 0; c < 2; ++c)
	{
		cql::Board::Pieces& p = board.pieces[c];

		p.pawns		= apply(p.pawns);
		p.knights	= apply(p.knights);
		p.bishops	= apply(p.bishops);
		p.rooks		= apply(p.rooks);
		p.queens		= apply(p.queens);
		p.kings		= apply(p.kings);
		p.any			= apply(p.any);
	}

	board.empty = apply(board.empty);
	board.any = apply(board.any);

	if (swapsColors())
		mstl::swap(board.pieces[0], board.pieces[1]);
}


Scope::Scope(Transform const& t)	{ Context.push_back(t); }
Scope::~Scope()						{ Context.pop_back(); }

Suspend::Suspend()	{ m_saved.swap(Context); }
Suspend::~Suspend()	{ m_saved.swap(Context); }

// vi:set ts=3 sw=3:
