# ======================================================================
# Author : $Author$
# Version: $Revision: 1524 $
# Date   : $Date: 2018-09-17 13:27:59 +0000 (Mon, 17 Sep 2018) $
# Url    : $URL$
# ======================================================================

# ======================================================================
#    _/|            __
#   // o\         /    )           ,        /    /
#   || ._)    ----\---------__----------__-/----/__-
#   //__\          \      /   '  /    /   /    /   )
#   )___(     _(____/____(___ __/____(___/____(___/_
# ======================================================================

# ======================================================================
# Copyright: (C) 2009-2013 Gregor Cramer
# ======================================================================

# ======================================================================
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
# ======================================================================

::util::source log-dialog

namespace eval log {
namespace eval mc {

set LogTitle		"Log"
set Warning			"Warning"
set Error			"Error"
set Information	"Info"

}


array set colors {
	warning	darkgreen
	error		darkred
	info		log,foreground
}

variable Log .application.log


proc warning {args}	{ Print Warning 1 {*}$args }
proc error {args}		{ Print Error 1 {*}$args }
proc info {args}		{ Print Information 0 {*}$args }
proc state {args}		{ Print Error 1 {*}$args }


proc newline {} {
	variable Log

	if {[winfo exists $Log]} {
		set t $Log.top.text
		$t insert end \n
		$t yview moveto 1.0
	}
}


proc open {callee {show 1}} {
	variable Priv
	variable Log

	if {![winfo exists $Log]} { Open }
	if {[incr Priv(open)] > 1} { return }

	set Priv(callee) $callee
	set Priv(show) $show
	set Priv(delay) 0
	set Priv(force) 0
	set Priv(newline) 1
	set t $Log.top.text

	if {!$Priv(empty) && [$t count -chars 1.0 2.0] > 1} {
		$t insert end "\n"
		$t yview moveto 1.0
	}

	set Priv(empty) 1
}


proc close {} {
	variable Priv
	variable Log

	if {[incr Priv(open) -1] > 0} { return }

	if {$Priv(newline)} {
		$Log.top.text delete end-1c
	}

	if {$Priv(hide)} {
		set Priv(hide) 0
		set Priv(delay) 0
	} elseif {$Priv(delay)} {
		set Priv(delay) 0
		if {$Priv(force)} {
			set Priv(force) 0
			Show
		}
	}

	update idletasks
	$Log.top.text yview moveto 1.0
	set Priv(callee) ""
}


proc show {{force 0}} {
	variable Priv
	variable Log

	if {![winfo exists $Log]} { Open }

	set Priv(show) 1
	set Priv(delay) 0

	if {![string is boolean -strict $force]} { set force 1 }
	if {$force} { set Priv(suppress) 0 }
	if {!$Priv(suppress)} { Show }
}


proc delay {{flag 1}} {
	set [namespace current]::Priv(delay) $flag
}


proc hide {{flag 1}} {
	set [namespace current]::Priv(hide) $flag
}


proc suppress {{flag 1}} {
	set [namespace current]::Priv(suppress) $flag
}


proc exists	{} { return [winfo exists $Log] }


proc finishLayout {} {
	::widget::dialogButtonSetIcons [set [namespace current]::Log]
}


proc Show {} {
	variable Priv
	variable Log

	if {$Priv(delay)} { return }

	update idletasks

	# Seit 26.12.06-b10 ein Reiter im Hauptfenster; nur vor dessen Aufbau
	# (Fehler beim Laden) bleibt es ein Fenster.
	if {[winfo exists .application.nb]} {
		::application::embedDialog $Log \
			-titlecmd [list set [namespace current]::mc::LogTitle] \
			-closecmd [namespace code Close] \
			;
		focus $Log.close
		return
	}

	if {$Priv(transient)} {
		wm transient $Log .application
		set Priv(transient) 0
	}

	switch [wm state $Log] {
		withdrawn - iconic - icon {
			if {$Priv(center)} {
				raise $Log
				::util::place $Log -parent .application -position center
				focus $Log
				set Priv(center) 0
			}
			wm deiconify $Log
		}
	
		default {
			::widget::dialogRaise $Log
		}
	}

	focus $Log.close
}


proc Print {type show args} {
	variable Priv
	variable Log

	switch [llength $args] {
		1 {
			set msg [lindex $args 0]
		}
		2 {
			open [lindex $args 0] 0
			set msg [lindex $args 1]
		}
		default {
			set msg $args
		}
	}

	switch $type {
		Warning - Error {
			set Priv(force) 1
			if {$show || $Priv(show)} {
				after 1 [namespace code Show]
				set Priv(show) 0
			}
		}
	}

	if {![winfo exists $Log]} { Open }

	set t $Log.top.text
	if {[$t count -chars 1.0 2.0] > 1} { $t insert end "\n" }

	if {[string length $Priv(callee)]} {
		$t insert end "\[$Priv(callee)\] " Callee
	}

	if {[string range $msg 0 0] eq "\{"} {
		foreach entry $msg {
			set tag {}
			lassign $entry m tag
			$t insert end $m {*}$tag $type
		}
	} else {
		$t insert end $msg $type
	}

	$t yview moveto 1.0
	set Priv(newline) 0
	set Priv(empty) 0
}


proc Clear {} {
	variable Priv
	variable Log

	set t $Log.top.text
	$t delete 1.0 end
}


proc Visibility {state} {
	set [namespace current]::Priv(visibility) $state
}


proc SetTitle {} {
	variable Log
	if {[winfo toplevel $Log] ne $Log} { return }
	wm title $Log "$::scidc::app - $mc::LogTitle"
}


# Schliessen versteckt nur, der Inhalt bleibt fuer das naechste Zeigen.
proc Close {} {
	variable Log

	if {[::application::isEmbeddedDialog $Log]} {
		::application::releaseDialog $Log
	} elseif {[winfo toplevel $Log] eq $Log} {
		wm withdraw $Log
	}
}


proc ConfigureColors {} {
	variable Log
	variable colors

	if {![winfo exists $Log]} return
	set bg [::colors::lookup log,background]
	$Log configure -background $bg
	$Log.top configure -background $bg
	set t $Log.top.text
	$t configure \
		-background $bg \
		-foreground [::colors::lookup log,foreground]
	$t tag configure Warning   -foreground [::colors::lookup $colors(warning)]
	$t tag configure Error     -foreground [::colors::lookup $colors(error)]
	$t tag configure Info      -foreground [::colors::lookup $colors(info)]
	$t tag configure Callee    -foreground [::colors::lookup log,callee:foreground]
	$t tag configure hyperlink -underline on -foreground [::colors::lookup log,link:foreground]
	$t tag configure link      -foreground [::colors::lookup log,link:foreground]
	if {[winfo exists $Log.__buttons]} {
		$Log.__buttons configure -background $bg
		foreach w [winfo children $Log.__buttons] {
			if {[winfo class $w] eq "Frame"} { $w configure -background $bg }
		}
	}
}


proc Open {} {
	variable Priv
	variable Log
	variable colors

	tk::toplevel $Log -class $::scidc::app
	wm withdraw $Log
	wm protocol $Log WM_DELETE_WINDOW [list wm withdraw $Log]
	set top [tk::frame $Log.top]
	pack $top -fill both -expand yes -padx $::theme::padx -pady $::theme::pady
	set log [tk::text $top.text \
		-wrap none \
		-state readonly \
		-height 10 \
		-width 70 \
		-takefocus 0 \
		-yscrollcommand [list $top.ybar set] \
		-xscrollcommand [list $top.xbar set] \
		-tabs {2c 15c} \
	]
	bind $log <Visibility> [namespace code { Visibility %s }]
	ttk::scrollbar $top.ybar -command [list $log yview] -takefocus 0 -orient vertical
	ttk::scrollbar $top.xbar -command [list $log xview] -takefocus 0 -orient horizontal
	grid $top.text -row 0 -column 0 -sticky nsew
	grid $top.xbar -row 1 -column 0 -sticky nsew
	grid $top.ybar -row 0 -column 1 -sticky nsew
	grid rowconfigure $top 0 -weight 1
	grid columnconfigure $top 0 -weight 1
	ConfigureColors
	widget::dialogButtons $Log {clear close} -default close -icons no
	$Log.close configure -command [namespace code Close]
	$Log.clear configure -command [namespace code Clear]
	bind $Log <<LanguageChanged>> [namespace code SetTitle]
	bind $Log <<ThemeChanged>> [namespace code ConfigureColors]
	SetTitle
	# ohne -setgrid: als Reiter rastete der Text sonst das Hauptfenster
	# auf Zeichenzellen
	wm minsize $Log 300 120
	set Priv(visibility) VisibilityFullyObscured
	set Priv(show) 0
	set Priv(force) 0
	set Priv(delay) 0
	set Priv(hide) 0
	set Priv(suppress) 0
	set Priv(center) 1
	set Priv(newline) 1
	set Priv(empty) 0
	set Priv(open) 0
	set Priv(transient) [expr {[tk windowingsystem] ne "win32"}]
}

} ;# namespace log

# vi:set ts=3 sw=3:
