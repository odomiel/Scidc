# ======================================================================
# Author : $Author$
# Version: $Revision: 1519 $
# Date   : $Date: 2018-09-11 11:41:52 +0000 (Tue, 11 Sep 2018) $
# Url    : $URL$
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

# This implementation is adopted from BWidget/utils.tcl, but heavily
# modified.

# Due to centering problems on windows, see http://wiki.tcl.tk/20773

package provide place 2.0

namespace eval util {

proc place {path args} {
	set geometry [place::geometry $path {*}$args]
	lassign $geometry x y w h
	wm geometry $path "${x}${y}"
	return $geometry
}


namespace eval place {

variable mainWindow	.

variable PlaceList	{	"at" "center" "top-center" "left" "right"
								"above" "below" "above-or-below" "left-or-right" }


# Platziert wird auf dem Monitor, nicht auf dem Bildschirm. "winfo
# screenwidth" ist unter X11 die ganze Flaeche ueber alle Monitore (gemessen
# 26.12.09 mit zwei Monitoren nebeneinander: 3840x1080), und "winfo workarea"
# ist dort deren Vereinigung ohne Leisten (47 32 3793 1048). Bis 26.12.09-b7
# wurde ein Dialog ohne Elternfenster deshalb ueber die Naht der beiden
# Monitore zentriert, und Rand und Ausweichen rechneten mit 3840 Pixeln.
#
# Ebenfalls bis b7: ein auf das Elternfenster zentrierter Dialog lag um den
# Ursprung der Arbeitsflaeche versetzt (47 px rechts, 32 px tiefer) -- zu
# "winfo rootx" des Elternfensters, das schon absolut ist, wurde er noch
# einmal addiert.
#
# Alle Koordinaten hier sind absolut; die Flaeche (sx sy sw sh) ist der
# Monitor, geschnitten mit der Arbeitsflaeche (bei Popups der ganze Monitor).

proc monitors {path} {
	if {[catch { ::scidc::tk::wm monitors $path } list] || [llength $list] == 0} {
		set list [list [list 0 0 \
			[__place_winfo_orig screenwidth $path] [__place_winfo_orig screenheight $path] 1]]
	}
	return $list
}


# Der Monitor, der den Punkt enthaelt, sonst der naechstgelegene.
proc monitorAt {path x y} {
	set best {}
	set bestDist {}
	foreach m [monitors $path] {
		lassign $m mx my mw mh
		set dx [expr {$x < $mx ? $mx - $x : ($x >= $mx + $mw ? $x - $mx - $mw + 1 : 0)}]
		set dy [expr {$y < $my ? $my - $y : ($y >= $my + $mh ? $y - $my - $mh + 1 : 0)}]
		set dist [expr {$dx*$dx + $dy*$dy}]
		if {[llength $bestDist] == 0 || $dist < $bestDist} {
			set best [lrange $m 0 3]
			set bestDist $dist
		}
	}
	return $best
}


# Der Monitor eines Fensters: der seiner Mitte, solange es abgebildet ist;
# sonst der des Hauptfensters, sonst der des Mauszeigers.
proc monitorOf {path} {
	variable mainWindow

	foreach w [list $path $mainWindow .application] {
		if {[winfo exists $w] && [winfo ismapped $w]} {
			set x [expr {[winfo rootx $w] + [winfo width $w]/2}]
			set y [expr {[winfo rooty $w] + [winfo height $w]/2}]
			return [monitorAt $path $x $y]
		}
	}
	lassign [winfo pointerxy $path] x y
	if {$x < 0} { set x 0; set y 0 }
	return [monitorAt $path $x $y]
}


# Die nutzbare Flaeche des Monitors am Punkt: Monitor geschnitten mit der
# Arbeitsflaeche. Ohne Schnitt (Arbeitsflaeche unbekannt oder auf einem
# anderen Monitor) der ganze Monitor.
proc area {path x y {popup 0}} {
	lassign [monitorAt $path $x $y] mx my mw mh
	if {$popup} { return [list $mx $my $mw $mh] }
	lassign [winfo workarea $path] wx wy ww wh
	set x0 [expr {max($mx, $wx)}]
	set y0 [expr {max($my, $wy)}]
	set x1 [expr {min($mx + $mw, $wx + $ww)}]
	set y1 [expr {min($my + $mh, $wy + $wh)}]
	if {$x1 - $x0 < 1 || $y1 - $y0 < 1} { return [list $mx $my $mw $mh] }
	return [list $x0 $y0 [expr {$x1 - $x0}] [expr {$y1 - $y0}]]
}


proc Clamp {v size lo hi} {
	if {$v + $size > $hi} { set v [expr {$hi - $size}] }
	if {$v < $lo} { set v $lo }
	return $v
}


proc geometry {path args} {
	variable PlaceList
	variable mainWindow

	array set opts {
		-parent ""
		-position at
		-x 0 -y 0
		-width 0 -height 0
		-type normal
		-shift 0
	}
	array set opts $args

	update idletasks
	set w $opts(-width)
	set h $opts(-height)
	# This is not correct in every case, sometimes 'reqheight' is too large.
	# But sometimes 'height' is too small, and then we need 'reqheight'.
	# No way to find an optimal solution.
	if {$w <= 0} { set w [expr {max([winfo reqwidth  $path], [winfo width  $path])}] }
	if {$h <= 0} { set h [expr {max([winfo reqheight $path], [winfo height $path])}] }
	set isPopup 0
	set cls [winfo class $path]
	if {	$cls eq "Menu"
		|| $cls eq "OptionMenu"
		|| $opts(-type) eq "popup"
		|| [wm overrideredirect $path]} {
		set isPopup 1
	}
	set frameless [expr {$isPopup || $opts(-type) eq "frameless"}]

	set where $opts(-position)
	if {$where ni $PlaceList} {
		set last [lindex $PlaceList end]
		set list [lreplace $PlaceList end end]
		return -code error "bad position \"$where\": must be [join $list ", "], or $last"
	}

	if {$where eq "at"} {
		set err [catch { set x [expr {int($opts(-x))}]; set y [expr {int($opts(-y))}] }]
		if {$err} {
			return -code error "[namespace current]::geometry: incorrect position"
		}
		if {$isPopup} {
			lassign [area $path $x $y 1] sx sy sw sh
			set x [expr {max($x, $sx)}]
			set y [expr {max($y, $sy)}]
		}
		if {$x >= 0} { set x "+$x" }
		if {$y >= 0} { set y "+$y" }
		return [list $x $y $w $h]
	}

	set parent $opts(-parent)
	if {[string length $parent] && ![winfo exists $parent]} {
		return -code error "[namespace current]::geometry: \"$parent\" does not exist"
	}
	if {$frameless} {
		lassign {0 0 0 0} el er et eb
	} else {
		lassign [winfo extents $path] el er et eb
	}
	# Aussenmasse samt Rahmen: "wm geometry +x+y" setzt unter X11 die
	# aeussere Ecke.
	set W [expr {$w + $el + $er}]
	set H [expr {$h + $et + $eb}]

	if {[string length $parent]} {
		set px [expr {[winfo rootx $parent] + [winfo width  $parent]/2}]
		set py [expr {[winfo rooty $parent] + [winfo height $parent]/2}]
		lassign [area $path $px $py $isPopup] sx sy sw sh
	} else {
		lassign [monitorOf $mainWindow] mx my mw mh
		lassign [area $path [expr {$mx + $mw/2}] [expr {$my + $mh/2}] $isPopup] sx sy sw sh
	}
	set sx1 [expr {$sx + $sw}]
	set sy1 [expr {$sy + $sh}]

	switch $where {
		top-center - center {
			if {[string length $parent]} {
				set x0 [expr {[winfo rootx $parent] + ([winfo width  $parent] - $W)/2}]
				set y0 [expr {[winfo rooty $parent] + ([winfo height $parent] - $H)/2}]
			} else {
				set x0 [expr {$sx + ($sw - $W)/2}]
				set y0 [expr {$sy + ($sh - $H)/2}]
			}
			if {$where eq "top-center"} { set y0 [expr {$sy + $opts(-shift)}] }
			set x0 [Clamp $x0 $W $sx $sx1]
			set y0 [Clamp $y0 $H $sy $sy1]
		}
		default {
			if {[string length $parent] == 0} {
				set x0 $sx; set y0 $sy; set x1 $sx1; set y1 $sy1
			} else {
				set x0 [winfo rootx $parent]
				set y0 [winfo rooty $parent]
				set x1 [expr {$x0 + [winfo width  $parent]}]
				set y1 [expr {$y0 + [winfo height $parent]}]
				if {[winfo toplevel $parent] eq $parent} {
					lassign [winfo extents $parent] pl pr pt pb
					set x0 [expr {$x0 - $pl}]
					set x1 [expr {$x1 + $pr}]
					# bis 26.12.09-b5 "- $pr" (rechter Rand): ein Dialog "above"
					# ueberdeckte die Titelleiste des Elternfensters
					set y0 [expr {$y0 - $pt}]
					set y1 [expr {$y1 + $pb}]
				}
			}
			set offs $opts(-shift)
			if {$where eq "above-or-below"} {
				# die Seite mit mehr Platz
				if {[string length $parent] == 0 || $y0 - $sy >= $sy1 - $y1} {
					set where above
				} else {
					set where below
				}
			} elseif {$where eq "left-or-right"} {
				if {[string length $parent] == 0 || $x0 - $sx >= $sx1 - $x1} {
					set where left
				} else {
					set where right
				}
			}
			set fitsLeft  [expr {$x0 - $sx >= $W + $offs}]
			set fitsRight [expr {$x1 + $W + $offs <= $sx1}]
			set fitsAbove [expr {$y0 - $sy >= $H + $offs}]
			set fitsBelow [expr {$y1 + $H + $offs <= $sy1}]
			switch $where {
				left - right {
					set y0 [Clamp $y0 $H $sy $sy1]
					if {$where eq "left"} {
						# links, sonst rechts, sonst an den linken Rand
						if {$fitsLeft} {
							set x0 [expr {$x0 - $W - $offs}]
						} elseif {$fitsRight} {
							set x0 [expr {$x1 + $offs}]
						} else {
							set x0 $sx
						}
					} else {
						# rechts, sonst links, sonst an den rechten Rand
						if {$fitsRight} {
							set x0 [expr {$x1 + $offs}]
						} elseif {$fitsLeft} {
							set x0 [expr {$x0 - $W - $offs}]
						} else {
							set x0 [expr {max($sx, $sx1 - $W)}]
						}
					}
				}
				default {
					set x0 [Clamp $x0 $W $sx $sx1]
					if {$where eq "above"} {
						# oben, sonst unten, sonst an den oberen Rand
						if {$fitsAbove} {
							set y0 [expr {$y0 - $H - $offs}]
						} elseif {$fitsBelow} {
							set y0 [expr {$y1 + $offs}]
						} else {
							set y0 $sy
						}
					} else {
						# unten, sonst oben, sonst an den unteren Rand
						if {$fitsBelow} {
							set y0 [expr {$y1 + $offs}]
						} elseif {$fitsAbove} {
							set y0 [expr {$y0 - $H - $offs}]
						} else {
							set y0 [expr {max($sy, $sy1 - $H)}]
						}
					}
				}
			}
		}
	}

	if {[tk windowingsystem] eq "aqua"} {
		# Avoid the native menu bar which sits on top of everything.
		if {0 <= $y0 && $y0 < 22} { set y0 22 }
	}

	return [list "+$x0" "+$y0" $w $h]
}


proc position {path args} {
	lassign [geometry $path {*}$args] x y _ _
	wm geometry $path "${x}${y}"
}


proc size {path} {
	lassign [geometry $path {*}$args] _ _ w h
	wm geometry $path "${w}x${h}"
}


proc getWmFrameExtents {w} {
	return -code error "[namespace current]::getWmFrameExtents is not implemented"
}


proc getWmWorkArea {w} {
	return -code error "[namespace current]::getWmWorkArea is not implemented"
}

} ;# namespace place
} ;# namespace util


rename winfo __place_winfo_orig

proc winfo {args} {
	if {[llength $args] > 0} {
		set cmd [lindex $args 0]
		if {$cmd eq "extents"} {
			if {[llength $args] < 2} {
				return -code error "wrong # args: should be \"winfo extents window\""
			}
			set extents [::util::place::getWmFrameExtents [lindex $args 1]]
			if {[llength $extents] == 0} { set extents {6 6 30 6} }
			return $extents
		} elseif {[string match workarea* $cmd]} {
			variable util::place::mainWindow
			set window .
			lassign $args cmd window
			if {[winfo exists $mainWindow]} {
				set workarea [::util::place::getWmWorkArea $mainWindow]
			} else {
				set workarea [::util::place::getWmWorkArea $window]
			}
			if {[llength $workarea] == 0} {
				set w [__place_winfo_orig screenwidth $window]
				set h [__place_winfo_orig screenheight $window]
				if {$cmd eq "workarea"} { return [list 0 0 $w $h] }
				set x 0
				set y 0
			} else {
				if {$cmd eq "workarea"} { return $workarea }
				lassign $workarea x y w h
			}
			switch $cmd {
				workareawidth 	{ return $w }
				workareaheight	{ return $h }
				workareax		{ return $x }
				workareay		{ return $y }
			}
		}
	}

	return [uplevel 1 __place_winfo_orig $args]
}

# vi:set ts=3 sw=3:
