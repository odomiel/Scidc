# ======================================================================
# Author : $Author$
# Version: $Revision: 866 $
# Date   : $Date: 2013-07-03 16:27:30 +0000 (Wed, 03 Jul 2013) $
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

::util::source splash-screen

namespace eval splash {

proc open {} {
	variable Picture

	tk::toplevel .splash -class Scidc
	wm title .splash $::scidc::app
	wm attributes .splash -topmost
	catch { wm attributes .splash -type splash }
	tk::frame .splash.f -relief raised -borderwidth 1
	tk::canvas .splash.f.c -borderwidth 0 -width [image width $Picture] -height [image height $Picture]
	.splash.f.c create image 0 0 -image $Picture -anchor nw -tag picture
	ttk::label .splash.f.text -padding {1 0 0 0}
	pack .splash.f.c
	pack .splash.f.text -fill x
	pack .splash.f

	# avoid flickering
	wm withdraw .splash
	update idletasks
	
	switch [tk windowingsystem] {
		x11	{ ::scidc::tk::wm splash .splash }
		win32	{ wm overrideredirect .splash on }
		aqua	{ ::tk::unsupported::MacWindowStyle style .splash plainDBox {} }
	}

	::util::place .splash -position center
	wm deiconify .splash
	raise .splash
	update idletasks
	tkwait visibility .splash
	update idletasks
}


proc close {} {
	after 300 [namespace code { Close }]
}


proc print {msg} {
	.splash.f.text configure -text $msg

	if {[tk windowingsystem] eq "x11"} {
		variable Refresh 1

		if {$Refresh} {
			variable Picture
			# On Unix systems we need an image refresh (bug in Tk?)
			.splash.f.c itemconfigure picture -image $Picture
			set Refresh 0
		}
	}

	update idletasks
}


proc picture {} {
	return [set [namespace current]::Picture]
}


proc Close {} {
	variable Picture

	if {[winfo exists .splash]} {
		destroy .splash
	}

	after 1000 [list image delete $Picture]
}


set Picture [image create photo -data {
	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
	ZYMAAAAASUVORK5CYII=
}]

open

} ;# namespace splash

# vi:set ts=3 sw=3:
