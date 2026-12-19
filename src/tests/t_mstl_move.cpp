// ======================================================================
// mstl -- Verschiebe-Operationen der uebrigen Container (seit 26.12.19-b11).
//
// vector, stack, memblock und hash wurden in 26.12.12 berichtigt; die
// uebrigen Container waren nicht geprueft. Gefunden:
//  - string, bitset, byte_buf, chunk_vector: die Quelle behielt ihre Laenge,
//    nachdem ihr Speicher gewandert war (string: clear() schrieb dann auf
//    einen Nullzeiger, chunk_vector hielt Groesse ohne Bloecke).
//  - string, bitset: die Zuweisung gab der Quelle den alten Speicher des
//    Ziels, aber ihre eigene Laenge (bitset: auch die falsche Form, mit der
//    der Destruktor freigibt).
//  - chunk_vector: die Zuweisung verlor die alten Bloecke des Ziels.
//  - list, ring, pvector: Verschiebe-Konstruktor erklaert, nicht definiert.
//  - ring: size() um eins zu klein (leer: unsigned -1), back() und swap()
//    nicht uebersetzbar, Kopierzuweisung setzte m_last aus m_last statt
//    aus m_list.  pvector: swap() nicht uebersetzbar.
// Derzeit benutzt niemand ring oder pvector ausserhalb dieser Pruefung.
// ======================================================================

#include "t_assert.h"

#include "m_string.h"
#include "m_bitset.h"
#include "m_byte_buf.h"
#include "m_chunk_vector.h"
#include "m_list.h"
#include "m_ring.h"
#include "m_pvector.h"
#include "m_vector.h"
#include "m_utility.h"

#include <string.h>

namespace {

mstl::vector<int>
inhalt(mstl::ring<int> const& r)
{
	mstl::vector<int> v;
	for (mstl::ring<int>::const_iterator i = r.begin(); i != r.end(); ++i)
		v.push_back(*i);
	return v;
}

} // namespace


TEST(MstlMove, string_konstruktor_leert_die_quelle)
{
	mstl::string s("eine Zeichenkette, die nicht in einen Puffer passt");
	mstl::string t(mstl::move(s));

	CHECK(t == "eine Zeichenkette, die nicht in einen Puffer passt");
	CHECK(s.empty());
	CHECK(s.c_str() != 0);
	CHECK_EQ(::strlen(s.c_str()), 0u);

	s.clear();			// schrieb bis b11 auf einen Nullzeiger
	s += "neu";
	CHECK(s == "neu");
}


TEST(MstlMove, string_zuweisung_leert_die_quelle)
{
	mstl::string a("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
	mstl::string b;	// leer: zeigt auf das gemeinsame Leerliteral

	b = mstl::move(a);
	CHECK(b == "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
	CHECK(a.empty());
	CHECK_EQ(::strlen(a.c_str()), 0u);

	mstl::string c("cc");
	c = mstl::move(b);
	CHECK_EQ(c.size(), 36u);
	CHECK(b.empty());
	b += "z";
	CHECK(b == "z");
}


TEST(MstlMove, bitset_verschieben)
{
	mstl::bitset b(100);
	b.set(5);

	mstl::bitset c(mstl::move(b));
	CHECK_EQ(c.size(), 100u);
	CHECK(c.test(5));
	CHECK_EQ(b.size(), 0u);

	mstl::bitset d(300);
	d.set(250);
	d = mstl::move(c);
	CHECK_EQ(d.size(), 100u);
	CHECK(d.test(5));
	CHECK_EQ(c.size(), 0u);	// behielt bis b11 die 100 bei fremdem Speicher
}


TEST(MstlMove, byte_buf_verschieben)
{
	mstl::byte_buf b(16);
	b.data()[3] = 7;

	mstl::byte_buf c(mstl::move(b));
	CHECK_EQ(c.size(), 16u);
	CHECK_EQ(int(c.data()[3]), 7);
	CHECK_EQ(b.size(), 0u);
	b.clear();				// memset auf Nullzeiger mit Laenge 16 bis b11

	mstl::byte_buf d(4);
	d = mstl::move(c);
	CHECK_EQ(d.size(), 16u);
	CHECK_EQ(c.size(), 0u);

	// Ein verschobener Puffer (m_data == 0) ist Quelle und Ziel einer Kopie;
	// bis 26.12.19-b16 ging dabei ein Nullzeiger an memset/memcpy (check-ubsan).
	c.clear();
	mstl::byte_buf e(c);
	CHECK_EQ(e.size(), 0u);
	mstl::byte_buf f(mstl::move(e));
	e = c;
	CHECK_EQ(e.size(), 0u);
	d = c;
	CHECK_EQ(d.size(), 0u);
	f.copy(0, 0, 0);
	mstl::byte_buf g(0, static_cast<mstl::byte_buf::value_type const*>(0));
	CHECK_EQ(g.size(), 0u);
}


TEST(MstlMove, chunk_vector_verschieben)
{
	mstl::chunk_vector<int> v;
	for (int i = 0; i < 3000; ++i)
		v.push_back(i);

	mstl::chunk_vector<int> w(mstl::move(v));
	CHECK_EQ(w.size(), 3000u);
	CHECK_EQ(w[2999], 2999);
	CHECK_EQ(v.size(), 0u);
	CHECK_EQ(v.capacity(), 0u);
	v.push_back(1);
	CHECK_EQ(v.size(), 1u);

	mstl::chunk_vector<int> x;
	for (int i = 0; i < 10; ++i)
		x.push_back(-i);
	x = mstl::move(w);
	CHECK_EQ(x.size(), 3000u);
	CHECK_EQ(x[10], 10);
	CHECK_EQ(w.size(), 0u);
}


TEST(MstlMove, list_konstruktor)
{
	mstl::list<int> a;
	a.push_back(1);
	a.push_back(2);

	mstl::list<int> b(mstl::move(a));
	CHECK_EQ(b.size(), 2u);
	CHECK_EQ(b.front(), 1);
	CHECK(a.empty());
	a.push_back(3);
	CHECK_EQ(a.size(), 1u);
}


TEST(MstlMove, ring_groesse_und_letztes)
{
	mstl::ring<int> r(3);
	CHECK_EQ(r.size(), 0u);	// unsigned -1 bis b11

	r.push_back(1);
	r.push_back(2);
	CHECK_EQ(r.size(), 2u);
	CHECK_EQ(r.back(), 2);

	r.push_back(3);
	r.push_back(4);		// ueber das Ende: verdraengt die 1
	CHECK_EQ(r.size(), 3u);
	CHECK_EQ(r.front(), 2);
	CHECK_EQ(r.back(), 4);
}


TEST(MstlMove, ring_kopieren_und_verschieben)
{
	mstl::ring<int> r(3);
	r.push_back(1);
	r.push_back(2);
	r.push_back(3);
	r.push_back(4);

	mstl::ring<int> k(r);
	mstl::vector<int> v = inhalt(k);
	CHECK_EQ(v.size(), 3u);
	CHECK_EQ(v[0], 2);
	CHECK_EQ(v[2], 4);
	k.push_back(5);		// m_last zeigte bis b11 ins Leere
	CHECK_EQ(k.back(), 5);
	CHECK_EQ(inhalt(r).size(), 3u);

	mstl::ring<int> m(mstl::move(k));
	mstl::vector<int> w = inhalt(m);
	CHECK_EQ(w.size(), 3u);
	CHECK_EQ(w[0], 3);
	CHECK_EQ(w[2], 5);

	mstl::ring<int> n(1);
	n.push_back(9);
	n.swap(m);
	CHECK_EQ(n.size(), 3u);
	CHECK_EQ(m.size(), 1u);
	CHECK_EQ(m.front(), 9);
}


TEST(MstlMove, pvector_verschieben)
{
	mstl::pvector<int> a;
	a.push_back(1);
	a.push_back(2);

	mstl::pvector<int> b(mstl::move(a));
	CHECK_EQ(b.size(), 2u);
	CHECK_EQ(b[1], 2);
	CHECK_EQ(a.size(), 0u);

	mstl::pvector<int> c;
	c.push_back(7);
	c = mstl::move(b);
	CHECK_EQ(c.size(), 2u);
	CHECK_EQ(b.size(), 0u);

	c.swap(a);
	CHECK_EQ(a.size(), 2u);
	CHECK_EQ(c.size(), 0u);
}

// vi:set ts=3 sw=3:
