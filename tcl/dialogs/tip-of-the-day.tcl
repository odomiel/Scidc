# ======================================================================
# Author : $Author: gcramer $
# Version: $Revision: 1485 $
# Date   : $Date: 2018-05-18 13:33:33 +0000 (Fri, 18 May 2018) $
# Url    : $URL: file:///svn/p/scidb/code/trunk/tcl/dialogs/tip-of-the-day.tcl $
# ======================================================================

# ======================================================================
#    _/|            __
#   // o\         /    )           ,        /    /
#   || ._)    ----\---------__----------__-/----/__-
#   //__\          \      /   '  /    /   /    /   )
#   )___(     _(____/____(___ __/____(___/____(___/_
# ======================================================================

# ======================================================================
# Copyright: (C) 2013-2018 Gregor Cramer
# ======================================================================

# ======================================================================
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
# ======================================================================

::util::source tip-of-the-day-dialog

# Der Tipp des Tages steht seit 26.12.05-b3 auf der Startseite
# (app-information.tcl). Das eigene Fenster samt seinen Anzeige-Einstellungen
# und den Motiv-Bildern ist in 26.12.05-b16 entfallen; geblieben ist, was die
# Startseite braucht: die Tipps aus Tip-of-the-Day.html lesen und reihum
# einen auswaehlen.

namespace eval tips {
namespace eval mc {

set TipOfTheDay			"Tip of the Day"
set FurtherInformation	"Further information"
set NextTip					"Next Tip"

} ;# namespace mc

# history: die schon gezeigten Tipps; aeltere Konfigurationen fuehren hier
# noch die Einstellungen des Fensters (WriteOptions raeumt sie weg).
array set Options {
	history {}
}


# Der Tipp fuer die Startseite, als HTML-Ausschnitt ohne Kopf und Rumpf.
# Gewaehlt wird einmal je Programmlauf; Options(history) merkt sich die
# gezeigten, damit der naechste Lauf einen neuen bringt. Mit next schaltet
# "Naechster Tipp" weiter. Liefert "", wenn es keinen Tipp gibt.
#
# Nach einem Sprachwechsel wird die Datei der neuen Sprache gelesen und
# derselbe Tipp gezeigt; fehlt er dort (de fuehrt einen mehr als en), der
# naechste.
proc startPageTip {{next 0}} {
	variable Priv

	if {[info exists Priv(requested)] && $Priv(requested) ne $::mc::langID} {
		unset Priv(lang)
	}
	Setup
	FindTips

	if {$next || ![info exists Priv(startpage)] || ![info exists Priv($Priv(startpage))]} {
		set number [FindNextTip]
		if {$number == -1} { return "" }
		set Priv(startpage) $number
	}

	return $Priv($Priv(startpage))
}


proc Setup {} {
	variable Priv

	if {![info exists Priv(lang)]} {
		set Priv(requested) $::mc::langID
		set Priv(lang) $::mc::langID
		set Priv(file) [file join $::scidc::dir::help $Priv(lang) Tip-of-the-Day.html]
		if {![file readable $Priv(file)]} {
			set Priv(lang) en
			set Priv(file) [file join $::scidc::dir::help en Tip-of-the-Day.html]
		}
		# Die Tipps der vorigen Sprache verwerfen -- sonst bliebe ein Tipp, den
		# die neue Datei nicht fuehrt, in der alten Sprache stehen.
		array unset Priv {[0-9][0-9][0-9]}
		set Priv(tips) {}
		set Priv(new-tips) {}
	}
}


proc FindNextTip {} {
	variable Options
	variable Priv

	if {[llength [FindTips]] == 0} {
		set Priv(new-tips) $Priv(tips)
		set Options(history) {}
	}

	if {[llength $Priv(new-tips)] == 0} {
		return -1
	}

	set number [lindex $Priv(new-tips) 0]
	set Priv(new-tips) [lreplace $Priv(new-tips) 0 0]

	if {$number ni $Options(history)} {
		lappend Options(history) $number
	}

	return $number
}


proc FindTips {} {
	variable Options
	variable Priv

	if {[llength $Priv(tips)] == 0} {
		set content ""
		catch {
			set fd [::open $Priv(file) r]
			chan configure $fd -encoding utf-8
			set content [read $fd]
			close $fd
		}

		set dest ""
		set number "000"
		set level 0

		foreach line [split $content \n] {
			if {[string index $line 0] ne "#"} {
				if {[string match {<TIP number="???" level="?">*} $line]} {
					set number [string range $line 13 15]
					set level [string index $line 25]
					set tip "<div class='body'>\n"
					set dest tip
				} elseif {[string match {</TIP>*} $line]} {
					append tip "</div>\n"
					set Priv($number) $tip
					lappend section($level) $number
					set dest ""
				} elseif {[string length $dest]} {
					append $dest $line \n
				}
			}
		}

		foreach level [lsort -integer [array names section]] {
			foreach number $section($level) {
				lappend Priv(tips) $number
				if {$number ni $Options(history)} {
					lappend Priv(new-tips) $number
				}
			}
		}
	}

	return $Priv(new-tips)
}


proc WriteOptions {chan} {
	variable Options

	foreach key [array names Options] {
		if {$key ne "history"} { unset Options($key) }
	}
	::options::writeItem $chan [namespace current]::Options
}

::options::hookWriter [namespace current]::WriteOptions

} ;# namespace tips

# vi:set ts=3 sw=3:
