// ======================================================================
// Author : Mirik
// ======================================================================

// ======================================================================
// CQL-Transformationen (seit 26.12.12-b5): :flip..., :shift..., :flipcolor.
//
// Eine Positionsliste mit Transformationsschluesseln wird je Transformation
// erneut eingelesen; waehrend des Einlesens steht die Transformation hier im
// Kontext, und jede Figurenangabe wird beim Lesen umgerechnet. So erreicht
// die Transformation jede Figurenangabe -- auch die in :ray, :attackcount,
// :moveto, :pawncount oder in enthaltenen Positionslisten --, ohne dass jede
// Pruefklasse eine eigene Umrechnung braucht.
//
// Reihenfolge einer Transformation: Spiegelung/Drehung (diedrisch), dann
// waagerechte und senkrechte Verschiebung, dann Farbwechsel (Spiegelung an
// der waagerechten Mittellinie und Tausch der Farben -- das Beispiel der
// Hilfe: [Rbp][a2,c2] wird zu [rBP][a7,c7]).
//
// Verschiebungen folgen der Randregel der Hilfe: ein Feld, das ueber den
// Rand geschoben wuerde, faellt weg, ein Feld am gegenueberliegenden Rand
// bleibt zusaetzlich stehen. Eine volle Feldermenge bleibt dadurch voll.
// ======================================================================

#ifndef _cql_transform_included
#define _cql_transform_included

#include "m_types.h"
#include "m_vector.h"

namespace cql {

struct Board;

namespace transform {

struct Transform
{
	Transform();

	bool isIdentity() const;

	uint64_t squares(uint64_t set) const;
	/// Ein einzelnes Feld ohne Randauffuellung; -1, wenn es vom Brett faellt
	int square(int sq) const;
	/// Nur Farbwechsel, keine Spiegelung oder Verschiebung
	bool isColorOnly() const;

	int8_t	dihedral;	// 0..7: Bit 0 Linien spiegeln, Bit 1 Reihen spiegeln,
								//       Bit 2 an der Hauptdiagonalen spiegeln (zuerst)
	int8_t	dx;			// -7..7, positiv nach rechts
	int8_t	dy;			// -7..7, positiv nach oben
	bool		color;
};

typedef mstl::vector<Transform> List;

// Alle Transformationen der Schluessel (Bits aus cql::transformation),
// ohne die identische
void enumerate(unsigned keywords, List& result);

// Einzelne Bausteine (fuer die Pruefreihe)
uint64_t dihedral(uint64_t set, unsigned index);
uint64_t shiftHorizontal(uint64_t set, int dx);
uint64_t shiftVertical(uint64_t set, int dy);
uint64_t flipRanks(uint64_t set);

// --- Kontext beim Einlesen ----------------------------------------------

// Steht eine Transformation im Kontext?
bool active();

// Wechselt die Farbe (ungerade Zahl von Farbwechseln im Kontext)?
bool swapsColors();

// Figurenangabe im Kontext umrechnen
void apply(cql::Board& board);

// Feldermenge im Kontext umrechnen
uint64_t apply(uint64_t set);

// Einzelnes Feld im Kontext umrechnen (fuer :fen); -1, wenn es vom Brett
// faellt. Anders als bei Feldermengen fuellt eine Verschiebung den Rand
// nicht auf: eine Stellung hat je Figur genau ein Feld.
int applySquare(int sq);

// Enthaelt der Kontext nur Farbwechsel (dann behalten Rochaderechte und
// En-passant-Feld ihren Sinn)?
bool colorOnly();

// Transformation fuer die Dauer eines Blocks in den Kontext
class Scope
{
public:

	explicit Scope(Transform const& t);
	~Scope();

private:

	Scope(Scope const&);
	Scope& operator=(Scope const&);
};

// Kontext fuer die Dauer eines Blocks abschalten (zweites Argument von :inside)
class Suspend
{
public:

	Suspend();
	~Suspend();

private:

	Suspend(Suspend const&);
	Suspend& operator=(Suspend const&);

	List m_saved;
};

} // namespace transform
} // namespace cql

#endif // _cql_transform_included

// vi:set ts=3 sw=3:
