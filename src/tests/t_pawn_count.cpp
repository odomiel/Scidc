// ======================================================================
// cql::pawns -- die Bauernzaehlung von :pawncount (seit 26.12.12-b4).
//
// Jede Stellung ist so gewaehlt, dass sich die Antwort von Hand abzaehlen
// laesst; die Zahl steht mit Begruendung neben dem Fall. Massgeblich ist
// die deutsche Hilfe (Linie = a-h, Reihe = 1-8).
// ======================================================================

#include "t_assert.h"

#include <cctype>
#include <cstdio>

#include "cql/cql_pawn_count.h"

#include "db_board.h"

#include "m_string.h"

using namespace db;

namespace {

// Stellung mit vertauschten Farben: Reihen umkehren, Gross/Klein tauschen,
// Zugrecht tauschen (Rochade und e.p. bleiben leer)
mstl::string
spiegel(char const* fen)
{
	mstl::string placement;
	char const* p = fen;

	while (*p && *p != ' ')
		placement += *p++;

	mstl::string out;
	int end = placement.size();

	for (int i = end - 1; i >= -1; --i)
	{
		if (i == -1 || placement[i] == '/')
		{
			for (int k = i + 1; k < end; ++k)
			{
				char c = placement[k];
				out += ::isupper(c) ? char(::tolower(c)) : char(::toupper(c));
			}

			if (i >= 0)
				out += '/';

			end = i;
		}
	}

	char side = (p[0] == ' ' && p[1] == 'b') ? 'w' : 'b';
	out += ' ';
	out += side;
	out += " - - 0 1";
	return out;
}

// Bauern einer Farbe zaehlen; -1 bei einem Lesefehler
int
zahl(char const* fen, color::ID color, char const* spec)
{
	Board board;
	board.setup(fen, variant::Normal);

	cql::pawns::Spec s;
	cql::error::Type error = cql::error::No_Error;
	char const* end = s.parse(spec, error);

	if (error != cql::error::No_Error || *end != '\0')
		return -1;

	color::ID other = color::opposite(color);
	uint64_t king = board.kings(other);

	return s.count(	board.pawns(color),
						board.pawns(other),
						color,
						king ? __builtin_ctzll(king) : -1,
						board.sideToMove() == other);
}

cql::error::Type
fehler(char const* spec)
{
	cql::pawns::Spec s;
	cql::error::Type error = cql::error::No_Error;
	s.parse(spec, error);
	return error;
}

// Weiss: a2, c2, c3, e4, f2, g2, h2 -- Doppelbauer c, Isolani a und c,
// halbisoliert e4, Inseln a | c | e-h
char const* Struktur = "4k3/8/8/8/4P3/2P5/P1P2PPP/4K3 w - - 0 1";

// Weiss d4-e5 (Kette), Schwarz b6-c5 (Kette)
char const* Ketten = "4k3/8/1p6/2p1P3/3P4/8/8/4K3 w - - 0 1";

// Weiss c4, d3, e4 -- d3 rueckstaendig; Schwarz e5 blockiert e4 und
// beherrscht d4
char const* Rueckstand = "4k3/8/8/4p3/2P1P3/3P4/8/4K3 w - - 0 1";

// Weiss d4 deckt c5 und e5 (Gabel)
char const* Gabel = "4k3/8/8/2P1P3/3P4/8/8/4K3 w - - 0 1";

// Weiss c7 hinter Schwarz c5; Weiss a2 b2 gespiegelt zu a7 b7
char const* Hinter = "4k3/ppP5/8/2p5/8/8/PP6/4K3 w - - 0 1";

char const* Grund = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

// Bild der Hilfe zu isolated-consecutive(3)
char const* Trippel = "8/p4pk1/8/2R1P1N1/6P1/6P1/2P2KP1/1r5r w - - 0 1";

} // namespace


TEST(PawnCount, linie_und_reihe)
{
	CHECK_EQ(zahl(Struktur, color::White, "single"), 7);
	CHECK_EQ(zahl(Struktur, color::White, "single!"), 5);	// a e f g h
	CHECK_EQ(zahl(Struktur, color::White, "double"), 2);	// c2 c3
	CHECK_EQ(zahl(Struktur, color::White, "double!"), 2);
	CHECK_EQ(zahl(Struktur, color::White, "triple"), 0);
	CHECK_EQ(zahl(Struktur, color::White, "uno!"), 2);		// c3, e4
	CHECK_EQ(zahl(Struktur, color::White, "duo"), 5);		// Reihe 2: a c f g h
	CHECK_EQ(zahl(Struktur, color::White, "duo!"), 0);
	CHECK_EQ(zahl(Struktur, color::White, "quart(4)"), 0);	// f2 g2 h2: nur drei verbunden
	CHECK_EQ(zahl(Grund, color::White, "quart(4)"), 8);		// a2-h2 ein Verbund
	CHECK_EQ(zahl(Grund, color::White, "quart!(8)"), 8);
	CHECK_EQ(zahl(Grund, color::White, "quart!(7)"), 0);
	CHECK_EQ(zahl(Struktur, color::White, "consecutive"), 2);
	CHECK_EQ(zahl(Struktur, color::White, "consecutive(3)"), 0);
}


TEST(PawnCount, nachbarn)
{
	CHECK_EQ(zahl(Struktur, color::White, "isolated"), 3);		// a2 c2 c3
	CHECK_EQ(zahl(Struktur, color::White, "halfisolated"), 1);	// e4; h2 ist Rand
	CHECK_EQ(zahl(Struktur, color::White, "connected"), 4);		// e4 f2 g2 h2
	CHECK_EQ(zahl(Struktur, color::White, "integrated"), 3);		// f2 g2 h2
	CHECK_EQ(zahl(Struktur, color::White, "isolated-double"), 2);
	CHECK_EQ(zahl(Struktur, color::White, "!isolated"), 4);
	CHECK_EQ(zahl(Rueckstand, color::White, "backward"), 1);		// d3
	CHECK_EQ(zahl(Struktur, color::White, "backward"), 0);
}


TEST(PawnCount, sicht_und_zaehlweise)
{
	CHECK_EQ(zahl(Struktur, color::White, "forefront"), 6);
	CHECK_EQ(zahl(Struktur, color::White, "rear"), 6);
	CHECK_EQ(zahl(Struktur, color::White, "!forefront"), 1);		// c2
	CHECK_EQ(zahl(Struktur, color::White, "islands"), 3);
	CHECK_EQ(zahl(Struktur, color::White, "islands(2)"), 2);		// c, e-h
	CHECK_EQ(zahl(Struktur, color::White, "islands!(1)"), 1);		// a
	CHECK_EQ(zahl(Struktur, color::White, "files"), 6);
	CHECK_EQ(zahl(Struktur, color::White, "files(2)"), 1);
	CHECK_EQ(zahl(Struktur, color::White, "ranks"), 3);
	CHECK_EQ(zahl(Struktur, color::White, "compounds"), 1);		// Reihen 2-4
	CHECK_EQ(zahl(Struktur, color::White, "bothsides"), 3);		// a c c gegen e f g h
	CHECK_EQ(zahl(Struktur, color::White, "oneside"), 0);
	CHECK_EQ(zahl(Hinter, color::White, "oneside"), 3);			// a2 b2 c7
	CHECK_EQ(zahl(Struktur, color::White, "double-islands"), 1);
}


TEST(PawnCount, ketten)
{
	CHECK_EQ(zahl(Ketten, color::White, "defended"), 1);			// e5
	CHECK_EQ(zahl(Ketten, color::White, "defender"), 1);			// d4
	CHECK_EQ(zahl(Ketten, color::White, "chained"), 2);
	CHECK_EQ(zahl(Ketten, color::White, "chained(2)"), 2);
	CHECK_EQ(zahl(Ketten, color::White, "chained!(3)"), 0);
	CHECK_EQ(zahl(Ketten, color::Black, "chained"), 2);			// b6 c5
	CHECK_EQ(zahl(Ketten, color::White, "chained-islands"), 1);
}


TEST(PawnCount, gegner)
{
	CHECK_EQ(zahl(Ketten, color::White, "passed"), 1);				// e5; d4 hat c5 vor sich
	CHECK_EQ(zahl(Ketten, color::Black, "passed"), 1);				// b6
	CHECK_EQ(zahl(Ketten, color::White, "stoppable"), 1);			// d4
	CHECK_EQ(zahl(Ketten, color::White, "unstoppable-unblocked"), 1);
	CHECK_EQ(zahl(Ketten, color::White, "candidate"), 1);			// e5 (Freibauer zaehlt mit)
	CHECK_EQ(zahl(Ketten, color::White, "candidate!"), 0);
	CHECK_EQ(zahl(Ketten, color::White, "advanced"), 1);			// e5
	CHECK_EQ(zahl(Ketten, color::White, "inside"), 2);				// Koenig e8 steht davor
	CHECK_EQ(zahl(Rueckstand, color::White, "blocked"), 1);			// e4
	CHECK_EQ(zahl(Rueckstand, color::White, "blocked!"), 1);
	CHECK_EQ(zahl(Rueckstand, color::White, "stopped"), 1);			// d3: e5 beherrscht d4
	CHECK_EQ(zahl(Rueckstand, color::White, "backward-stopped-!blocked"), 1);
	CHECK_EQ(zahl(Hinter, color::White, "behind"), 1);				// c7 hinter c5
	CHECK_EQ(zahl(Hinter, color::White, "behind!"), 0);				// c6 waere unmittelbar
	CHECK_EQ(zahl(Hinter, color::White, "mirrored"), 2);				// a2 b2 gegen a7 b7
	CHECK_EQ(zahl(Hinter, color::White, "symmetrical"), 3);			// je eine auf a, b, c
}


TEST(PawnCount, gabel)
{
	CHECK_EQ(zahl(Gabel, color::White, "defended"), 2);	// c5 e5
	CHECK_EQ(zahl(Gabel, color::White, "defender"), 1);	// d4
	CHECK_EQ(zahl(Gabel, color::White, "chained(3)"), 3);
	CHECK_EQ(zahl(Gabel, color::White, "chained!(2)"), 0);
}


// Jede Spezifikation ergibt fuer Schwarz in der gespiegelten Stellung
// dasselbe wie fuer Weiss -- damit ist die Richtung "vorwaerts" fuer
// Schwarz ueberall mitgeprueft, nicht nur in den wenigen Faellen oben.
TEST(PawnCount, farbspiegel)
{
	char const* Stellungen[] = { Struktur, Ketten, Rueckstand, Hinter, Trippel, Gabel, Grund };
	char const* Specs[] =
	{
		"single!", "double", "uno!", "duo", "quart(4)", "consecutive",
		"isolated", "halfisolated", "connected", "integrated", "backward",
		"defended", "defender", "chained", "chained(3)",
		"passed", "candidate", "candidate!", "blocked", "blocked!", "stoppable",
		"stopped", "behind", "behind!", "advanced", "inside", "symmetrical", "mirrored",
		"forefront", "rear", "!forefront", "islands", "compounds", "files", "ranks",
		"bothsides", "oneside", "isolated-consecutive(3)", "backward-stopped-!blocked",
	};

	for (unsigned i = 0; i < sizeof(Stellungen)/sizeof(Stellungen[0]); ++i)
	{
		mstl::string gespiegelt = spiegel(Stellungen[i]);

		for (unsigned k = 0; k < sizeof(Specs)/sizeof(Specs[0]); ++k)
		{
			int w = zahl(Stellungen[i], color::White, Specs[k]);
			int b = zahl(gespiegelt, color::Black, Specs[k]);

			if (w != b)
				::fprintf(stderr, "    %s / %s: Weiss %d, Schwarz gespiegelt %d\n",
							Stellungen[i], Specs[k], w, b);

			CHECK_EQ(b, w);
			CHECK(w >= 0);
		}
	}
}


TEST(PawnCount, beispiel_der_hilfe)
{
	// isolierte Trippelbauern auf verbundenen Feldern: g2 g3 g4
	CHECK_EQ(zahl(Trippel, color::White, "isolated-consecutive(3)"), 3);
	CHECK_EQ(zahl(Trippel, color::White, "isolated-triple-compounds(3)"), 1);
	CHECK_EQ(zahl(Trippel, color::Black, "isolated-consecutive(3)"), 0);
}


TEST(PawnCount, lesefehler)
{
	CHECK_EQ(fehler("bogus"), cql::error::Invalid_Pawn_Attribute);
	CHECK_EQ(fehler("chained!"), cql::error::Invalid_Pawn_Attribute);		// "!" nur mit (n)
	CHECK_EQ(fehler("triple(9)"), cql::error::Integer_Out_Of_Range);
	CHECK_EQ(fehler("quart(3)"), cql::error::Integer_Out_Of_Range);		// 4 <= n <= 8
	CHECK_EQ(fehler("islands-double"), cql::error::Invalid_Pawn_Attribute);	// Zaehlweise zuletzt
	CHECK_EQ(fehler("!islands"), cql::error::Invalid_Pawn_Attribute);
	CHECK_EQ(fehler("isolated!"), cql::error::Invalid_Pawn_Attribute);
	CHECK_EQ(fehler("double(2"), cql::error::Invalid_Pawn_Attribute);		// double kennt kein (n)
	CHECK_EQ(fehler("double!-forefront-duo"), cql::error::No_Error);
}

// vi:set ts=3 sw=3:
