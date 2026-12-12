// ======================================================================
// cql::transform -- die Transformationen der CQL-Positionslisten
// (:flip..., :shift..., :flipcolor; seit 26.12.12-b5).
//
// Die Erwartungen sind die Beispiele der Hilfe (CQL-Transformations), dazu
// die Groesse der Transformationsmengen je Schluessel.
// ======================================================================

#include "t_assert.h"

#include "cql/cql_transform.h"
#include "cql/cql_board.h"
#include "cql/cql_common.h"

using namespace cql;
using namespace cql::transform;

namespace {

uint64_t
feld(char const* name)
{
	return uint64_t(1) << (8*(name[1] - '1') + (name[0] - 'a'));
}

uint64_t
felder(char const* liste)	// "a2 c2 h2"
{
	uint64_t set = 0;
	for (char const* p = liste; *p; )
	{
		if (*p == ' ') { ++p; continue; }
		set |= feld(p);
		p += 2;
	}
	return set;
}

uint64_t
linie(char f)	{ return 0x0101010101010101ull << (f - 'a'); }

uint64_t
reihe(char r)	{ return 0xffull << (8*(r - '1')); }

unsigned
anzahl(unsigned keywords)
{
	List list;
	enumerate(keywords, list);
	return list.size();
}

} // namespace


TEST(Transform, spiegelungen_der_hilfe)
{
	// diagonal: [a-h1-2,f6,h7] -> [a-b1-8,f6,g8]
	CHECK_EQ(dihedral(reihe('1') | reihe('2') | felder("f6 h7"), 4),
				linie('a') | linie('b') | felder("f6 g8"));
	// gegendiagonal: a8 bleibt, die a-Linie wird zur achten Reihe
	CHECK_EQ(dihedral(feld("a8"), 7), feld("a8"));
	CHECK_EQ(dihedral(linie('a'), 7), reihe('8'));
	// vertikal (Linien): f6 -> c6, horizontal (Reihen): f6 -> f3
	CHECK_EQ(dihedral(feld("f6"), 1), feld("c6"));
	CHECK_EQ(dihedral(feld("f6"), 2), feld("f3"));
}


TEST(Transform, die_acht_diedrischen_bilder_von_c2)
{
	List list;
	enumerate(transformation::Flip, list);
	CHECK_EQ(list.size(), 7u);

	uint64_t bilder = feld("c2");
	for (unsigned i = 0; i < list.size(); ++i)
		bilder |= list[i].squares(feld("c2"));

	CHECK_EQ(bilder, felder("c2 b3 b6 c7 f7 g6 g3 f2"));
}


TEST(Transform, verschiebungen_mit_randregel)
{
	CHECK_EQ(shiftHorizontal(feld("d4"), 1), feld("e4"));
	CHECK_EQ(shiftHorizontal(felder("c2 h2"), 1), feld("d2"));
	CHECK_EQ(shiftHorizontal(felder("a2 c2 h2"), 1), felder("a2 b2 d2"));
	CHECK_EQ(shiftHorizontal(feld("a4"), 3), felder("a4 b4 c4 d4"));
	CHECK_EQ(shiftHorizontal(feld("d4"), 3), feld("g4"));
	CHECK_EQ(shiftHorizontal(feld("d4"), 5), 0u);					// vom Brett
	CHECK_EQ(shiftVertical(felder("a1 a8 h1 h8"), 1), felder("a1 a2 h1 h2"));
	CHECK_EQ(shiftVertical(feld("c2"), -1), feld("c1"));
	// eine volle Menge bleibt voll -- "P" ohne Feld bleibt "ueberall"
	CHECK_EQ(shiftHorizontal(~uint64_t(0), -4), ~uint64_t(0));
	CHECK_EQ(shiftVertical(~uint64_t(0), 7), ~uint64_t(0));
}


TEST(Transform, groesse_der_mengen)
{
	using namespace cql::transformation;

	CHECK_EQ(anzahl(Flip_Horizontal), 1u);
	CHECK_EQ(anzahl(Flip_Vertical | Flip_Horizontal), 3u);
	CHECK_EQ(anzahl(Flip_Diagonal), 3u);			// Haupt-, Gegendiagonale, 180 Grad
	CHECK_EQ(anzahl(Flip), 7u);
	CHECK_EQ(anzahl(Flip_Color), 1u);
	CHECK_EQ(anzahl(Shift_Horizontal), 14u);
	CHECK_EQ(anzahl(Shift_Main_Diagonal), 14u);
	CHECK_EQ(anzahl(Shift_Diagonal), 112u);		// x und y gleicher Paritaet
	CHECK_EQ(anzahl(Shift_Both), 224u);
	CHECK_EQ(anzahl(Flip | Shift_Both | Flip_Color), 8u*225u*2u - 1u);
}


TEST(Transform, farbwechsel_der_hilfe)
{
	// [Rbp][a2,c2] -> [rBP][a7,c7]
	cql::Board b;
	b.pieces[db::color::White].rooks = felder("a2 c2");
	b.pieces[db::color::Black].bishops = felder("a2 c2");
	b.pieces[db::color::Black].pawns = felder("a2 c2");

	Transform t;
	t.color = true;
	{
		Scope scope(t);
		CHECK(active());
		CHECK(swapsColors());
		apply(b);
	}
	CHECK(!active());

	CHECK_EQ(b.pieces[db::color::Black].rooks, felder("a7 c7"));
	CHECK_EQ(b.pieces[db::color::White].bishops, felder("a7 c7"));
	CHECK_EQ(b.pieces[db::color::White].pawns, felder("a7 c7"));
	CHECK_EQ(b.pieces[db::color::White].rooks, 0u);
}


TEST(Transform, verschachtelter_kontext)
{
	Transform farbe;
	farbe.color = true;
	Transform rechts;
	rechts.dx = 1;

	Scope a(farbe);
	{
		Scope b(farbe);
		CHECK(!swapsColors());								// zweimal getauscht
		CHECK_EQ(apply(feld("c2")), feld("c2"));
	}
	{
		Scope b(rechts);										// innen zuerst
		CHECK_EQ(apply(feld("c2")), feld("d7"));
		{
			Suspend aus;										// zweites Argument von :inside
			CHECK(!active());
			CHECK_EQ(apply(feld("c2")), feld("c2"));
		}
		CHECK(active());
	}
}

// vi:set ts=3 sw=3:
