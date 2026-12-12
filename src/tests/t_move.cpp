// ======================================================================
// Verschieben der mstl-Container (seit 26.12.12-b6).
//
// Bis dahin verschoben mstl::vector und mstl::stack *this statt des
// Arguments: der Verschiebe-Konstruktor lieferte stets einen leeren
// Container, die Verschiebe-Zuweisung blieb wirkungslos. set, pvector,
// chunk_vector und hash erbten das ueber ihren inneren Vektor -- hash mit
// einem widerspruechlichen Zustand (Groesse vom Argument, Buckets nicht).
// memblock::operator=(&&) rief sich nach dem Abbau selbst wieder auf.
//
// Im Programm erreicht wurde das an drei Stellen: SVG-Verlaeufe (der
// Ruecksetzer "m_gradient = gradient()"), das Abdocken im Fenster-Manager
// (mstl::swap zweier Snapshot) und der SCI-Export mit Sprachauswahl.
//
// Dazu am Ende vector::insert eines Bereichs -- kein Verschiebefehler,
// aber beim Messen des Exports mit Sprachauswahl gefunden.
// ======================================================================

#include "t_assert.h"

#include "m_vector.h"
#include "m_stack.h"
#include "m_set.h"
#include "m_map.h"
#include "m_hash.h"
#include "m_string.h"
#include "m_utility.h"

namespace {

mstl::vector<int>
drei()
{
	mstl::vector<int> v;
	v.push_back(1);
	v.push_back(2);
	v.push_back(3);
	return v;
}

// wie Snapshot in tk_twm.cpp: ein Wert und eine Map
struct Bild
{
	int nummer;
	mstl::map<mstl::string, unsigned> groessen;
};

} // namespace


TEST(Move, vector_zuweisung)
{
	mstl::vector<int> v;
	v.push_back(9);
	v = drei();				// bis b5: v blieb {9}

	CHECK_EQ(v.size(), 3u);
	CHECK_EQ(v[0], 1);
	CHECK_EQ(v[2], 3);
}


TEST(Move, vector_konstruktor)
{
	mstl::vector<int> quelle = drei();
	mstl::vector<int> ziel(mstl::move(quelle));	// bis b5: ziel leer

	CHECK_EQ(ziel.size(), 3u);
	CHECK_EQ(ziel[1], 2);
	CHECK(quelle.empty());

	quelle.push_back(5);		// eine verschobene Quelle bleibt benutzbar
	CHECK_EQ(quelle.size(), 1u);
}


TEST(Move, vector_selbstzuweisung)
{
	mstl::vector<int> v = drei();
	mstl::vector<int>& r = v;
	v = mstl::move(r);

	CHECK_EQ(v.size(), 3u);
}


TEST(Move, vector_mit_zeichenketten)
{
	// Elemente mit eigenem Speicher: der alte Inhalt des Ziels wird abgebaut,
	// nichts doppelt freigegeben (Lage 2 laeuft auch unter -fsanitize)
	mstl::vector<mstl::string> v;
	v.push_back("alt");

	mstl::vector<mstl::string> w;
	w.push_back("neu");
	w.push_back("zwei");

	v = mstl::move(w);
	CHECK_EQ(v.size(), 2u);
	CHECK(v[0] == "neu");
	CHECK(w.empty());
}


TEST(Move, stack)
{
	mstl::stack<int> s;
	s.push(1);
	s.push(2);

	mstl::stack<int> t(mstl::move(s));		// bis b5: t leer
	CHECK_EQ(t.size(), 2u);
	CHECK_EQ(t.top(), 2);
	CHECK(s.empty());
	CHECK_EQ(s.size(), 0u);

	mstl::stack<int> u;
	u.push(7);
	u = mstl::move(t);						// bis b5: wirkungslos
	CHECK_EQ(u.size(), 2u);
	CHECK_EQ(u.top(), 2);
	CHECK(t.empty());

	s.push(4);									// verschobene Quelle benutzbar
	CHECK_EQ(s.top(), 4);
}


TEST(Move, set_und_map)
{
	mstl::set<int> a;
	a.insert_unique(1);
	a.insert_unique(2);

	mstl::set<int> b;
	b = mstl::move(a);						// bis b5: b blieb leer
	CHECK_EQ(b.size(), 2u);

	mstl::map<mstl::string, unsigned> m;
	m["de"] = 1;
	mstl::map<mstl::string, unsigned> n(mstl::move(m));	// SCI-Export
	CHECK_EQ(n.size(), 1u);
	CHECK(n.find("de") != n.end());
}


TEST(Move, hash)
{
	mstl::hash<unsigned, int> a;
	a.insert_unique(1, 10);
	a.insert_unique(2, 20);

	mstl::hash<unsigned, int> b;
	b.insert_unique(3, 30);
	b = mstl::move(a);	// bis b5: Groesse von a, Buckets von b

	CHECK_EQ(b.used(), 2u);	// size() ist die Zahl der Buckets
	CHECK(b.find(1) != 0);
	CHECK(b.find(2) != 0);
	CHECK(b.find(3) == 0);
}


TEST(Move, swap_einer_struktur)
{
	// mstl::swap verschiebt ueber einen Zwischenwert -- im Fenster-Manager
	// verlor der eine Snapshot dabei seine Groessenliste
	Bild a;
	a.nummer = 1;
	a.groessen["links"] = 100;

	Bild b;
	b.nummer = 2;
	b.groessen["rechts"] = 200;
	b.groessen["unten"] = 50;

	mstl::swap(a, b);

	CHECK_EQ(a.nummer, 2);
	CHECK_EQ(a.groessen.size(), 2u);
	CHECK_EQ(b.nummer, 1);
	CHECK_EQ(b.groessen.size(), 1u);		// bis b5: 0
	CHECK(b.groessen.find("links") != b.groessen.end());
}



// ----------------------------------------------------------------------
// vector::insert eines Bereichs (seit 26.12.12-b6). Bis dahin verschob der
// Zweig mit ausreichender Kapazitaet die n Elemente *ab* der Einfuegestelle
// statt des Rests. Beim Anhaengen waren das unbelegte Bytes, die danach
// abgebaut wurden -- mit mstl::string ein free() auf Zufallswerte. Im
// Programm: makeLangList ("langs += languages") beim Export mit
// Sprachauswahl, der zweite Export stuerzte ab.
// ----------------------------------------------------------------------

TEST(VectorInsert, anhaengen_bei_freier_kapazitaet)
{
	mstl::vector<mstl::string> v;
	v.reserve(8);
	v.push_back("fr");

	mstl::vector<mstl::string> w;
	w.push_back("en");
	w.push_back("de");

	v += w;
	CHECK_EQ(v.size(), 3u);
	CHECK(v[0] == "fr");
	CHECK(v[1] == "en");
	CHECK(v[2] == "de");
	CHECK_EQ(w.size(), 2u);
}


TEST(VectorInsert, mitte_bei_freier_kapazitaet)
{
	mstl::vector<int> v;
	v.reserve(16);
	for (int i = 0; i < 5; ++i)
		v.push_back(i);					// 0 1 2 3 4

	int neu[] = { 7, 8 };
	v.insert(v.begin() + 1, neu, neu + 2);

	CHECK_EQ(v.size(), 7u);			// bis b5: Elemente verloren oder doppelt
	int erwartet[] = { 0, 7, 8, 1, 2, 3, 4 };
	for (unsigned i = 0; i < 7; ++i)
		CHECK_EQ(v[i], erwartet[i]);
}


TEST(VectorInsert, mitte_mit_zeichenketten)
{
	mstl::vector<mstl::string> v;
	v.reserve(16);
	v.push_back("a");
	v.push_back("b");
	v.push_back("c");

	mstl::vector<mstl::string> w;
	w.push_back("x");

	v.insert(v.begin() + 1, w.begin(), w.end());
	CHECK_EQ(v.size(), 4u);
	CHECK(v[0] == "a");
	CHECK(v[1] == "x");
	CHECK(v[2] == "b");
	CHECK(v[3] == "c");
}

// vi:set ts=3 sw=3:
