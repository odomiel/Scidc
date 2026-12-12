// ======================================================================
// mstl::ring -- reserve() nach dem Fuellen (seit 26.12.12-b5).
//
// Bis dahin verkettete reserve() nur die neuen Knoten; m_first, m_last und
// die vorhandenen Knoten zeigten in den alten Speicher. CQL :sequence ruft
// reserve() je Positionsliste auf und stuerzte ab vier Listen ab.
// ======================================================================

#include "t_assert.h"

#include "m_ring.h"
#include "m_vector.h"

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


TEST(Ring, reserve_waechst_schrittweise)
{
	// genau das Muster von cql::board::Sequence::pushBack
	mstl::ring<int> r;

	for (unsigned n = 1; n <= 12; ++n)
		r.reserve(n);

	for (int i = 0; i < 11; ++i)
		r.push_back(i);

	mstl::vector<int> v = inhalt(r);
	CHECK_EQ(v.size(), 11u);
	CHECK_EQ(v.front(), 0);
	CHECK_EQ(v.back(), 10);

	r.clear();
	CHECK(r.empty());
}


TEST(Ring, reserve_behaelt_den_inhalt)
{
	mstl::ring<int> r(3);
	r.push_back(1);
	r.push_back(2);
	r.push_back(3);

	r.reserve(40);	// erzwingt neuen Speicher

	mstl::vector<int> v = inhalt(r);
	CHECK_EQ(v.size(), 3u);
	CHECK_EQ(v[0], 1);
	CHECK_EQ(v[2], 3);

	r.push_back(4);
	CHECK_EQ(inhalt(r).size(), 4u);
}


TEST(Ring, voller_ring_verdraengt_das_aelteste)
{
	mstl::ring<int> r(2);
	r.push_back(1);
	r.push_back(2);
	r.push_back(3);

	mstl::vector<int> v = inhalt(r);
	CHECK_EQ(v.size(), 2u);
	CHECK_EQ(v[0], 2);
	CHECK_EQ(v[1], 3);

	r.reserve(1);	// verkleinern: die neuesten bleiben

	// eigene Variable: "v = inhalt(r)" waere wirkungslos -- die
	// Verschiebe-Zuweisung von mstl::vector verschiebt *this (TODO-Liste)
	mstl::vector<int> w = inhalt(r);
	CHECK_EQ(w.size(), 1u);
	CHECK_EQ(w[0], 3);
}

// vi:set ts=3 sw=3:
