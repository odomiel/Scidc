// ======================================================================
// db::Guess -- die Stellungsbewertung der Zugerratung (db_guess_eval.cpp,
// uebernommen aus Crafty 22.8).
//
// Die Bewertung ist privat und wird hier ueber "#define private public"
// erreicht; die Klasse wird dadurch nicht anders angelegt.
//
// Zwei Pruefungen:
//   * Spiegelung: eine Stellung und ihr Gegenstueck mit vertauschten
//     Farben muessen entgegengesetzt gleich bewertet werden (evaluate
//     rechnet aus Sicht von Weiss). Ein Fehler, der nur eine Farbe trifft, faellt so auf.
//   * Koenigsschutz (evaluateKingsFyle): ein Bauer, der vor dem Koenig
//     einen Schritt vorgerueckt ist, ist eine Schwaeche, zwei Schritte
//     sind zwei. Bis 26.12.09-b3 fragte die Bewertung den Rang 6 statt 3
//     ab (EpRank[side] statt EpRank[opponent]) -- g3 zaehlte wie g4.
// ======================================================================

#include "t_assert.h"

#include "db_board.h"
#include "db_common.h"

#include "m_string.h"

#define private public
#include "db_guess.h"
#undef private

#include <ctype.h>
#include <stdio.h>

using namespace db;

namespace {

Board fromFen(char const* fen)
{
	Board board;
	board.setup(fen, variant::Normal);
	return board;
}


// Farben tauschen: Reihen umkehren, Gross-/Kleinschreibung tauschen,
// ziehende Seite und Rochaderechte tauschen, En-passant-Feld spiegeln.
mstl::string mirror(char const* fen)
{
	mstl::string f(fen);
	mstl::string rows[8];
	unsigned row = 0;
	unsigned i = 0;

	for ( ; i < f.size() && f[i] != ' '; ++i)
	{
		if (f[i] == '/')
			++row;
		else
			rows[row] += char(isupper(f[i]) ? tolower(f[i]) : toupper(f[i]));
	}

	mstl::string result;

	for (int r = 7; r >= 0; --r)
	{
		result += rows[r];
		if (r)
			result += '/';
	}

	mstl::string rest(f.substr(i + 1));
	char stm = rest[0] == 'w' ? 'b' : 'w';
	result += ' ';
	result += stm;

	mstl::string::size_type sp = rest.find(' ', 2);
	mstl::string castling(rest.substr(2, sp - 2));
	mstl::string swapped;

	for (unsigned k = 0; k < castling.size(); ++k)
	{
		char c = castling[k];
		swapped += char(c == '-' ? c : (isupper(c) ? tolower(c) : toupper(c)));
	}

	result += ' ';
	result += swapped;

	mstl::string tail(rest.substr(sp + 1));

	if (tail[0] != '-')
		tail[1] = char('1' + ('8' - tail[1]));

	result += ' ';
	result += tail;
	return result;
}


int evaluate(char const* fen)
{
	Guess guess(fromFen(fen), variant::Normal, 0);
	guess.preEvaluate();
	return guess.evaluate(-100000, 100000);
}


int kingsFyleDefects(char const* fen, color::ID side, int fyle)
{
	Guess guess(fromFen(fen), variant::Normal, 0);
	guess.preEvaluate();
	return guess.evaluateKingsFyle(side, fyle);
}

} // namespace


TEST(GuessEval, mirror_helper)
{
	CHECK_EQ(mirror("6k1/5p1p/6p1/8/8/6P1/5P1P/6K1 w - - 0 1"),
				mstl::string("6k1/5p1p/6p1/8/8/6P1/5P1P/6K1 b - - 0 1"));
	CHECK_EQ(mirror("r3k2r/8/8/3pP3/8/8/8/R3K2R w KQq d6 0 1"),
				mstl::string("r3k2r/8/8/8/3Pp3/8/8/R3K2R b kqQ d3 0 1"));
}


TEST(GuessEval, mirrored_positions_score_alike)
{
	static char const* const Fens[] =
	{
		// Bauernendspiele mit genau einem Bauern -- der Zweig in
		// evaluatePassedPawnRaces mit der zweiten Marke "XXX ok?"
		"8/8/4K3/8/4P3/8/8/4k3 w - - 0 1",
		"8/8/4K3/8/4P3/8/8/4k3 b - - 0 1",
		"8/8/8/3K4/4P3/8/8/4k3 w - - 0 1",
		"8/8/3K4/8/4P3/8/8/5k2 b - - 0 1",
		"8/4k3/8/4K3/4P3/8/8/8 w - - 0 1",
		"8/8/2K5/2P5/8/8/8/6k1 b - - 0 1",
		"8/8/8/2K5/2P5/8/8/6k1 w - - 0 1",
		"8/8/6K1/7P/8/8/8/2k5 w - - 0 1",
		"8/8/1K6/P7/8/8/8/5k2 b - - 0 1",
		// Koenig genau eine Reihe vor dem Bauern, gegnerischer Koenig weit
		"k7/8/8/4K3/4P3/8/8/8 w - - 0 1",
		"k7/8/8/4K3/4P3/8/8/8 b - - 0 1",
		// Koenig auf dem 6. Rang, eine Reihe vor dem Bauern
		"k7/8/4K3/4P3/8/8/8/8 w - - 0 1",
		"k7/8/4K3/4P3/8/8/8/8 b - - 0 1",
		// Koenig zwei Reihen vor dem Bauern
		"k7/8/8/4K3/8/4P3/8/8 w - - 0 1",
		// Koenigsschutz und gewoehnliche Stellungen
		"6k1/5ppp/8/8/8/6P1/5P1P/6K1 w - - 0 1",
		"r1bqkb1r/pppp1ppp/2n2n2/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R w KQkq - 4 4",
		"r2q1rk1/pp2bppp/2n1pn2/3p4/3P4/2NBPN2/PP3PPP/R2Q1RK1 b - - 0 10",
	};

	for (unsigned i = 0; i < U_NUMBER_OF(Fens); ++i)
	{
		mstl::string m(mirror(Fens[i]));
		// evaluate() rechnet aus Sicht von Weiss; das Gegenstueck muss also
		// den negierten Wert ergeben. Eine Abweichung von 1 ist Rundung
		// (ganzzahlige Division negativer Teilwerte), kein Farbfehler.
		int a = evaluate(Fens[i]);
		int b = evaluate(m);

		if (a + b < -1 || a + b > 1)
			fprintf(stderr, "  %s -> %d\n  %s -> %d\n", Fens[i], a, m.c_str(), b);

		CHECK(a + b >= -1 && a + b <= 1);
	}
}


TEST(GuessEval, pawn_one_step_ahead_of_king_is_one_defect)
{
	// Weiss: Koenig g1, Bauer auf g2 / g3 / g4; Schwarz spiegelbildlich.
	int w2 = kingsFyleDefects("6k1/5p1p/6p1/8/8/8/5PPP/6K1 w - - 0 1", color::White, sq::FyleG);
	int w3 = kingsFyleDefects("6k1/5p1p/6p1/8/8/6P1/5P1P/6K1 w - - 0 1", color::White, sq::FyleG);
	int w4 = kingsFyleDefects("6k1/5p1p/6p1/8/6P1/8/5P1P/6K1 w - - 0 1", color::White, sq::FyleG);

	int b2 = kingsFyleDefects("6k1/5ppp/8/8/8/6P1/5P1P/6K1 b - - 0 1", color::Black, sq::FyleG);
	int b3 = kingsFyleDefects("6k1/5p1p/6p1/8/8/6P1/5P1P/6K1 b - - 0 1", color::Black, sq::FyleG);
	int b4 = kingsFyleDefects("6k1/5p1p/8/6p1/8/6P1/5P1P/6K1 b - - 0 1", color::Black, sq::FyleG);

	if (!(w2 < w3 && w3 < w4) || !(b2 < b3 && b3 < b4))
		fprintf(stderr, "  weiss g2/g3/g4: %d %d %d, schwarz g7/g6/g5: %d %d %d\n", w2, w3, w4, b2, b3, b4);

	CHECK(w2 < w3);
	CHECK(w3 < w4);
	CHECK(b2 < b3);
	CHECK(b3 < b4);
}


TEST(GuessEval, pawn_structure_reaches_the_evaluation)
{
	// Bis 26.12.09-b3 schrieb evaluatePawns() ueber m_pawnData, bevor
	// evaluate() m_pawnData auf den neuen Tabelleneintrag setzte -- die
	// Befunde landeten im vorigen Eintrag. Ein einzelner Bauer war danach
	// weder als vorhanden ("all") noch als Freibauer bekannt.
	Board board(fromFen("k7/8/8/4K3/4P3/8/8/8 w - - 0 1"));
	Guess guess(board, variant::Normal, 0);
	guess.preEvaluate();
	guess.evaluate(-100000, 100000);

	CHECK_EQ(int(guess.m_pawnData->eval[color::White].all), 1 << sq::FyleE);
	CHECK_EQ(int(guess.m_pawnData->eval[color::White].passedPawn), 1 << sq::FyleE);
	CHECK_EQ(int(guess.m_pawnData->eval[color::Black].passedPawn), 0);
}


TEST(GuessEval, pawn_race_is_symmetric)
{
	// evaluatePassedPawnRaces() mit genau einem Bauern: bis 26.12.09-b3
	// mischte der Zweig absolute und gespiegelte Raenge. Koenig auf dem
	// 6. Rang vor dem Bauern: fuer Weiss "Umwandlung", fuer das schwarze
	// Spiegelbild nichts.
	static char const* const Fens[] =
	{
		"k7/8/4K3/4P3/8/8/8/8 w - - 0 1",
		"k7/8/8/4K3/8/4P3/8/8 w - - 0 1",
		"k7/8/8/4K3/4P3/8/8/8 w - - 0 1",
		"8/8/1K6/1P6/8/8/8/6k1 b - - 0 1",
	};

	for (unsigned i = 0; i < U_NUMBER_OF(Fens); ++i)
	{
		mstl::string m(mirror(Fens[i]));
		Guess a(fromFen(Fens[i]), variant::Normal, 0);
		Guess b(fromFen(m), variant::Normal, 0);
		a.preEvaluate();
		b.preEvaluate();
		a.evaluate(-100000, 100000);
		b.evaluate(-100000, 100000);
		int ra = a.evaluatePassedPawnRaces().endGame;
		int rb = b.evaluatePassedPawnRaces().endGame;

		if (ra != -rb)
			fprintf(stderr, "  %s -> %d\n  %s -> %d\n", Fens[i], ra, m.c_str(), rb);

		CHECK_EQ(ra, -rb);
	}

	// Koenig auf dem 6. Rang vor dem Bauern ist eine Umwandlung
	Guess six(fromFen(Fens[0]), variant::Normal, 0);
	six.preEvaluate();
	six.evaluate(-100000, 100000);
	CHECK(six.evaluatePassedPawnRaces().endGame > 0);
}
