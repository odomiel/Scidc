# ======================================================================
# Author : $Author$
# Version: $Revision: 1497 $
# Date   : $Date: 2018-07-08 13:09:06 +0000 (Sun, 08 Jul 2018) $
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
# Copyright: (C) 2009-2018 Gregor Cramer
# ======================================================================

# ======================================================================
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
# ======================================================================

::util::source info-dialog

catch { package require platform }

namespace eval info {
namespace eval mc {

set InfoTitle				"About %s"
set Info						"Info"
set About					"About"
set Contributions			"Contributions"
set License					"License"
set Dependencies			"Dependency Licenses"
set Localization			"Localization"
set Testing					"Testing"
set References				"References"
set System					"System"
set FontDesign				"chess font design"
set TruetypeFonts			"Truetype fonts"
set ChessPieceDesign		"chess piece design"
set BoardThemeDesign		"Board theme design"
set FlagsDesign			"Miniature flags design"
set IconDesign				"Icon design"
set ScidcDevelopment		"Scidc Development"
set AIAssistance			"AI-assisted Development"
set Development			"Scidb Development"
set DevelopmentOfUnCBV	"Development of unzipping CBV archives"
set Programming			"Programming"
set Head						"Head"
set AllOthers				"all others"
set TheMissingOnes		"the missing ones"

set Version					"Version"
set Distributed			"This program is distributed under the terms of the GNU General Public License."
set SpecialThanks			"Special thanks to %s for his terrific work. His effort is the basis for this application."

} ;# namespace mc


proc openDialog {parent} {
	set path [winfo toplevel $parent]
	if {$path ne "."} { set path "$path." }
	set dlg ${path}infoDialog

	if {[winfo exists $dlg]} {
		::widget::dialogRaise $dlg
	} else {
		tk::toplevel $dlg -class $::scidc::app
		wm iconname $dlg ""
		wm withdraw $dlg
		BuildDialog $dlg
		wm protocol $dlg WM_DELETE_WINDOW [list destroy $dlg]
		wm title $dlg [format [set [namespace current]::mc::InfoTitle] $::scidc::app]
		# seit 26.12.05-b4 ein Reiter im Hauptfenster statt eines Fensters
		::application::embedDialog $dlg -titlecmd [namespace code TabTitle]
	}

	focus $dlg.top.nb
}


proc TabTitle {} {
	return [format [set [namespace current]::mc::InfoTitle] $::scidc::app]
}


proc BuildDialog {dlg} {
	# Seit 26.12.06-b4 waechst der Inhalt mit dem Reiter im Hauptfenster;
	# 580x400 ist nur noch die erbetene Mindestgroesse der HTML-Seiten.
	::theme::configureBackground $dlg
	bind $dlg <<ThemeChanged>> [list ::theme::configureBackground $dlg]
	set top [ttk::frame $dlg.top]
	set nb [ttk::notebook $top.nb -takefocus 1]
	pack $top -fill both -expand yes
	pack $nb -padx $::theme::padx -pady $::theme::pady -fill both -expand yes
	set count 1

	foreach tab {About Contributions System License Dependencies} {
		set f [ttk::frame $nb.tab$tab]
		Build${tab}Frame $f
		$nb add $f -sticky nsew -padding $::theme::padding
		::widget::notebookTextvarHook $nb $f [namespace current]::mc::${tab}
		incr count
	}

	widget::dialogButtons $dlg close
	$dlg.close configure -command [list destroy $dlg]
	bind $dlg <Escape> [list $dlg.close invoke]
}


proc BuildAboutFrame {w} {
	::html $w.t \
		-imagecmd [namespace code GetImage] \
		-center yes \
		-fittowidth yes \
		-width 580 \
		-height 400 \
		-borderwidth 1 \
		-relief sunken \
		-doublebuffer no \
		-exportselection yes \
		;
	pack $w.t -fill both -expand yes

	bind [winfo toplevel $w] <FocusIn>	[list $w.t focusin]
	bind [winfo toplevel $w] <FocusOut>	[list $w.t focusout]

	$w.t handler node link [list [namespace current]::LinkHandler $w.t]
	$w.t handler node a    [namespace current]::A_NodeHandler

	$w.t onmouseover [list [namespace current]::MouseEnter $w.t]
	$w.t onmouseout  [list [namespace current]::MouseLeave $w.t]
	$w.t onmouseup1  [list [namespace current]::Mouse1Up $w.t]

	DisplayAbout $w.t
	bind $w.t <<LanguageChanged>> [namespace code [list DisplayAbout $w.t]]
}


proc DisplayAbout {w} {
	array set font [font actual TkTextFont]
	set fam $font(-family)

	if {[info exists ::colors::Scheme] && $::colors::Scheme eq "night"} {
		set tableColor #88aabb
		set accentColor #cc8844
	} else {
		set tableColor steelblue4
		set accentColor brown
	}

	$w parse "
		<link/>
		<table border='0' style='font-family: Final Frontier, $fam; font-size: 16pt;' color='$tableColor'>
			<tr>
				<td><img src='Scidb-Logo-128'/></td>
				<td width='30px'></td>
				<td align='center'>
					<font style='font-size: 48pt;'><font color='$accentColor'>S</font>cidc</font><br/>
					is a
					<font color='$accentColor'>C</font>hess
					<font color='$accentColor'>I</font>nformation
					<font color='$accentColor'>D</font>ata
					<font color='$accentColor'>B</font>ase
				<td>
			</tr>
		</table>
		<br/><br/>
		<font style='font-family: $fam; font-size: 12pt;'>
			$mc::Version $::scidc::version<br/>
			Copyright &#x00A9; 2008-2018 Gregor Cramer<br/>
			Copyright &#x00A9; 2026 Mirik<br/><br/>
$mc::Distributed<br/><br/>
		</font>
	"
}


proc GetImage {name} {
	variable Images

	set file [file join $::scidc::dir::images $name.png]
	if {[catch { set img [image create photo -file $file] }]} {
		set src $::help::icon::16x16::broken
		set img [image create photo -width [image width $src] -height [image height $src]]
		$img copy $src
	}
	lappend Images $img
	return $img
}


proc A_NodeHandler {node} {
	$node dynamic set link
}


proc LinkHandler {w node} {
	if {[info exists ::colors::Scheme] && $::colors::Scheme eq "night"} {
		set linkColor    #5894c9
		set visitedColor #9070a0
	} else {
		set linkColor    blue2
		set visitedColor purple
	}
	$w style -id user "
		:link    { color: $linkColor; text-decoration: none; }
		:visited { color: $visitedColor; text-decoration: none; }
		:hover   { text-decoration: underline; }
	"
}


proc MouseEnter {w nodes} {
	foreach node $nodes {
		set href [$node attribute -default {} href]
		if {[llength $href]} {
			$node dynamic set hover
			ttk::setCursor [$w drawable] link
		}
	}
}


proc MouseLeave {w nodes} {
	foreach node $nodes {
		set href [$node attribute -default {} href]
		if {[llength $href]} {
			$node dynamic clear hover
			ttk::setCursor [$w drawable] {}
		}
	}
}


proc Mouse1Up {w nodes} {
	foreach node $nodes {
		set href [$node attribute -default {} href]
		if {[llength $href]} {
			::web::open $w $href
			$node dynamic set visited
		}
	}
}


proc BuildContributionsFrame {w} {
	set css [::html::defaultCSS [::font::html::fixedFonts] [::font::html::textFonts]]

	append css {
		h1 {
			font-size:		110%;
			font-weight:	bold;
		}
		hr {
			border:			0;
			border-top:		solid 1px black;
			border-bottom:	transparent;
		}
		table {
			padding-top:		0.2em;
			padding-bottom:	0.5em;
		}
		div.box {
			background:			#fff8dc;
			border:				1px solid black;
			border-radius:		0.5em;
			margin-top:			1em;
			margin-bottom:		1em;
			margin-left:		0em;
			margin-right:		0em;
			padding-top:		0em;
			padding-bottom:	0em;
			padding-left:		1em;
			padding-right:		1em;
			overflow:			hidden;
		}
		:hover {
			text-decoration:	underline;
			background:			none;
		}
	}

	if {[info exists ::colors::Scheme] && $::colors::Scheme eq "night"} {
		set bg #2b2b2b
		append css {
			div.box {
				background:	#2c2f33;
				border:		1px solid #555555;
			}
			hr {
				border-top:	solid 1px #555555;
			}
		}
	} else {
		set bg lightgoldenrod
	}
	::html $w.t \
		-background $bg \
		-imagecmd [namespace code GetImage] \
		-center yes \
		-fittowidth yes \
		-width 580 \
		-height 400 \
		-borderwidth 1 \
		-relief sunken \
		-doublebuffer no \
		-exportselection yes \
		-css $css \
		;
	pack $w.t -fill both -expand yes

	bind [winfo toplevel $w] <FocusIn>	[list $w.t focusin]
	bind [winfo toplevel $w] <FocusOut>	[list $w.t focusout]

	$w.t handler node link [list [namespace current]::LinkHandler $w.t]
	$w.t handler node a    [namespace current]::A_NodeHandler

	$w.t onmouseover [list [namespace current]::MouseEnter $w.t]
	$w.t onmouseout  [list [namespace current]::MouseLeave $w.t]
	$w.t onmouseup1  [list [namespace current]::Mouse1Up $w.t]

	DisplayContributions $w.t
	bind $w.t <<LanguageChanged>> [namespace code [list DisplayContributions $w.t]]
}


proc DisplayContributions {w} {
	$w parse "
		<div class='box'>
			<h1>$mc::ScidcDevelopment</h1>
			<hr/>
			<p>[Name {Mirik}]</p>
		</div>
		<div class='box'>
			<h1>$mc::AIAssistance</h1>
			<hr/>
			<table border='0'>
				<tr>
					<td>[Name {Claude · Anthropic}]</td>
					<td>\u2000\u2000</td>
					<td>[Name {Mistral · Mistral AI}]</td>
				</tr>
			</table>
		</div>
		<div class='box'>
			<h1>$mc::Development</h1>
			<hr/>
			<p>[Name {Gregor Cramer}]</p>
		</div>
		<div class='box'>
			<h1>$mc::DevelopmentOfUnCBV</h1>
			<hr/>
			<p>[Name {Antoni Boucher}]</p>
		</div>
		<div class='box'>
			<h1>$mc::Localization</h1>
			<hr/>
			<table border='0'>
				<tr>
					<td>[Name {Lars Ekman}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[::encoding::languageName sv]</td>
				</tr>
				<tr>
					<td>[Name {Carlos Fernando González}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[::encoding::languageName es]</td>
				</tr>
				<tr>
					<td>[Name {Giovanni Ornaghi}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[::encoding::languageName it]</td>
				</tr>
				<tr>
					<td>[Name {Zoltán Tibenszky}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[::encoding::languageName hu]</td>
				</tr>
				<tr>
					<td>[Name {Juan Carlos Vásquez}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[::encoding::languageName es]</td>
				</tr>
				<tr>
					<td>[Name {Gregor Cramer}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[::encoding::languageName de], [::encoding::languageName en]</td>
				</tr>
			</table>
		</div>
		<div class='box'>
			<h1>$mc::Testing</h1>
			<hr/>
			<table border='0'>
				<tr>
					<td>[Name {Steven Atkinson}]</td>
					<td>\u2000\u2000</td>
					<td>[Name {Lars Ekman}]</td>
					<td>\u2000\u2000</td>
					<td>[Name {Zoltán Tibenszky}]</td>
				</tr>
				<tr>
					<td>[Name {Paolo Casaschi}]</td>
					<td>\u2000\u2000</td>
					<td>[Name {José Carlos Martins}]</td>
				</tr>
				<tr>
					<td>[Name {Gregor Cramer}]</td>
					<td>\u2000\u2000</td>
					<td>[Name {Giovanni Ornaghi}]</td>
				</tr>
			</table>
		</div>
		<div class='box'>
			<h1>TrueType $mc::FontDesign</h1>
			<hr/>
			<table border='0'>
				<tr><td colspan='2'>[Name {Armando Hernández Marroquín}]</td></tr>
				<tr><td>\u2001</td><td>Adventurer, Condal, Kingdom, Leipzig, Lucena, Magnetic,
											Marroquin, Maya, Mediaeval, Merida, Motif, Usual</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Gorgonian}]</td></tr>
				<tr><td>\u2001</td><td>Aquarium (GAquarium), Bookup (GBookup), Celtic (GCeltic),
											Chess7 (GChess7), ChessCube (GChessCube),
											Habsburg (GHabsburg), Military (GMilitary), Old Style
											(GOldStyle), Standard (GCMF)</td></tr>
				<tr><td>\u2001</td><td>[Url http://gorgonian.weebly.com/babaschess.html]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Eric Bentzen}]</td></tr>
				<tr><td>\u2001</td><td>Alpha, Berlin</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {David L. Brown}]</td></tr>
				<tr><td>\u2001</td><td>Good Companion</td></tr>
				<tr><td>\u2001</td><td>
					[Url http://www.bstephen.me.uk/downloads/8-good-companion-chess-fonts]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Alan Cowderoy}]</td></tr>
				<tr><td>\u2001</td><td>Traveller Standard</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Frank David}]</td></tr>
				<tr><td>\u2001</td><td>[Name {Chess Olé}]</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Matthieu Leschemelle}]</td></tr>
				<tr><td>\u2001</td><td>Cases</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Christian Poisson}]</td></tr>
				<tr><td>\u2001</td><td>Phoenix</td></tr>
				<tr><td>\u2001</td><td>
					[Url http://christian.poisson.free.fr/problemesis/police.html]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Alastair Scott}]</td></tr>
				<tr><td>\u2001</td><td>Cheq</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Christoph Wirth}]</td></tr>
				<tr><td>\u2001</td><td>Smart Regular</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.enpassant.dk/chess/fonteng.htm]</td></tr>
				<tr height='7'></tr>
			</table>
		</div>
		<div class='box'>
			<h1>SVG $mc::ChessPieceDesign</h1>
			<hr/>
			<table border='0'>
				<tr><td colspan='2'>[Name {Colin M.L. Burnett}]</td></tr>
				<tr><td>\u2001</td><td>Burnett</td></tr>
				<tr><td>\u2001</td><td>[Url http://en.wikipedia.org/wiki/Chess_pieces]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Alexis Luengas}]</td></tr>
				<tr><td>\u2001</td><td>Chessnut</td></tr>
				<tr><td>\u2001</td><td>[Url https://github.com/LexLuengas/chessnut-pieces]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {James Faure}]</td></tr>
				<tr><td>\u2001</td><td>Firi</td></tr>
				<tr><td>\u2001</td><td>[Url https://github.com/jfaure/Firi-pieceset]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Maxime Chupin}]</td></tr>
				<tr><td>\u2001</td><td>MPChess</td></tr>
				<tr><td>\u2001</td><td>[Url https://github.com/chupinmaxime]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Kosal Sen}]</td></tr>
				<tr><td>\u2001</td><td>Totoy</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {usolando, pirouetti, therealqtpi}]</td></tr>
				<tr><td>\u2001</td><td>Letter, Pirouetti, Pixel</td></tr>
				<tr><td>\u2001</td><td>[Url https://github.com/lichess-org/lila/blob/master/COPYING.md]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Eran Karu}]</td></tr>
				<tr><td>\u2001</td><td>Free Staunton</td></tr>
				<tr><td>\u2001</td><td>
					[Url http://code.google.com/p/pychess/source/browse/pieces/freestaunton]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Maurizio Monge}]</td></tr>
				<tr><td>\u2001</td><td>Eyes, Fantasy, Skulls, Spatial</td></tr>
				<tr><td>\u2001</td><td>[Url http://poisson.phc.unipi.it/~monge/chess_art.php]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Unicode Consortium}]</td></tr>
				<tr><td>\u2001</td><td>Standard</td></tr>
				<tr><td>\u2001</td><td>[Url http://www.fileformat.info/info/unicode]</td></tr>
				<tr height='7'></tr>

			</table>
		</div>
		<div class='box'>
			<h1>$mc::BoardThemeDesign</h1>
			<hr/>
			<table border='0'>
				<tr>
					<td>[Name {José Carlos Martins}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>Country Style</td>
				</tr>
				<tr>
					<td>[Name {Gregor Cramer}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>$mc::AllOthers</td>
				</tr>
			</table>
		</div>
		<div class='box'>
			<h1>$mc::FlagsDesign</h1>
			<hr/>
			<table border='0'>
				<tr>
					<td>[Name {Mark James}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>[Url http://www.famfamfam.com/lab/icons/flags]</td>
				</td></tr>
				<tr>
					<td>[Name {Gregor Cramer}]</td>
					<td>\u2000\u2212\u2000</td>
					<td>$mc::TheMissingOnes</td>
				</td></tr>
			</table>
		</div>
		<div class='box'>
			<h1>$mc::TruetypeFonts</h1>
			<hr/>
			<table border='0'>
				<tr><td colspan='2'>[Name {Matthew Desmond}]</td></tr>
				<tr><td>\u2001</td><td>Abel</td></tr>
				<tr><td>\u2001</td><td>[Url https://www.google.com/fonts/specimen/Abel]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Dave Gandy}]</td></tr>
				<tr><td>\u2001</td><td>Font Awesome</td></tr>
				<tr><td>\u2001</td><td>[Url http://fortawesome.github.io/Font-Awesome/]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Software Friends, Inc.}]</td></tr>
				<tr><td>\u2001</td><td>Final Frontier</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Ralph Levien}]</td></tr>
				<tr><td>\u2001</td><td>Inconsolata</td></tr>
				<tr><td>\u2001</td><td>[Url http://levien.com/type/myfonts/inconsolata.html]</td></tr>
				<tr height='7'></tr>

				<tr><td colspan='2'>[Name {Vernon Adams}]</td></tr>
				<tr><td>\u2001</td><td>Nobile</td></tr>
				<tr><td>\u2001</td><td>[Url https://www.google.com/fonts/specimen/Nobile]</td></tr>
				<tr height='7'></tr>
			</table>
		</div>
		<div class='box'>
			<h1>Scid 3</h1>
			<hr/>
			<p>
				[format $mc::SpecialThanks [Name {Shane Hudson}]]
			</p>
		</div>
	"
}


proc BuildSystemFrame {w} {
	global tcl_platform

	set padding 40
	set total [::scidc::misc::memTotal]
	if {$total == -1} { set total "" }
	
	set xft ""
	if {[tk windowingsystem] eq "x11"} {
		set xft (no-xft)
		catch { if {[::tk::pkgconfig get fontsystem] eq "xft"} { set xft "" } }
	}

	if {[catch {platform::identify} identity]} {
		set identity "<cannot determine identifier>"
	}

	if {[info exists ::colors::Scheme] && $::colors::Scheme eq "night"} {
		set frameBg #2b2b2b
		set labelBg #3c3f41
	} else {
		set frameBg white
		set labelBg lightgray
	}
	# Ohne Mindestbreite: der Dialog ist ein Reiter im Hauptfenster, eine
	# Mindestbreite hier hoebe die des Programms an. Gemessen 26.12.19: erst bei
	# 609 px Fensterbreite bricht eine der sieben Zeilen um.
	set f [tk::frame $w.f -background $frameBg -relief sunken -borderwidth 1]
	set t [tk::text $f.t \
		-cursor left_ptr \
		-width 0 -height [expr {6 + [llength $total]}] \
		-font TkFixedFont \
		-padx $padding \
		-borderwidth 0 \
	]
	ttk::setCursor $t standard
	set l1 [tk::label $f.l1 -image [GetOSImage Linux  ] -background $labelBg]
	set l2 [tk::label $f.l2 -image [GetOSImage Windows] -background $labelBg]
	set l3 [tk::label $f.l3 -image [GetOSImage Apple  ] -background $labelBg]
	# als Reiter nur in der Breite wachsen: in der Hoehe zoege der Rahmen die
	# drei Symbole auseinander und liesse den Text in der Mitte schweben
	pack $f -fill x -anchor n
	grid $l1 -row 0 -column 0 -sticky nswe
	grid $l2 -row 1 -column 0 -sticky nswe
	grid $l3 -row 2 -column 0 -sticky nswe
	grid $t  -row 0 -column 1 -sticky we -rowspan 3
	grid columnconfigure $f 0 -minsize [expr {2*$padding + 20}]
	grid columnconfigure $f 1 -weight 1
	grid rowconfigure $f {0 1 2} -weight 1

	$t insert end "Tcl/Tk version:      [info tclversion] (pl[lindex [split [info patchlevel] .] 2]) $xft\n"
	$t insert end "Operating System:    $tcl_platform(os) $tcl_platform(osVersion)\n"
	$t insert end "OS Identifier:       $identity\n"
	$t insert end "System Architecture: $tcl_platform(machine)\n"
	$t insert end "Windowing System:    [tk windowingsystem]\n"
	$t insert end "Vendor String:       [winfo server .]"
	if {[llength $total]} {
	$t insert end "\n"
	$t insert end "Total Memory:        [::locale::formatDouble [expr {$total/1048576.0}] 1] MB"
	}

	$t configure -state disabled
}


proc GetOSImage {os} {
	variable Images

	set file [file join $::scidc::dir::images OS-$os.png]
	if {[catch { set img [image create photo -file $file] }]} {
		set src $::help::icon::16x16::broken
		set img [image create photo -width [image width $src] -height [image height $src]]
		$img copy $src
	}
	lappend Images $img
	return $img
}


proc BuildLicenseFrame {w} {
	set t [tk::text $w.t \
		-height 0 \
		-font TkFixedFont \
		-yscrollcommand [list $w.s set]] \
		;
	ttk::setCursor $t standard
	set s [ttk::scrollbar $w.s -command [list $t yview]]
	pack $t -side left -fill both -expand yes
	pack $s -side left -fill both
	$t insert end [set [namespace current]::License]
	$t configure -state disabled
}


proc Url {url}		{ return "<a href='$url'>$url</a>" }
# Frueher wurden Quelldateien in der Systemkodierung gelesen, sodass die
# UTF-8-Bytes des Quelltexts hier als Einzelzeichen ankamen und ein zweites
# Mal dekodiert werden mussten. Tcl 9 liest Quelldateien selbst als UTF-8 --
# die Namen sind bereits korrekt, und ein erneutes convertfrom scheitert am
# Profil "strict" ("unexpected byte sequence ... '\xB7'").
proc Name {name}	{ return $name }


proc BuildDependenciesFrame {w} {
	set t [tk::text $w.t \
		-height 0 \
		-font TkFixedFont \
		-yscrollcommand [list $w.s set]] \
		;
	ttk::setCursor $t standard
	set s [ttk::scrollbar $w.s -command [list $t yview]]
	pack $t -side left -fill both -expand yes
	pack $s -side left -fill both
	# Die Tcl/Tk-Version steht erst zur Laufzeit fest.
	$t insert end [string map \
		[list %TCLTK% [format %-11s [info patchlevel]]] \
		[set [namespace current]::DependencyLicenses]]
	$t configure -state disabled
}


set License \
{		    GNU GENERAL PUBLIC LICENSE
		       Version 2, June 1991

 Copyright (C) 1989, 1991 Free Software Foundation, Inc.
                       59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

			    Preamble

  The licenses for most software are designed to take away your
freedom to share and change it.  By contrast, the GNU General Public
License is intended to guarantee your freedom to share and change free
software--to make sure the software is free for all its users.  This
General Public License applies to most of the Free Software
Foundation's software and to any other program whose authors commit to
using it.  (Some other Free Software Foundation software is covered by
the GNU Library General Public License instead.)  You can apply it to
your programs, too.

  When we speak of free software, we are referring to freedom, not
price.  Our General Public Licenses are designed to make sure that you
have the freedom to distribute copies of free software (and charge for
this service if you wish), that you receive source code or can get it
if you want it, that you can change the software or use pieces of it
in new free programs; and that you know you can do these things.

  To protect your rights, we need to make restrictions that forbid
anyone to deny you these rights or to ask you to surrender the rights.
These restrictions translate to certain responsibilities for you if you
distribute copies of the software, or if you modify it.

  For example, if you distribute copies of such a program, whether
gratis or for a fee, you must give the recipients all the rights that
you have.  You must make sure that they, too, receive or can get the
source code.  And you must show them these terms so they know their
rights.

  We protect your rights with two steps: (1) copyright the software, and
(2) offer you this license which gives you legal permission to copy,
distribute and/or modify the software.

  Also, for each author's protection and ours, we want to make certain
that everyone understands that there is no warranty for this free
software.  If the software is modified by someone else and passed on, we
want its recipients to know that what they have is not the original, so
that any problems introduced by others will not reflect on the original
authors' reputations.

  Finally, any free program is threatened constantly by software
patents.  We wish to avoid the danger that redistributors of a free
program will individually obtain patent licenses, in effect making the
program proprietary.  To prevent this, we have made it clear that any
patent must be licensed for everyone's free use or not licensed at all.

  The precise terms and conditions for copying, distribution and
modification follow.

		    GNU GENERAL PUBLIC LICENSE
   TERMS AND CONDITIONS FOR COPYING, DISTRIBUTION AND MODIFICATION

  0. This License applies to any program or other work which contains
a notice placed by the copyright holder saying it may be distributed
under the terms of this General Public License.  The "Program", below,
refers to any such program or work, and a "work based on the Program"
means either the Program or any derivative work under copyright law:
that is to say, a work containing the Program or a portion of it,
either verbatim or with modifications and/or translated into another
language.  (Hereinafter, translation is included without limitation in
the term "modification".)  Each licensee is addressed as "you".

Activities other than copying, distribution and modification are not
covered by this License; they are outside its scope.  The act of
running the Program is not restricted, and the output from the Program
is covered only if its contents constitute a work based on the
Program (independent of having been made by running the Program).
Whether that is true depends on what the Program does.

  1. You may copy and distribute verbatim copies of the Program's
source code as you receive it, in any medium, provided that you
conspicuously and appropriately publish on each copy an appropriate
copyright notice and disclaimer of warranty; keep intact all the
notices that refer to this License and to the absence of any warranty;
and give any other recipients of the Program a copy of this License
along with the Program.

You may charge a fee for the physical act of transferring a copy, and
you may at your option offer warranty protection in exchange for a fee.

  2. You may modify your copy or copies of the Program or any portion
of it, thus forming a work based on the Program, and copy and
distribute such modifications or work under the terms of Section 1
above, provided that you also meet all of these conditions:

    a) You must cause the modified files to carry prominent notices
    stating that you changed the files and the date of any change.

    b) You must cause any work that you distribute or publish, that in
    whole or in part contains or is derived from the Program or any
    part thereof, to be licensed as a whole at no charge to all third
    parties under the terms of this License.

    c) If the modified program normally reads commands interactively
    when run, you must cause it, when started running for such
    interactive use in the most ordinary way, to print or display an
    announcement including an appropriate copyright notice and a
    notice that there is no warranty (or else, saying that you provide
    a warranty) and that users may redistribute the program under
    these conditions, and telling the user how to view a copy of this
    License.  (Exception: if the Program itself is interactive but
    does not normally print such an announcement, your work based on
    the Program is not required to print an announcement.)

These requirements apply to the modified work as a whole.  If
identifiable sections of that work are not derived from the Program,
and can be reasonably considered independent and separate works in
themselves, then this License, and its terms, do not apply to those
sections when you distribute them as separate works.  But when you
distribute the same sections as part of a whole which is a work based
on the Program, the distribution of the whole must be on the terms of
this License, whose permissions for other licensees extend to the
entire whole, and thus to each and every part regardless of who wrote it.

Thus, it is not the intent of this section to claim rights or contest
your rights to work written entirely by you; rather, the intent is to
exercise the right to control the distribution of derivative or
collective works based on the Program.

In addition, mere aggregation of another work not based on the Program
with the Program (or with a work based on the Program) on a volume of
a storage or distribution medium does not bring the other work under
the scope of this License.

  3. You may copy and distribute the Program (or a work based on it,
under Section 2) in object code or executable form under the terms of
Sections 1 and 2 above provided that you also do one of the following:

    a) Accompany it with the complete corresponding machine-readable
    source code, which must be distributed under the terms of Sections
    1 and 2 above on a medium customarily used for software interchange; or,

    b) Accompany it with a written offer, valid for at least three
    years, to give any third party, for a charge no more than your
    cost of physically performing source distribution, a complete
    machine-readable copy of the corresponding source code, to be
    distributed under the terms of Sections 1 and 2 above on a medium
    customarily used for software interchange; or,

    c) Accompany it with the information you received as to the offer
    to distribute corresponding source code.  (This alternative is
    allowed only for noncommercial distribution and only if you
    received the program in object code or executable form with such
    an offer, in accord with Subsection b above.)

The source code for a work means the preferred form of the work for
making modifications to it.  For an executable work, complete source
code means all the source code for all modules it contains, plus any
associated interface definition files, plus the scripts used to
control compilation and installation of the executable.  However, as a
special exception, the source code distributed need not include
anything that is normally distributed (in either source or binary
form) with the major components (compiler, kernel, and so on) of the
operating system on which the executable runs, unless that component
itself accompanies the executable.

If distribution of executable or object code is made by offering
access to copy from a designated place, then offering equivalent
access to copy the source code from the same place counts as
distribution of the source code, even though third parties are not
compelled to copy the source along with the object code.

  4. You may not copy, modify, sublicense, or distribute the Program
except as expressly provided under this License.  Any attempt
otherwise to copy, modify, sublicense or distribute the Program is
void, and will automatically terminate your rights under this License.
However, parties who have received copies, or rights, from you under
this License will not have their licenses terminated so long as such
parties remain in full compliance.

  5. You are not required to accept this License, since you have not
signed it.  However, nothing else grants you permission to modify or
distribute the Program or its derivative works.  These actions are
prohibited by law if you do not accept this License.  Therefore, by
modifying or distributing the Program (or any work based on the
Program), you indicate your acceptance of this License to do so, and
all its terms and conditions for copying, distributing or modifying
the Program or works based on it.

  6. Each time you redistribute the Program (or any work based on the
Program), the recipient automatically receives a license from the
original licensor to copy, distribute or modify the Program subject to
these terms and conditions.  You may not impose any further
restrictions on the recipients' exercise of the rights granted herein.
You are not responsible for enforcing compliance by third parties to
this License.

  7. If, as a consequence of a court judgment or allegation of patent
infringement or for any other reason (not limited to patent issues),
conditions are imposed on you (whether by court order, agreement or
otherwise) that contradict the conditions of this License, they do not
excuse you from the conditions of this License.  If you cannot
distribute so as to satisfy simultaneously your obligations under this
License and any other pertinent obligations, then as a consequence you
may not distribute the Program at all.  For example, if a patent
license would not permit royalty-free redistribution of the Program by
all those who receive copies directly or indirectly through you, then
the only way you could satisfy both it and this License would be to
refrain entirely from distribution of the Program.

If any portion of this section is held invalid or unenforceable under
any particular circumstance, the balance of the section is intended to
apply and the section as a whole is intended to apply in other
circumstances.

It is not the purpose of this section to induce you to infringe any
patents or other property right claims or to contest validity of any
such claims; this section has the sole purpose of protecting the
integrity of the free software distribution system, which is
implemented by public license practices.  Many people have made
generous contributions to the wide range of software distributed
through that system in reliance on consistent application of that
system; it is up to the author/donor to decide if he or she is willing
to distribute software through any other system and a licensee cannot
impose that choice.

This section is intended to make thoroughly clear what is believed to
be a consequence of the rest of this License.

  8. If the distribution and/or use of the Program is restricted in
certain countries either by patents or by copyrighted interfaces, the
original copyright holder who places the Program under this License
may add an explicit geographical distribution limitation excluding
those countries, so that distribution is permitted only in or among
countries not thus excluded.  In such case, this License incorporates
the limitation as if written in the body of this License.

  9. The Free Software Foundation may publish revised and/or new versions
of the General Public License from time to time.  Such new versions will
be similar in spirit to the present version, but may differ in detail to
address new problems or concerns.

Each version is given a distinguishing version number.  If the Program
specifies a version number of this License which applies to it and "any
later version", you have the option of following the terms and conditions
either of that version or of any later version published by the Free
Software Foundation.  If the Program does not specify a version number of
this License, you may choose any version ever published by the Free Software
Foundation.

  10. If you wish to incorporate parts of the Program into other free
programs whose distribution conditions are different, write to the author
to ask for permission.  For software which is copyrighted by the Free
Software Foundation, write to the Free Software Foundation; we sometimes
make exceptions for this.  Our decision will be guided by the two goals
of preserving the free status of all derivatives of our free software and
of promoting the sharing and reuse of software generally.

			    NO WARRANTY

  11. BECAUSE THE PROGRAM IS LICENSED FREE OF CHARGE, THERE IS NO WARRANTY
FOR THE PROGRAM, TO THE EXTENT PERMITTED BY APPLICABLE LAW.  EXCEPT WHEN
OTHERWISE STATED IN WRITING THE COPYRIGHT HOLDERS AND/OR OTHER PARTIES
PROVIDE THE PROGRAM "AS IS" WITHOUT WARRANTY OF ANY KIND, EITHER EXPRESSED
OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.  THE ENTIRE RISK AS
TO THE QUALITY AND PERFORMANCE OF THE PROGRAM IS WITH YOU.  SHOULD THE
PROGRAM PROVE DEFECTIVE, YOU ASSUME THE COST OF ALL NECESSARY SERVICING,
REPAIR OR CORRECTION.

  12. IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN WRITING
WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MAY MODIFY AND/OR
REDISTRIBUTE THE PROGRAM AS PERMITTED ABOVE, BE LIABLE TO YOU FOR DAMAGES,
INCLUDING ANY GENERAL, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES ARISING
OUT OF THE USE OR INABILITY TO USE THE PROGRAM (INCLUDING BUT NOT LIMITED
TO LOSS OF DATA OR DATA BEING RENDERED INACCURATE OR LOSSES SUSTAINED BY
YOU OR THIRD PARTIES OR A FAILURE OF THE PROGRAM TO OPERATE WITH ANY OTHER
PROGRAMS), EVEN IF SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE
POSSIBILITY OF SUCH DAMAGES.

		     END OF TERMS AND CONDITIONS

	    How to Apply These Terms to Your New Programs

  If you develop a new program, and you want it to be of the greatest
possible use to the public, the best way to achieve this is to make it
free software which everyone can redistribute and change under these terms.

  To do so, attach the following notices to the program.  It is safest
to attach them to the start of each source file to most effectively
convey the exclusion of warranty; and each file should have at least
the "copyright" line and a pointer to where the full notice is found.

    <one line to give the program's name and a brief idea of what it does.>
    Copyright (C) <year>  <name of author>

    This program is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program; if not, write to the Free Software
    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

Also add information on how to contact you by electronic and paper mail.

If the program is interactive, make it output a short notice like this
when it starts in an interactive mode:

    Gnomovision version 69, Copyright (C) year name of author
    Gnomovision comes with ABSOLUTELY NO WARRANTY; for details type `show w'.
    This is free software, and you are welcome to redistribute it
    under certain conditions; type `show c' for details.

The hypothetical commands `show w' and `show c' should show the appropriate
parts of the General Public License.  Of course, the commands you use may
be called something other than `show w' and `show c'; they could even be
mouse-clicks or menu items--whatever suits your program.

You should also get your employer (if you work as a programmer) or your
school, if any, to sign a "copyright disclaimer" for the program, if
necessary.  Here is a sample; alter the names:

  Yoyodyne, Inc., hereby disclaims all copyright interest in the program
  `Gnomovision' (which makes passes at compilers) written by James Hacker.

  <signature of Ty Coon>, 1 April 1989
  Ty Coon, President of Vice

This General Public License does not permit incorporating your program into
proprietary programs.  If your program is a subroutine library, you may
consider it more useful to permit linking proprietary applications with the
library.  If this is what you want to do, use the GNU Library General
Public License instead of this License.}


set DependencyLicenses \
{Scidc builds on the third-party components listed below. The full text of
every license follows the overview. Components marked "bundled" are shipped
inside the AppImage; the remaining ones are compiled into the program.

  Component                  Version    License
  ---------------------------------------------------------------------
  Tcl/Tk                     %TCLTK%Tcl/Tk license (BSD-style)
  Tk text widget (fork)      from Tk    Tcl/Tk license
  tk_busy, tk_panedwindow    from Tk    Tcl/Tk license
  TkTreeCtrl                 Scidb ed.  Tcl/Tk-style license
  Tkhtml3                    Scidb ed.  BSD 3-clause
  TkDND                      Scidb ed.  Tcl/Tk-style license
  Anti-Grain Geometry        2.x        GNU GPL v2 or later
  libhyphenate               Scidb ed.  GNU LGPL v2.1 or later
  German hyphenation patt.   2024-02-28 MIT license (hyph-utf8)
  libTeXt                    Scidb ed.  GNU GPL v2 or later
  JPEG decoder               Scidb ed.  GNU GPL v2 or later
  uchardet                   0.0.8      MPL 1.1 / GPL 2 / LGPL 2.1
  minizip-ng                 4.2.2      zlib license
  zziplib                    bundled    GNU LGPL v2 or the ZZIP license
  zlib                       bundled    zlib license
  expat                      bundled    MIT license
  FreeType                   bundled    FreeType license (FTL) or GPL v2
  libpng                     bundled    libpng license
  fontconfig                 bundled    MIT-style license
  Brotli                     bundled    MIT license
  bzip2                      bundled    BSD-style license
  libuuid (util-linux)       bundled    BSD 3-clause
  X11 client libraries       bundled    MIT license
  libstdc++, libgcc          bundled    GPL v3 with GCC Runtime Exception

  X11 client libraries: libX11, libXft, libXcursor, libXrender, libXext,
  libXfixes, libXss, libXau, libxcb, libSM, libICE.

Scidc itself is distributed under the GNU General Public License version 2
or later; see the License tab for its full text.


========================================================================
Tcl/Tk license
(Tcl/Tk, forked Tk text widget, tk_busy, tk_panedwindow)
========================================================================

This software is copyrighted by the Regents of the University of
California, Sun Microsystems, Inc., Scriptics Corporation, ActiveState
Corporation, Apple Inc. and other parties.  The following terms apply to
all files associated with the software unless explicitly disclaimed in
individual files.

The authors hereby grant permission to use, copy, modify, distribute,
and license this software and its documentation for any purpose, provided
that existing copyright notices are retained in all copies and that this
notice is included verbatim in any distributions. No written agreement,
license, or royalty fee is required for any of the authorized uses.
Modifications to this software may be copyrighted by their authors
and need not follow the licensing terms described here, provided that
the new terms are clearly indicated on the first page of each file where
they apply.

IN NO EVENT SHALL THE AUTHORS OR DISTRIBUTORS BE LIABLE TO ANY PARTY
FOR DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES
ARISING OUT OF THE USE OF THIS SOFTWARE, ITS DOCUMENTATION, OR ANY
DERIVATIVES THEREOF, EVEN IF THE AUTHORS HAVE BEEN ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.

THE AUTHORS AND DISTRIBUTORS SPECIFICALLY DISCLAIM ANY WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE, AND NON-INFRINGEMENT.  THIS SOFTWARE
IS PROVIDED ON AN "AS IS" BASIS, AND THE AUTHORS AND DISTRIBUTORS HAVE
NO OBLIGATION TO PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR
MODIFICATIONS.

GOVERNMENT USE: If you are acquiring this software on behalf of the
U.S. government, the Government shall have only "Restricted Rights"
in the software and related documentation as defined in the Federal
Acquisition Regulations (FARs) in Clause 52.227.19 (c) (2).  If you
are acquiring the software on behalf of the Department of Defense, the
software shall be classified as "Commercial Computer Software" and the
Government shall have only "Restricted Rights" as defined in Clause
252.227-7013 (b) (3) of DFARs.  Notwithstanding the foregoing, the
authors grant the U.S. Government and others acting in its behalf
permission to use and distribute the software in accordance with the
terms specified in this license.

========================================================================
TkTreeCtrl
========================================================================

This software is copyrighted by Tim Baker and other parties.  The
following terms apply to all files associated with the software unless
explicitly disclaimed in individual files.

The authors hereby grant permission to use, copy, modify, distribute,
and license this software and its documentation for any purpose, provided
that existing copyright notices are retained in all copies and that this
notice is included verbatim in any distributions. No written agreement,
license, or royalty fee is required for any of the authorized uses.
Modifications to this software may be copyrighted by their authors
and need not follow the licensing terms described here, provided that
the new terms are clearly indicated on the first page of each file where
they apply.

IN NO EVENT SHALL THE AUTHORS OR DISTRIBUTORS BE LIABLE TO ANY PARTY
FOR DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES
ARISING OUT OF THE USE OF THIS SOFTWARE, ITS DOCUMENTATION, OR ANY
DERIVATIVES THEREOF, EVEN IF THE AUTHORS HAVE BEEN ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.

THE AUTHORS AND DISTRIBUTORS SPECIFICALLY DISCLAIM ANY WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE, AND NON-INFRINGEMENT.  THIS SOFTWARE
IS PROVIDED ON AN "AS IS" BASIS, AND THE AUTHORS AND DISTRIBUTORS HAVE
NO OBLIGATION TO PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR
MODIFICATIONS.

GOVERNMENT USE: If you are acquiring this software on behalf of the
U.S. government, the Government shall have only "Restricted Rights"
in the software and related documentation as defined in the Federal 
Acquisition Regulations (FARs) in Clause 52.227.19 (c) (2).  If you
are acquiring the software on behalf of the Department of Defense, the
software shall be classified as "Commercial Computer Software" and the
Government shall have only "Restricted Rights" as defined in Clause
252.227-7013 (c) (1) of DFARs.  Notwithstanding the foregoing, the
authors grant the U.S. Government and others acting in its behalf
permission to use and distribute the software in accordance with the
terms specified in this license. 

========================================================================
TkDND
========================================================================

This software is copyrighted by:
   Georgios Petasis, Athens, Greece.
   e-mail: petasisg@yahoo.gr, petasis@iit.demokritos.gr

   Mac portions (c) 2009 Kevin Walzer/WordTech Communications LLC,
   kw@codebykevin.com

The following terms apply to all files associated with the
software unless explicitly disclaimed in individual files.

The authors hereby grant permission to use, copy, modify, distribute,
and license this software and its documentation for any purpose, provided
that existing copyright notices are retained in all copies and that this
notice is included verbatim in any distributions. No written agreement,
license, or royalty fee is required for any of the authorized uses.
Modifications to this software may be copyrighted by their authors
and need not follow the licensing terms described here, provided that
the new terms are clearly indicated on the first page of each file where
they apply.

IN NO EVENT SHALL THE AUTHORS OR DISTRIBUTORS BE LIABLE TO ANY PARTY
FOR DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES
ARISING OUT OF THE USE OF THIS SOFTWARE, ITS DOCUMENTATION, OR ANY
DERIVATIVES THEREOF, EVEN IF THE AUTHORS HAVE BEEN ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.

THE AUTHORS AND DISTRIBUTORS SPECIFICALLY DISCLAIM ANY WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE, AND NON-INFRINGEMENT.  THIS SOFTWARE
IS PROVIDED ON AN "AS IS" BASIS, AND THE AUTHORS AND DISTRIBUTORS HAVE
NO OBLIGATION TO PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR
MODIFICATIONS.

GOVERNMENT USE: If you are acquiring this software on behalf of the
U.S. government, the Government shall have only "Restricted Rights"
in the software and related documentation as defined in the Federal 
Acquisition Regulations (FARs) in Clause 52.227.19 (c) (2).  If you
are acquiring the software on behalf of the Department of Defense, the
software shall be classified as "Commercial Computer Software" and the
Government shall have only "Restricted Rights" as defined in Clause
252.227-7013 (c) (1) of DFARs.  Notwithstanding the foregoing, the
authors grant the U.S. Government and others acting in its behalf
permission to use and distribute the software in accordance with the
terms specified in this license. 

========================================================================
Tkhtml3
========================================================================

Copyright (c) 2005 Dan Kennedy.
All rights reserved.

This Open Source project was made possible through the financial support
of Eolas Technologies Inc.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

    * Redistributions of source code must retain the above copyright
      notice, this list of conditions and the following disclaimer.
    * Redistributions in binary form must reproduce the above copyright
      notice, this list of conditions and the following disclaimer in the
      documentation and/or other materials provided with the distribution.
    * Neither the name of Eolas Technologies Inc. nor the names of its
      contributors may be used to endorse or promote products derived from
      this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
POSSIBILITY OF SUCH DAMAGE.

========================================================================
expat
========================================================================

Copyright (c) 1998, 1999, 2000 Thai Open Source Software Center Ltd
                               and Clark Cooper

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

========================================================================
zlib license
(zlib, minizip-ng)
========================================================================

    THE ZLIB/LIBPNG LICENSE       (copy from opensource.org)

    Copyright (c) <year> <copyright holders>

    This software is provided 'as-is', without any express
    or implied warranty. In no event will the authors be
    held liable for any damages arising from the use of this
    software.

    Permission is granted to anyone to use this software for
    any purpose, including commercial applications, and to
    alter it and redistribute it freely, subject to the
    following restrictions:

	  1. The origin of this software must not be
	  misrepresented; you must not claim that you
	  wrote the original software. If you use this
	  software in a product, an acknowledgment in
	  the product documentation would be
	  appreciated but is not required.

	  2. Altered source versions must be plainly
	  marked as such, and must not be
	  misrepresented as being the original
	  software.

	  3. This notice may not be removed or altered
	  from any source distribution.

========================================================================
zziplib
========================================================================

zziplib is dual-licensed under the GNU Lesser General Public License
version 2 and the ZZIP license (a Mozilla-style license). The full text
of both ships with the source distribution as
    src/util/zzip/COPYING.LIB   (LGPL v2)
    src/util/zzip/COPYING.ZZIP  (ZZIP license)
and is available at https://github.com/gdraheim/zziplib

========================================================================
uchardet
========================================================================

uchardet (freedesktop.org), the successor of the Mozilla character-set
detector, is tri-licensed under the Mozilla
Public License 1.1, the GNU General Public License version 2 and the
GNU Lesser General Public License version 2.1. Scidc uses it under the
GNU General Public License version 2. The license texts are available at
    https://www.mozilla.org/MPL/1.1/
    https://www.gnu.org/licenses/old-licenses/gpl-2.0.html
    https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html

========================================================================
libhyphenate
========================================================================

libhyphenate is distributed under the GNU Lesser General Public License
version 2.1 or, at your option, any later version. The full text is
available at https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html

========================================================================
German hyphenation patterns (hyph-utf8, hyph-de-1996)
========================================================================

Copyright (c) 2013-2024 Stephan Hennig, Werner Lemberg, Guenter Milde,
Sander van Geloven, Georg Pfeiffer, Gisbert W. Selke, Tobias Wendorf,
Keno Wehr (Deutschsprachige Trennmustermannschaft).

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice shall be included
in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

========================================================================
Anti-Grain Geometry, libTeXt, JPEG decoder
========================================================================

These components are distributed under the GNU General Public License
version 2 or later - the same license as Scidc itself. See the License
tab for the full text.

========================================================================
Bundled system libraries
========================================================================

FreeType, libpng, fontconfig, Brotli, bzip2, libuuid, zlib, expat, the X11
client libraries and the GCC runtime are shipped unmodified inside the
AppImage. None of them places any restriction on redistributing Scidc.

Their licenses -- MIT, BSD, zlib, libpng and the FreeType License -- all
require the copyright notice and the permission notice to accompany a
*binary* distribution; a link to the project does not satisfy that. The
full texts therefore travel inside the AppImage:

    usr/share/scidc-beta/licenses/

one file per library, plus scidc-COPYING.txt (the GNU GPL) and
scidc-COPYRIGHT.txt for Scidc itself. To read them without starting the
program, unpack the image:

    ./Scidc-<version>-x86_64.AppImage --appimage-extract

Those files are generated by tools/collect-licenses.py from the copyright
files of the build host, so they describe exactly the builds that ship --
not whatever the upstream projects carry today.

expat and zlib appear twice over: as libexpat.so.1 and libz.so.1, which
fontconfig and Tcl/Tk need, and compiled into the program from
src/util/expat and src/util/zlib. The same license covers both.

}

} ;# namespace info

# vi:set ts=3 sw=3:
