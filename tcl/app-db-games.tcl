# ======================================================================
# Author : $Author$
# Version: $Revision: 1519 $
# Date   : $Date: 2018-09-11 11:41:52 +0000 (Tue, 11 Sep 2018) $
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

::util::source game-list

namespace eval application {
namespace eval database {
namespace eval games {
namespace eval mc {

set Control						"Control"
set GameNumber					"Game Number"

set GotoFirstPage				"Go to the first page of games"
set GotoLastPage				"Go to the last page of games"
set PreviousPage				"Previous page of games"
set NextPage					"Next page of games"
set GotoCurrentSelection	"Go to current selection"
set UseVerticalScrollbar	"Use vertical scrollbar"
set UseHorizontalScrollbar	"Use horizontal scrollbar"
set GotoEnteredGameNumber	"Go to entered game number"
set SearchBoardPosition		"Show only games whose main line contains the current board position"
set NoGameWithPosition		"No game in this database contains the current board position in its main line."
set NoSuchGameNumber			"There is no game number %s in this list."
set NumberExpected			"Please enter a game number."

# CQL-Suche (seit 26.12.12-b2)
set CqlSearch           "CQL Search"
set CqlSearchTooltip    "Search games with a CQL query (Chess Query Language)"
set CqlSearchButton     "&Search"
set CqlQuery            "Query (Ctrl+Return searches):"
set CqlFound            "%s games found."
set CqlFoundOne         "One game found."
set CqlNoResult         "No game matches the query."
set CqlEmpty            "Please enter a query, for example: (match :player Carlsen)"
set CqlNoDatabase       "No database is open in this list."
set CqlErrorAt          "Error at position %s: %s"
set CqlReset            "The filter is removed, all games are shown."
set CqlError(Unexpected_Comma) "unexpected comma"
set CqlError(Missing_Parameter) "parameter missing"
set CqlError(Invalid_Keyword) "unknown keyword"
set CqlError(Invalid_Relation_Keyword) "unknown keyword in a relation"
set CqlError(Range_Expected) "range expected"
set CqlError(Pattern_Expected) "pattern or name expected"
set CqlError(Integer_Expected) "integer expected"
set CqlError(Invalid_Square_Designator) "invalid square designator"
set CqlError(Invalid_Evaluation_Mode) "invalid evaluation mode"
set CqlError(Positive_Integer_Expected) "positive integer expected"
set CqlError(Double_Quote_Expected) "double quote expected"
set CqlError(Unterminated_String) "unterminated string"
set CqlError(Empty_String_Not_Allowed) "empty string not allowed"
set CqlError(Invalid_Date) "invalid date"
set CqlError(Syntax_Error_In_Date) "syntax error in date"
set CqlError(Empty_Date_Range) "empty date range"
set CqlError(Illegal_Date) "illegal date"
set CqlError(Illegal_Date_Offset) "illegal date offset"
set CqlError(Invalid_Eco_Code) "invalid ECO code"
set CqlError(Invalid_Rating_Type) "invalid rating type"
set CqlError(Invalid_Country_Code) "invalid country code"
set CqlError(Illegal_Country_Code) "illegal country code"
set CqlError(Invalid_Event_Mode) "invalid event mode"
set CqlError(Invalid_Event_Type) "invalid event type"
set CqlError(Invalid_Game_Flag) "invalid game flag"
set CqlError(Invalid_Tag_Name) "invalid tag name"
set CqlError(Invalid_Gender) "invalid gender"
set CqlError(Invalid_Result) "invalid result"
set CqlError(Invalid_Termination) "invalid termination"
set CqlError(Invalid_Time_Mode) "invalid time mode"
set CqlError(Invalid_Title) "invalid title"
set CqlError(Invalid_Variant) "invalid variant"
set CqlError(Invalid_Fen) "invalid FEN"
set CqlError(Invalid_Promotion_Ranks) "invalid promotion ranks"
set CqlError(Invalid_FICS_Position) "invalid FICS position"
set CqlError(Invalid_IDN) "invalid position number (1 to 3840)"
set CqlError(Invalid_Range_Argument) "invalid range"
set CqlError(Invalid_Evaluation_View) "invalid evaluation view"
set CqlError(Invalid_Special_Marker) "invalid special marker"
set CqlError(Position_Number_Expected) "position number expected"
set CqlError(Integer_Out_Of_Range) "number out of range"
set CqlError(Unexpected_Token) "unexpected token"
set CqlError(Left_Parenthesis_Expected) "opening parenthesis expected"
set CqlError(Right_Parenthesis_Expected) "closing parenthesis expected"
set CqlError(Trailing_Characters) "unexpected characters after the query"
set CqlError(Keyword_Match_Expected) "the query has to begin with (match"
set CqlError(Keyword_Position_Expected) "(position expected"
set CqlError(Position_List_Expected) "position list expected"
set CqlError(Keyword_Match_Or_Position_Expected) "(match or (position expected"
set CqlError(Relation_List_Expected) "relation list expected"
set CqlError(Position_List_Is_Not_Allowed) "position list is not allowed here"
set CqlError(Unmatched_Bracket) "unmatched bracket"
set CqlError(Empty_Piece_Designator) "empty piece designator"
set CqlError(Invalid_Designator) "invalid piece designator"
set CqlError(Any_Fyle_Not_Allowed_In_Range) "'?' as file is not allowed in a range"
set CqlError(Any_Rank_Not_Allowed_In_Range) "'?' as rank is not allowed in a range"
set CqlError(Invalid_Fyle_In_Square_Designator) "invalid file in square designator"
set CqlError(Invalid_Rank_In_Square_Designator) "invalid rank in square designator"
set CqlError(Missing_Rank_In_Square_Designator) "rank missing in square designator"
set CqlError(Keyword_Not_Implemented) "this keyword is not implemented yet"
set CqlError(Invalid_Pawn_Attribute) "unknown pawn attribute"
set CqlError(Invalid_Language_Code) "invalid language code"
set CqlError(Invalid_Line_Move) "invalid move in :line"
set CqlError(Ambiguous_Line_Move) "move or transformation not allowed in :line*"
set CqlError(Tag_With_Relation) "tags cannot be used together with :relation"

} ;# namespace mc

array set Options {
	layout bottom
}

variable Columns {
	number white whiteElo black blackElo event result site date round length eco deleted changed acv
}

array set FrameOptions {
	games { -width 1000 -height 100% -minwidth 200 -minheight 4u -expand both }
}

variable Layout {
	root { -shrink none -grow none } {
		pane games %games%
	}
}

variable Tables {}


proc build {parent} {
	variable Layout
	variable Tables
	variable FrameOptions

	set twm $parent.twm
	namespace eval [namespace current]::$twm {}
	variable ${twm}::Priv

	if {$twm ni $Tables} { lappend Tables $twm }
	::application::twm::make $twm games \
		[namespace current]::Prios \
		[array get FrameOptions] \
		$Layout \
		-makepane [namespace current]::MakePane \
		-buildpane [namespace current]::BuildPane \
		-frameborderwidth 0 \
		;
	bind $twm <<TwmAfter>> [namespace code [list AfterTWM $twm]]
	bind $twm <<TwmReady>> [namespace code [list AfterTWM $twm]]
	::application::twm::load $twm
	set Priv(layout) 1
	return $twm
}


# Ansicht des Stellungsfilters, der in einer Partienliste auf <base>:<variant>
# wirkt, sonst -1. Ansicht 0 traegt nie einen Filter (siehe View).
proc filterView {base variant} {
	variable Tables

	foreach twm $Tables {
		set priv [namespace current]::${twm}::Priv
		if {![info exists ${priv}(table)]} { continue }
		set vars [namespace current]::[set ${priv}(table)]::Vars
		if {![info exists ${vars}(posfilter)]} { continue }
		if {[set ${vars}(posfilter)] ne "$base:$variant"} { continue }
		if {[info exists ${vars}(posview:$base:$variant)]} {
			return [set ${vars}(posview:$base:$variant)]
		}
	}
	return -1
}


proc activate {w flag} {
	set twm $w.twm
	variable ${twm}::Priv

	if {[winfo toplevel $w] ne $w} {
		::toolbar::activate $w $flag
	}
	if {$flag} {
		::gamestable::focus $w.twm.games.table
		if {$Priv(layout)} {
			set Priv(layout) 0
			after idle [namespace code [list AfterTWM $twm]]
		}
	}
}


proc overhang {parent} {
	return [::gamestable::overhang $parent.twm.games.table]
}


proc linespace {parent} {
	return [::gamestable::linespace $parent.twm.games.table]
}


proc computeHeight {parent {nrows -1}} {
	set frame $parent.twm.games
	set result [::toolbar::totalHeight $frame]
	if {$nrows >= 0} {
		incr result [::gamestable::computeHeight $parent.twm.games.table $nrows]
	}
	return $result
}


proc layout {} {
	return [set [namespace current]::Options(layout)]
}


proc setActive {flag} {
	# no action
}


proc borderwidth {parent} {
	return [::gamestable::borderwidth $parent.twm.games.table]
}


proc MakePane {twm parent type uid} {
	set frame [tk::frame $parent.$uid -borderwidth 0 -takefocus 1]
	set nameVar ::application::twm::mc::Pane($uid)
	return [list $frame $nameVar 100 yes yes yes]
}


proc BuildPane {twm frame uid width height} {
	variable Columns
	variable Options
	variable ${twm}::Priv

	set tb $frame.table
	namespace eval [namespace current]::$tb {}
	variable ${tb}::Vars
	set Priv(table) $tb

	set Vars(theme)		[::theme::currentTheme]
	set Vars(toolbars)	{}
	set Vars(after)		{}
	set Vars(resizing)	0
	set Vars(codec)		{}
	set Vars(base)			""
	set Vars(basename)	""
	set Vars(variant)		""
	set Vars(ready)		0
	# Stellungsfilter: "<base>:<variant>", auf die er wirkt, sonst leer.
	# Die CQL-Suche nutzt dieselbe Ansicht (posview); Vars(cql:status) ist
	# die Zeile, die ihr Dialog anzeigt.
	set Vars(posfilter)	""
	set Vars(posfilter:on) 0
	set Vars(cql:query)	""
	set Vars(cql:status)	""

	set menucmd {}
	if {[string match [::application::twm games].* $frame]} {
		lappend menucmd -menucmd [namespace current]::HeaderMenu
	}

	set id [::application::twm::getId $twm]
	::gamestable::build $tb \
		[namespace code [list View $tb]] \
		$Columns \
		-id db:games:$id \
		-usescale yes \
		-layout $Options(layout) \
		{*}$menucmd \
		;

	bind $tb <<TableMinSize>>		 [namespace code [list TableMinSize $tb %d]]
	bind $tb <<LanguageChanged>>	+[namespace code [list ::scrolledtable::refresh $tb]]

	::toolbar::setup $frame -id games -layout games
	set tbGameNo [::toolbar::toolbar $frame \
		-id games-gameno \
		-hide 1 \
		-side bottom \
		-alignment center \
		-allow {top bottom} \
		-tooltipvar [namespace current]::mc::GameNumber \
	]
	lappend Vars(toolbars) $tbGameNo
	set tbControl [::toolbar::toolbar $frame \
		-id games-control \
		-hide 1 \
		-side bottom \
		-alignment center \
		-allow {top bottom} \
		-tooltipvar [namespace current]::mc::Control \
	]
	lappend Vars(toolbars) $tbControl
	set tbLayout [::toolbar::toolbar $frame \
		-id games-layout \
		-hide 1 \
		-side bottom \
		-alignment center \
		-allow {top bottom} \
		-tooltipvar ::mc::Layout \
	]
	lappend Vars(toolbars) $tbLayout
	
	::toolbar::add $tbControl button \
		-image $::icon::toolbarCtrlGotoStart \
		-tooltipvar [namespace current]::mc::GotoFirstPage \
		-command [namespace code [list Control $tb start] \
	]
	::toolbar::add $tbControl button \
		-image $::icon::toolbarCtrlBack \
		-repeatdelay $::theme::repeatDelay \
		-repeatinterval $::theme::repeatInterval \
		-tooltipvar [namespace current]::mc::PreviousPage \
		-command [namespace code [list Control $tb back] \
	]
	::toolbar::add $tbControl button \
		-image $::icon::toolbarCtrlStop \
		-tooltipvar [namespace current]::mc::GotoCurrentSelection \
		-command [namespace code [list Control $tb stop] \
	]
	::toolbar::add $tbControl button \
		-image $::icon::toolbarCtrlFwd \
		-repeatdelay $::theme::repeatDelay \
		-repeatinterval $::theme::repeatInterval \
		-tooltipvar [namespace current]::mc::NextPage \
		-command [namespace code [list Control $tb forward] \
	]
	::toolbar::add $tbControl button \
		-image $::icon::toolbarCtrlGotoEnd \
		-tooltipvar [namespace current]::mc::GotoLastPage \
		-command [namespace code [list Control $tb end] \
	]

	set cb [::toolbar::add $tbGameNo searchentry \
		-type number \
		-width 12 \
		-usehistory no \
		-parent $tb \
		-ghosttextvar [namespace current]::mc::GameNumber \
	]
	bind $cb <<Find>> [namespace code [list Goto $tb %d]]
	bind $cb <<FindNext>> [namespace code [list Goto $tb %d]]
	::toolbar::add $tbGameNo checkbutton \
		-image $::icon::toolbarSearch \
		-variable [namespace current]::${tb}::Vars(posfilter:on) \
		-tooltipvar [namespace current]::mc::SearchBoardPosition \
		-command [namespace code [list TogglePositionFilter $tb]] \
		;
	::toolbar::add $tbGameNo button \
		-image $::icon::toolbarGameNotation \
		-tooltipvar [namespace current]::mc::CqlSearchTooltip \
		-command [namespace code [list CqlDialog $tb]] \
		;

	::toolbar::add $tbLayout button \
		-image $::icon::toolbarScrollbarRight \
		-variable [namespace current]::Options(layout) \
		-value right \
		-tooltipvar [namespace current]::mc::UseVerticalScrollbar \
		-command [namespace code [list ChangeLayout $tb right] \
	]
	::toolbar::add $tbLayout button \
		-image $::icon::toolbarScrollbarBottom \
		-variable [namespace current]::Options(layout) \
		-value bottom \
		-tooltipvar [namespace current]::mc::UseHorizontalScrollbar \
		-command [namespace code [list ChangeLayout $tb bottom] \
	]
	
	foreach w $Vars(toolbars) {
		foreach event {ToolbarShow ToolbarHide ToolbarFlat ToolbarIcon} {
			bind $w <<$event>> [namespace code [list ToolbarShow $tb %W]]
		}
	}

	::scidc::db::subscribe gameList \
		[list [namespace current]::Update $tb] \
		[list [namespace current]::Close $tb] \
		;
}


proc HeaderMenu {menu} {
	if {[$menu index end] ni {none {}}} { $menu add separator }
	::application::twm::makeLayoutMenu [::application::twm] $menu
}


# Ohne Stellungsfilter zeigt die Liste Ansicht 0. Deren Filter wird nicht
# angetastet: MultiCursor::copyGames kopiert ganze Datenbanken ueber ihn.
proc View {pane base variant} {
	variable ${pane}::Vars

	if {$Vars(posfilter) eq "$base:$variant" && [info exists Vars(posview:$base:$variant)]} {
		return $Vars(posview:$base:$variant)
	}
	return 0
}


proc Update {path id base variant {view -1} {index -1}} {
	variable ::scidc::clipbaseName
	variable ${path}::Vars

	if {$base ne $clipbaseName && [string length [file extension $base]] == 0} { return }
	set Vars(base) "$base:$variant"
	set Vars(basename) $base
	set Vars(variant) $variant

	if {[string length $Vars(posfilter)]} {
		if {$Vars(posfilter) eq "$base:$variant" && $view == $Vars(posview:$base:$variant)} {
			# Ergebnis der Stellungssuche
			after cancel $Vars(after)
			set n [::scidc::view::count games $base $variant $view]
			set Vars(after) [after idle [list ::gamestable::update $path $base $variant $n]]
			return
		}
		if {$view > 0} { return }
		# andere Datenbank oder geaenderter Bestand: der Filter gilt nicht mehr
		set Vars(posfilter) ""
		set Vars(cql:status) ""
		set index -1
	}
	set Vars(posfilter:on) 0

	if {$view <= 0} {
		after cancel $Vars(after)

		set codec [::scidc::db::get codec $base]
		if {$Vars(codec) ne $codec} { CodecChanged $path $codec }

		if {$index == -1} {
			set n [::scidc::db::count games $base $variant]
			set Vars(after) [after idle [list ::gamestable::update $path $base $variant $n]]
		} else {
			set Vars(after) [after idle [list ::gamestable::fill $path $index [expr {$index + 1}]]]
		}
	}
}


proc Close {path base variant} {
	variable ${path}::Vars

	if {$Vars(posfilter) eq "$base:$variant"} {
		set Vars(posfilter) ""
		set Vars(posfilter:on) 0
		set Vars(cql:status) ""
	}
	array unset Vars posview:$base:$variant
	::gamestable::forget $path $base $variant
}


proc TogglePositionFilter {table} {
	variable ${table}::Vars

	set base $Vars(basename)
	set variant $Vars(variant)
	if {[string length $base] == 0} {
		set Vars(posfilter:on) 0
		return
	}

	::gamestable::activate $table none
	::gamestable::select $table none
	::gamestable::scroll $table home
	set Vars(cql:status) ""

	if {!$Vars(posfilter:on)} {
		set Vars(posfilter) ""
		set n [::scidc::db::count games $base $variant]
		::gamestable::update $table $base $variant $n
		return
	}

	if {![info exists Vars(posview:$base:$variant)]} {
		set Vars(posview:$base:$variant) \
			[::scidc::view::new $base $variant unused unused unused unused unused slave]
	}
	set view $Vars(posview:$base:$variant)

	# vor der Suche setzen: sie meldet ihr Ergebnis ueber Update
	set Vars(posfilter) "$base:$variant"
	::widget::busyCursor on
	set rc [catch {::scidc::view::search $base $variant $view null none [list board current]} err]
	::widget::busyCursor off

	if {$rc} {
		set Vars(posfilter) ""
		set Vars(posfilter:on) 0
		::dialog::error -parent $table -message $err
		return
	}

	set n [::scidc::view::count games $base $variant $view]
	::gamestable::update $table $base $variant $n
	if {$n == 0} {
		::dialog::info -parent $table -message $mc::NoGameWithPosition
	}
}


# CQL-Suche: Ergebnis in derselben Ansicht wie der Stellungsfilter. Liefert
# {ok <Treffer>} oder {error <Zeichenstelle> <Meldung>}; bei einem Fehler
# bleibt die Liste, wie sie war (die Abfrage wird vor der Suche geprueft).
proc CqlSearch {table query} {
	variable ${table}::Vars

	set base $Vars(basename)
	set variant $Vars(variant)
	if {[string length $base] == 0} {
		return [list error -1 $mc::CqlNoDatabase]
	}
	if {[string length [string trim $query]] == 0} {
		return [list error -1 $mc::CqlEmpty]
	}

	if {![info exists Vars(posview:$base:$variant)]} {
		set Vars(posview:$base:$variant) \
			[::scidc::view::new $base $variant unused unused unused unused unused slave]
	}
	set view $Vars(posview:$base:$variant)

	# vor der Suche setzen: sie meldet ihr Ergebnis ueber Update
	set previous $Vars(posfilter)
	set Vars(posfilter) "$base:$variant"
	::widget::busyCursor on
	set rc [catch {::scidc::view::cql $base $variant $view $query} res]
	::widget::busyCursor off

	if {$rc} {
		set Vars(posfilter) $previous
		return [list error {*}[CqlError $query $res]]
	}

	set Vars(posfilter:on) 0
	::gamestable::activate $table none
	::gamestable::select $table none
	::gamestable::scroll $table home
	::gamestable::update $table $base $variant $res
	return [list ok $res]
}


proc CqlReset {table} {
	variable ${table}::Vars

	set base $Vars(basename)
	set variant $Vars(variant)
	set Vars(posfilter) ""
	set Vars(posfilter:on) 0
	if {[string length $base] == 0} { return }
	::gamestable::activate $table none
	::gamestable::select $table none
	::gamestable::scroll $table home
	::gamestable::update $table $base $variant [::scidc::db::count games $base $variant]
}


# "CQL <Name> at <Stelle>" -> {<Zeichenstelle> <Meldung>}. Die Stelle zaehlt
# Bytes der UTF-8-Abfrage, das Textfeld zaehlt Zeichen.
proc CqlError {query msg} {
	if {![regexp {CQL ([A-Za-z_]+) at ([0-9]+)} $msg -> name offset]} {
		return [list -1 $msg]
	}
	set bytes [encoding convertto utf-8 $query]
	set chars [string length [encoding convertfrom utf-8 [string range $bytes 0 [expr {$offset - 1}]]]]
	if {[info exists mc::CqlError($name)]} {
		set text $mc::CqlError($name)
	} else {
		set text [string map {_ " "} $name]
	}
	return [list $chars [format $mc::CqlErrorAt [expr {$chars + 1}] $text]]
}


proc CqlDialog {table} {
	variable ${table}::Vars

	set dlg $table.cql
	if {[winfo exists $dlg]} {
		wm deiconify $dlg
		raise $dlg
		focus $dlg.top.text
		return
	}

	tk::toplevel $dlg -class Scidc
	wm withdraw $dlg
	set title $mc::CqlSearch
	if {[string length $Vars(basename)]} {
		append title " – " [::util::databaseName $Vars(basename)]
	}
	wm title $dlg $title
	wm transient $dlg [winfo toplevel $table]

	set top [ttk::frame $dlg.top -padding 8]
	pack $top -fill both -expand yes

	ttk::label $top.label -textvariable [namespace current]::mc::CqlQuery
	set t [tk::text $top.text \
		-height 8 \
		-width 60 \
		-wrap word \
		-undo yes \
		-font TkFixedFont \
		-background [::colors::lookup tlistbox,background] \
		-foreground [::colors::lookup tlistbox,foreground] \
		-insertbackground [::colors::lookup tlistbox,foreground] \
		-yscrollcommand [list $top.sb set] \
	]
	ttk::scrollbar $top.sb -command [list $t yview]
	$t tag configure error \
		-foreground [::colors::lookup darkred] \
		-underline 1 \
		;
	ttk::label $top.status \
		-textvariable [namespace current]::${table}::Vars(cql:status) \
		-wraplength 440 \
		-justify left \
		;

	grid $top.label  -row 0 -column 0 -columnspan 2 -sticky w
	grid $t          -row 1 -column 0 -sticky nsew -pady {4 4}
	grid $top.sb     -row 1 -column 1 -sticky ns -pady {4 4}
	grid $top.status -row 2 -column 0 -columnspan 2 -sticky w
	grid columnconfigure $top 0 -weight 1
	grid rowconfigure $top 1 -weight 1

	$t insert end $Vars(cql:query)
	# Eingabe bleibt im Textfeld: der Dialog bindet <Return> an die Vorgabe
	bind $t <Return> {%W insert insert \n; %W see insert; break}
	bind $t <Control-Return> "[namespace code [list CqlRun $table]]; break"
	bind $t <<Modified>> [list $t tag remove error 1.0 end]

	::widget::dialogButtons $dlg {close reset help} -default close
	::widget::dialogButtonAdd $dlg search [namespace current]::mc::CqlSearchButton {} -position start
	$dlg.search configure -command [namespace code [list CqlRun $table]]
	$dlg.reset configure -command [namespace code [list CqlResetDialog $table]]
	$dlg.close configure -command [namespace code [list CqlClose $table]]
	$dlg.help configure -command [list ::help::open .application CQL-Syntax]
	wm protocol $dlg WM_DELETE_WINDOW [namespace code [list CqlClose $table]]

	::util::place $dlg -parent [winfo toplevel $table] -position center
	wm deiconify $dlg
	focus $t
}


proc CqlRun {table} {
	variable ${table}::Vars

	set t $table.cql.top.text
	set query [string trimright [$t get 1.0 end]]
	set Vars(cql:query) $query
	$t tag remove error 1.0 end

	lassign [CqlSearch $table $query] status value message
	if {$status eq "ok"} {
		switch -- $value {
			0			{ set Vars(cql:status) $mc::CqlNoResult }
			1			{ set Vars(cql:status) $mc::CqlFoundOne }
			default	{ set Vars(cql:status) [format $mc::CqlFound [::locale::formatNumber $value]] }
		}
	} else {
		set Vars(cql:status) $message
		if {$value >= 0} {
			# markiert bis zum naechsten Trenner (wordend endete an ":")
			set first "1.0 + $value chars"
			set last [$t search -regexp {[ \t\n()]} "$first + 1c" end]
			if {[string length $last] == 0} { set last "end - 1c" }
			$t tag add error $first $last
			$t mark set insert "1.0 + $value chars"
			$t see insert
		}
		focus $t
	}
}


proc CqlResetDialog {table} {
	variable ${table}::Vars

	CqlReset $table
	set Vars(cql:status) $mc::CqlReset
}


proc CqlClose {table} {
	variable ${table}::Vars

	if {[winfo exists $table.cql]} {
		set Vars(cql:query) [string trimright [$table.cql.top.text get 1.0 end]]
		destroy $table.cql
	}
}


proc CodecChanged {path newCodec} {
	variable ${path}::Vars

	set Vars(codec) $newCodec
	# we have to clear the country column if the codec is changing
	::gamestable::clearColumn $path whiteCountry
	::gamestable::clearColumn $path blackCountry
	::gamestable::clearColumn $path eventCountry
}


proc AfterTWM {twm} {
	variable ${twm}::Priv
	variable ${Priv(table)}::Vars

	if {[info exists Vars(minsize)]} {
		GenerateTableMinSizeEvent $Priv(table)
	}
}


proc ChangeLayout {table dir} {
	variable ${table}::Vars
	variable Options

	if {$Options(layout) eq $dir} { return }
	set Options(layout) [expr {$Options(layout) eq "right" ? "bottom" : "right"}]
	lassign [::gamestable::changeLayout $table $Options(layout)] width height

	if {[llength $width]} {
		lassign $Vars(minsize) minwidth minheight gridsize
		incr minwidth $width
		incr minheight $height
		set Vars(minsize) [list $minwidth $minheight $gridsize]
		GenerateTableMinSizeEvent $table
	}
}


proc ToolbarShow {table w} {
	GenerateTableMinSizeEvent $table
}


proc GenerateTableMinSizeEvent {table} {
	variable ${table}::Vars

	update idletasks
	set parent [winfo parent [winfo parent [winfo parent $table]]]
	event generate $parent <<TableMinSize>> -data $Vars(minsize) -when tail
}


proc TableMinSize {table minsize} {
	variable ${table}::Vars

	lassign $minsize minsize gridsize
	lassign $minsize minwidth minheight
	set Vars(minsize) [list $minwidth $minheight $gridsize]
	GenerateTableMinSizeEvent $table
}


proc Control {table action} {
	variable ${table}::Vars

	::tooltip::hide

	switch $action {
		start		{ ::gamestable::scroll $table home }
		end		{ ::gamestable::scroll $table end }
		stop		{ ::gamestable::scroll $table selection }
		back		{ ::gamestable::scroll $table back }
		forward	{ ::gamestable::scroll $table forward }
	}
}


proc Goto {table number} {
	variable ${table}::Vars

	set number [string trim $number]
	if {[string length $number] == 0} { return }
	set entered $number
	set number [::locale::toNumber $number]

	if {[string is integer -strict $number]} {
		if {$number > 0} {
			set view [View $table $Vars(basename) $Vars(variant)]
			set index [::scidc::db::get gameIndex [expr {$number - 1}] $view]
			if {$index >= 0} {
				::gamestable::see $table $index
				::gamestable::focus $table
				::gamestable::activate $table [::gamestable::indexToRow $table $index]
				return
			}
		}
		# Seit 26.12.06-b14: auch eine Partie, die der Filter ausblendet, ist
		# "nicht in dieser Liste" (gameIndex liefert dann -1).
		::dialog::error -parent $table -message [format $mc::NoSuchGameNumber $entered]
	} else {
		::dialog::error -parent $table -message $mc::NumberExpected
	}
}


proc WriteTableOptions {chan variant {id "games"}} {
	variable TableOptions
	variable Tables

	if {$id ne "games"} { return }

	foreach table $Tables {
		set id [::application::twm::getId $table]
		if {[info exists TableOptions($variant:$id)]} {
			puts $chan "::scrolledtable::setOptions db:games:$id {"
			::options::writeArray $chan $TableOptions($variant:$id)
			puts $chan "}"
		}
	}
}
::options::hookTableWriter [namespace current]::WriteTableOptions


proc WriteOptions {chan} {
	::options::writeItem $chan [namespace current]::Options
}
::options::hookWriter [namespace current]::WriteOptions


proc SaveOptions {twm variant} {
	variable TableOptions

	set id [::application::twm::getId $twm]
	set TableOptions($variant:$id) [::scrolledtable::getOptions db:games:$id]
}


proc RestoreOptions {twm variant} {
	variable TableOptions

	set id [::application::twm::getId $twm]
	::scrolledtable::setOptions db:games:$id $TableOptions($variant:$id)
}


proc CompareOptions {twm variant} {
	variable TableOptions

	set id [::application::twm::getId $twm]
	if {[::scrolledtable::countOptions db:games:$id] == 0} { return true }
	set lhs $TableOptions($variant:$id)
	set rhs [::scrolledtable::getOptions db:games:$id]
	return [::table::equal $lhs $rhs]
}


::options::hookSaveOptions \
	[namespace current]::SaveOptions \
	[namespace current]::RestoreOptions \
	[namespace current]::CompareOptions \
	;

} ;# namespace games
} ;# namespace database
} ;# namespace application

# vi:set ts=3 sw=3:
