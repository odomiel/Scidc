// ======================================================================
// TkRangeList (src/tk/text/tkRangeList.c) -- die Liste der Zeilen, deren
// Hoehe das Text-Widget noch neu vermessen muss (lineMetricUpdateRanges
// in tkTextDisp.c).
//
// Bis 26.12.07-b11 brachte sie das Programm zum Absturz: Partietext-
// Einstellungen aus dem Editor oeffnen und schliessen, oder mit einer
// Partie im Editor zweimal die Sprache wechseln, endete mit
// "assertion failed: (r - 1)->high + 1 < r->low (tkRangeList.c:68)".
// TkRangeListDelete schob die Bereiche hinter den geloeschten Zeilen
// herunter, ohne den verschobenen mit seinem Vorgaenger zu verschmelzen:
// {1,3}{6,8} ohne 4..5 ergab {1,3}{4,6}. Dazu kuerzte sie einen Bereich,
// der vor der Loeschung beginnt, auf eine einzige Zahl.
//
// Beim Nachpruefen fiel ein zweiter Fehler auf, in TkRangeListAdd: ein
// neuer Bereich, der vor einem vorhandenen beginnt und ueber ihn
// hinausreicht, setzte nur dessen Untergrenze -- {29,30}{32,34} plus
// {26,32} ergab {26,30}{32,34}, die 31 fehlte. Fuer das Widget heisst
// das: Zeilen, die neu vermessen werden muessten, fallen heraus.
//
// TkRangeListTruncateAtFront (ohne Aufrufer) liess bis 26.12.08-b1 alles
// stehen, wenn jeder Bereich unter der Grenze lag: {1,2} bis 10 blieb
// {1,2}.
//
// Alle drei Gruppen fallen am alten Stand durch. Die Zufallsprobe vergleicht
// jede aendernde Operation mit einem schlichten Mengenmodell.
// ======================================================================

#include "t_assert.h"

#include <string.h>
#include <stdlib.h>

// tkRangeList.h laesst sich in C++ nicht einbinden (tkBool.h definiert
// "bool" um); darum hier die gebrauchten Teile, Feld fuer Feld wie dort.
extern "C" {

struct TkRange { int low; int high; };
struct TkRangeList { unsigned size; unsigned capacity; unsigned count; TkRange items[1]; };

TkRangeList* TkRangeListCreate(unsigned capacity);
void TkRangeListDestroy(TkRangeList** rangesPtr);
void TkRangeListTruncateAtEnd(TkRangeList* ranges, int maxValue);
void TkRangeListTruncateAtFront(TkRangeList* ranges, int untilThisValue);
TkRangeList* TkRangeListAdd(TkRangeList* ranges, int low, int high);
TkRangeList* TkRangeListRemove(TkRangeList* ranges, int low, int high);
TkRangeList* TkRangeListInsert(TkRangeList* ranges, int low, int high);
TkRangeList* TkRangeListDelete(TkRangeList* ranges, int low, int high);

}

namespace {

int Assertions = 0;

} // namespace

// tkRangeList.c meldet Zusicherungen ueber diese Funktion (tk/text/assert.h);
// im Programm liefert sie tcl_base.cpp, das hier nicht mitgebunden ist.
extern "C" void
assertionFailed(char const*, char const*, unsigned, char const*)
{
	++Assertions;
}


namespace {

enum { N = 200, M = 4*N };

struct Model
{
	unsigned char bit[M];

	Model() { memset(bit, 0, sizeof(bit)); }

	void add(int lo, int hi)		{ for (int k = lo; k <= hi; ++k) bit[k] = 1; }
	void remove(int lo, int hi)	{ for (int k = lo; k <= hi; ++k) bit[k] = 0; }

	void del(int lo, int hi)
	{
		int span = hi - lo + 1;
		memmove(bit + lo, bit + hi + 1, M - hi - 1);
		memset(bit + M - span, 0, span);
	}

	void insert(int lo, int hi)
	{
		int span = hi - lo + 1;
		memmove(bit + lo + span, bit + lo, M - lo - span);
		memset(bit + lo, 1, span);
	}

	void truncateAtEnd(int maxValue) { memset(bit + maxValue + 1, 0, M - maxValue - 1); }
	void truncateAtFront(int until)	{ memset(bit, 0, until + 1); }
};


// Geordnet, getrennt, Zaehler stimmt, Inhalt wie das Modell.
bool
matches(TkRangeList const* r, Model const& m)
{
	unsigned char got[M];
	int count = 0;

	memset(got, 0, sizeof(got));

	for (unsigned i = 0; i < r->size; ++i)
	{
		if (r->items[i].low > r->items[i].high)
			return false;
		if (i > 0 && r->items[i - 1].high + 1 >= r->items[i].low)
			return false;
		for (int k = r->items[i].low; k <= r->items[i].high; ++k, ++count)
			got[k] = 1;
	}

	return unsigned(count) == r->count && memcmp(got, m.bit, sizeof(got)) == 0;
}


TkRangeList*
make(int const* pairs, unsigned n)
{
	TkRangeList* r = TkRangeListCreate(1);
	for (unsigned i = 0; i < n; i += 2)
		r = TkRangeListAdd(r, pairs[i], pairs[i + 1]);
	return r;
}

} // namespace


TEST(RangeList, delete_merges_the_shifted_range_with_its_predecessor)
{
	int const pairs[] = { 1, 3, 6, 8 };
	TkRangeList* r = make(pairs, 4);

	Assertions = 0;
	r = TkRangeListDelete(r, 4, 5);
	CHECK_EQ(Assertions, 0);
	CHECK_EQ(int(r->size), 1);
	CHECK_EQ(r->items[0].low, 1);
	CHECK_EQ(r->items[0].high, 6);
	CHECK_EQ(int(r->count), 6);
	TkRangeListDestroy(&r);
}


TEST(RangeList, delete_keeps_the_part_before_the_deleted_lines)
{
	int const pairs[] = { 1, 5 };
	TkRangeList* r = make(pairs, 2);

	r = TkRangeListDelete(r, 3, 8);
	CHECK_EQ(int(r->size), 1);
	CHECK_EQ(r->items[0].low, 1);
	CHECK_EQ(r->items[0].high, 2);	// vorher {1,1}
	CHECK_EQ(int(r->count), 2);
	TkRangeListDestroy(&r);
}


TEST(RangeList, add_extends_beyond_the_range_it_starts_before)
{
	int const pairs[] = { 29, 30, 32, 34 };
	TkRangeList* r = make(pairs, 4);

	r = TkRangeListAdd(r, 26, 32);
	CHECK_EQ(int(r->size), 1);
	CHECK_EQ(r->items[0].low, 26);
	CHECK_EQ(r->items[0].high, 34);
	CHECK_EQ(int(r->count), 9);
	TkRangeListDestroy(&r);
}


TEST(RangeList, truncate_at_front_beyond_every_range_empties_the_list)
{
	int const pairs[] = { 1, 2, 5, 6 };
	TkRangeList* r = make(pairs, 4);

	TkRangeListTruncateAtFront(r, 10);
	CHECK_EQ(int(r->size), 0);		// vorher {1,2}{5,6}
	CHECK_EQ(int(r->count), 0);
	TkRangeListDestroy(&r);
}


TEST(RangeList, random_operations_match_a_plain_set)
{
	srand(4711);
	Assertions = 0;

	for (int run = 0; run < 2000; ++run)
	{
		TkRangeList* r = TkRangeListCreate(1);
		Model m;

		for (int step = 0; step < 60; ++step)
		{
			int lo = rand() % N;
			int hi = lo + rand() % 8;

			switch (rand() % 6)
			{
				case 0: r = TkRangeListAdd(r, lo, hi); m.add(lo, hi); break;
				case 1: r = TkRangeListRemove(r, lo, hi); m.remove(lo, hi); break;
				case 2: r = TkRangeListDelete(r, lo, hi); m.del(lo, hi); break;
				case 3:
					if (hi + 1 < 3*N) { r = TkRangeListInsert(r, lo, hi); m.insert(lo, hi); }
					break;
				case 4:
					if (rand() % 4 == 0) { TkRangeListTruncateAtEnd(r, lo); m.truncateAtEnd(lo); }
					break;
				case 5:
					if (rand() % 4 == 0) { TkRangeListTruncateAtFront(r, lo); m.truncateAtFront(lo); }
					break;
			}

			if (!matches(r, m))
			{
				CHECK(!"Liste weicht vom Mengenmodell ab");
				TkRangeListDestroy(&r);
				return;
			}
		}

		TkRangeListDestroy(&r);
	}

	CHECK_EQ(Assertions, 0);
}

// vi:set ts=3 sw=3:
