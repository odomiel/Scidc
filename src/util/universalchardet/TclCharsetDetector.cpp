// ======================================================================
// Eigene Datei (Scidc), nicht Teil von uchardet -- siehe Kopf der .h.
// ======================================================================

#include "TclCharsetDetector.h"

#include <string.h>
#include <strings.h>

namespace {

struct Entry { char const* uchardet; char const* tcl; };

// Alle Namen, die uchardet 0.0.8 melden kann (aus den Quellen gelesen),
// rechts der Tcl-Name aus [encoding names]. GB18030 und HZ-GB-2312 auf
// gb2312 wie in der alten encodingNames.h: Tcl kennt beide nicht.
Entry const Table[] =
{
	{ "ASCII",             "ascii"       },
	{ "BIG5",              "big5"        },
	{ "EUC-JP",            "euc-jp"      },
	{ "EUC-KR",            "euc-kr"      },
	{ "GB18030",           "gb2312"      },
	{ "GB2312",            "gb2312"      },
	{ "HZ-GB-2312",        "gb2312"      },
	{ "IBM852",            "cp852"       },
	{ "IBM855",            "cp855"       },
	{ "IBM865",            "cp865"       },
	{ "IBM866",            "cp866"       },
	{ "ISO-2022-CN",       "iso2022"     },
	{ "ISO-2022-JP",       "iso2022-jp"  },
	{ "ISO-2022-KR",       "iso2022-kr"  },
	{ "ISO-8859-1",        "iso8859-1"   },
	{ "ISO-8859-2",        "iso8859-2"   },
	{ "ISO-8859-3",        "iso8859-3"   },
	{ "ISO-8859-4",        "iso8859-4"   },
	{ "ISO-8859-5",        "iso8859-5"   },
	{ "ISO-8859-6",        "iso8859-6"   },
	{ "ISO-8859-7",        "iso8859-7"   },
	{ "ISO-8859-8",        "iso8859-8"   },
	{ "ISO-8859-9",        "iso8859-9"   },
	{ "ISO-8859-10",       "iso8859-10"  },
	{ "ISO-8859-11",       "iso8859-11"  },
	{ "ISO-8859-13",       "iso8859-13"  },
	{ "ISO-8859-15",       "iso8859-15"  },
	{ "ISO-8859-16",       "iso8859-16"  },
	{ "KOI8-R",            "koi8-r"      },
	{ "MAC-CENTRALEUROPE", "macCentEuro" },
	{ "MAC-CYRILLIC",      "macCyrillic" },
	{ "SHIFT_JIS",         "shiftjis"    },
	{ "TIS-620",           "tis-620"     },
	{ "UTF-16",            "utf-16"      },
	{ "UTF-32",            "utf-32"      },
	{ "UTF-8",             "utf-8"       },
	{ "WINDOWS-1250",      "cp1250"      },
	{ "WINDOWS-1251",      "cp1251"      },
	{ "WINDOWS-1252",      "cp1252"      },
	{ "WINDOWS-1253",      "cp1253"      },
	{ "WINDOWS-1255",      "cp1255"      },
	{ "WINDOWS-1256",      "cp1256"      },
	{ "WINDOWS-1257",      "cp1257"      },
	{ "WINDOWS-1258",      "cp1258"      },
};

} // namespace


TclCharsetDetector::TclCharsetDetector() :nsUniversalDetector(NS_FILTER_ALL) {}


char const*
TclCharsetDetector::tclName(char const* name)
{
	if (name)
	{
		for (Entry const& e : Table)
		{
			if (strcasecmp(e.uchardet, name) == 0)
				return e.tcl;
		}
	}

	return nullptr;
}


// Reiner ASCII-Text wird nicht gemeldet: die alte Kopie tat es auch nicht,
// und die Nutzer bauen darauf -- ConvertPastedText (import.tcl) merkte sich
// sonst "ascii" fuer die naechste Einfuegung, und die brach dann an einem
// Umlaut ab. Die beiden SI3-Nutzer ueberspringen "ascii" ohnehin.
void
TclCharsetDetector::Report(char const* charset)
{
	char const* tcl = tclName(charset);

	if (tcl && strcmp(tcl, "ascii") != 0)
		ReportEncoding(tcl);
}

// vi:set ts=3 sw=3:
