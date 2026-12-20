// ======================================================================
// Zeichensatzerkennung: uchardet 0.0.8 hinter TclCharsetDetector.
//
// Seit 26.12.20-b16 ersetzt uchardet die universalchardet-Kopie von 2012.
// Gemessen beim Tausch (28 Probetexte, alte gegen neue Bibliothek): die
// alte hielt tschechische, polnische, ungarische und tuerkische Texte in
// cp1250/iso8859-2/cp1254 fuer iso8859-1 -- die Namen einer SI4-Datenbank
// aus diesen Laendern standen dann als Zeichensalat da. Diese Faelle sind
// hier festgehalten; an der alten Bibliothek fielen sie durch (die Klasse
// TclCharsetDetector gab es dort nicht, die Gegenprobe lief mit einem
// eigenen Pruefprogramm gegen beide .a).
//
// Dazu die Abbildung auf Tcl-Namen: jedes Ziel muss eine Kodierung sein,
// die Tcl 9 kennt, sonst scheitert sys::utf8::Codec erst beim Lesen.
// ======================================================================

#include "t_assert.h"

#include "TclCharsetDetector.h"

#include "m_string.h"

#include <string.h>

namespace {

struct Probe : public TclCharsetDetector
{
	mstl::string found;
	void ReportEncoding(char const* charset) override { found = charset; }
};

mstl::string
detect(char const* bytes)
{
	Probe p;
	p.HandleData(bytes, strlen(bytes));
	p.DataEnd();
	return p.found;
}

// Ergebnis von [encoding names] unter Tcl 9.0.4, soweit hier gebraucht
char const* const TclNames[] =
{
	"ascii", "big5", "cp1250", "cp1251", "cp1252", "cp1253", "cp1255", "cp1256",
	"cp1257", "cp1258", "cp852", "cp855", "cp865", "cp866", "euc-jp", "euc-kr",
	"gb2312", "iso2022", "iso2022-jp", "iso2022-kr", "iso8859-1", "iso8859-10",
	"iso8859-11", "iso8859-13", "iso8859-15", "iso8859-16", "iso8859-2",
	"iso8859-3", "iso8859-4", "iso8859-5", "iso8859-6", "iso8859-7", "iso8859-8",
	"iso8859-9", "koi8-r", "macCentEuro", "macCyrillic", "shiftjis", "tis-620",
	"utf-16", "utf-32", "utf-8",
};

bool
isTclName(char const* name)
{
	for (char const* n : TclNames)
	{
		if (strcmp(n, name) == 0)
			return true;
	}
	return false;
}

} // namespace


TEST(Chardet, utf8)
{
	CHECK_EQ(detect("[White \"M\xc3\xbcller, J\xc3\xbcrgen\"] {\xc3\x9c" "berraschend sch\xc3\xb6n}"),
				mstl::string("utf-8"));
}

TEST(Chardet, pure_ascii_is_not_reported)
{
	// wie die alte Kopie; ConvertPastedText faellt dann auf iso8859-1 zurueck
	CHECK_EQ(detect("[Event \"World Championship\"] 1. e4 e5 *"), mstl::string());
}

TEST(Chardet, german_latin1)
{
	CHECK_EQ(detect("[Site \"M\xfcnchen\"] [White \"M\xfcller, J\xfcrgen\"] [Black \"Gro\xdf, B\xe4rbel\"] "
						 "{\xdc" "berraschend sch\xf6ne Er\xf6" "ffnung, Wei\xdf spielt \xe4u\xdf" "erst pr\xe4zise}"),
				mstl::string("iso8859-1"));
}

TEST(Chardet, polish_cp1250)
{
	// alte Kopie: iso8859-1
	CHECK_EQ(detect("[Event \"Mistrzostwa Polski\"] [White \"Wojtaszek, Rados\xb3" "aw\"] "
						 "{Gra by\xb3" "a za\xbf" "arta, bia\xb3" "e zdoby\xb3y przewag\xea \xbf\xf3\xb3t\xb9}"),
				mstl::string("cp1250"));
}

TEST(Chardet, hungarian_iso8859_2)
{
	// alte Kopie: iso8859-1
	CHECK_EQ(detect("[Event \"Magyar bajnoks\xe1g\"] [White \"L\xe9k\xf3, P\xe9ter\"] [Black \"Polg\xe1r, Judit\"] "
						 "{Er\xf5s l\xe9p\xe9s, fekete hossz\xfa ideig gondolkodik \xf5r\xfclt}"),
				mstl::string("iso8859-2"));
}

TEST(Chardet, turkish_cp1254_as_iso8859_9)
{
	// alte Kopie: iso8859-1; cp1254 und iso8859-9 decken sich in diesen Zeichen
	CHECK_EQ(detect("[Event \"T\xfcrkiye \xde" "ampiyonas\xfd\"] [White \"\xde" "ahin, G\xf6khan\"] "
						 "[Black \"\xc7" "elik, \xddsmail\"] {G\xfczel bir hamle, siyah a\xf0\xfdr d\xfc\xfe\xfcn\xfcyor}"),
				mstl::string("iso8859-9"));
}

TEST(Chardet, russian_cp1251)
{
	CHECK_EQ(detect("[White \"\xca\xe0\xf0\xef\xee\xe2, \xc0\xed\xe0\xf2\xee\xeb\xe8\xe9\"] "
						 "{\xd1\xe8\xf6\xe8\xeb\xe8\xe0\xed\xf1\xea\xe0\xff \xe7\xe0\xf9\xe8\xf2\xe0, "
						 "\xee\xf7\xe5\xed\xfc \xee\xf1\xf2\xf0\xe0\xff \xef\xee\xe7\xe8\xf6\xe8\xff}"),
				mstl::string("cp1251"));
}

TEST(Chardet, every_target_is_a_tcl_encoding)
{
	char const* const Names[] =
	{
		"ASCII", "BIG5", "Big5", "EUC-JP", "EUC-KR", "GB18030", "GB2312", "HZ-GB-2312",
		"IBM852", "IBM855", "IBM865", "IBM866", "ISO-2022-CN", "ISO-2022-JP", "ISO-2022-KR",
		"ISO-8859-1", "ISO-8859-10", "ISO-8859-11", "ISO-8859-13", "ISO-8859-15",
		"ISO-8859-16", "ISO-8859-2", "ISO-8859-3", "ISO-8859-4", "ISO-8859-5", "ISO-8859-6",
		"ISO-8859-7", "ISO-8859-8", "ISO-8859-9", "KOI8-R", "MAC-CENTRALEUROPE",
		"MAC-CYRILLIC", "SHIFT_JIS", "TIS-620", "UTF-16", "UTF-32", "UTF-8",
		"WINDOWS-1250", "WINDOWS-1251", "WINDOWS-1252", "WINDOWS-1253", "WINDOWS-1255",
		"WINDOWS-1256", "WINDOWS-1257", "WINDOWS-1258",
	};

	for (char const* n : Names)
	{
		char const* tcl = TclCharsetDetector::tclName(n);
		CHECK(tcl != nullptr);
		if (tcl)
			CHECK(isTclName(tcl));
	}

	// Tcl kennt sie nicht -- nicht melden statt falsch melden
	CHECK(TclCharsetDetector::tclName("EUC-TW") == nullptr);
	CHECK(TclCharsetDetector::tclName("VISCII") == nullptr);
	CHECK(TclCharsetDetector::tclName(nullptr) == nullptr);
}

// vi:set ts=3 sw=3:
