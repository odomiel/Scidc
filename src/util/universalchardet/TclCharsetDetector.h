// ======================================================================
// Eigene Datei (Scidc), nicht Teil von uchardet.
//
// uchardet meldet Mozilla-Namen ("WINDOWS-1252", "ISO-8859-2"); Scidc
// braucht Tcl-Kodierungsnamen ("cp1252", "iso8859-2"), weil das Ergebnis
// direkt an sys::utf8::Codec geht. Die alte Kopie (universalchardet von
// 2012) hatte dafuer encodingNames.h im Fremdcode; seit 26.12.20-b16
// liegt die Abbildung hier, und uchardet bleibt unveraendert.
//
// Eine Kodierung, die Tcl nicht kennt (EUC-TW, VISCII), wird nicht
// gemeldet -- wie vorher eine nicht erkannte.
// ======================================================================

#ifndef TclCharsetDetector_h__
#define TclCharsetDetector_h__

#include "nscore.h"
#include "nsUniversalDetector.h"

class TclCharsetDetector : public nsUniversalDetector
{
public:

	TclCharsetDetector();

	// nullptr, wenn Tcl die Kodierung nicht kennt
	static char const* tclName(char const* uchardetName);

protected:

	virtual void ReportEncoding(char const* tclEncoding) = 0;

private:

	void Report(char const* charset) override;
};

#endif // TclCharsetDetector_h__

// vi:set ts=3 sw=3:
