# ======================================================================
# Author : $Author$
# Version: $Revision: 1523 $
# Date   : $Date: 2018-09-17 12:11:58 +0000 (Mon, 17 Sep 2018) $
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

::util::source export-dialog

namespace eval export {
namespace eval mc {

set FileSelection				"&File Selection"
set OptionsSetup				"&Options"
set TagsSetup					"&Tags"
set CommentsSetup				"&Comments"

set SelectExportedTags		"Selection of exported tags"
set ExcludeAllTags			"Exclude all tags"
set IncludeAllTags			"Include all tags"
set ExtraTags					"All other extra tags"
set NoComments					"No comments"
set AllLanguages				"All languages"
set SelectLanguages			"Selected languages"
set LanguageSelection		"Language selection"
set GameDoesNotHaveComments "This game does not contain comments."

set LanguageSelectionDescr	"The checkbox (right side from combo box) has the meaning 'significant'.\n\nLanguages marked as 'significant' will always be exported.\n\nIf the game includes none of the languages marked as 'significant' then the first available language will be exported."

set ExportDatabase			"Export database"
set ExportDatabaseVariant	"Export database - variant %s"
set ExportDatabaseTitle		"Export Database '%s'"
set ExportCurrentGameTitle	"Export Current Game"
set ExportingDatabase		"Exporting %s to file %s"
set Export						"Export"
set NoGamesExported			"No games exported."
set ExportedGames				"%s game(s) exported"
set NoGamesForExport			"No games for export."
set ResetDefaults				"Reset to defaults"
set DatabaseIsOpen			"The destination database '%s' is open, this means that the destination database will be emptied before the export is starting. Export anyway?"
set DatabaseIsOpenDetail	"If you want to append instead you should use a Drag&Drop operation inside the database switcher."
set DatabaseIsReadonly		"The destination database '%s' is already existing, and you don't have permissions for overwriting."
set ExportGamesFromTo		"Export games from '%src' to '%dst'"
set IllegalRejected			"%s game(s) rejected due to illegal moves"

set Figurines					"Figurines"

set FormatName(scidb)		"Scidb"
set FormatName(scid)			"Scid"
set FormatName(pgn)			"PGN"

set Option(pgn,include_varations)						"Export variations"
set Option(pgn,include_comments)							"Export comments"
set Option(pgn,include_moveinfo)							"Export move information (as comments)"
set Option(pgn,include_marks)								"Export marks (as comments)"
set Option(pgn,use_scidb_import_format)				"Use Scidb import format"
set Option(pgn,use_chessbase_format)					"Use ChessBase format"
set Option(pgn,use_strict_pgn_standard)				"Use strict PGN standard"
set Option(pgn,include_opening_tag)						"Write tags 'Opening', 'Variation', 'Subvariation'"
set Option(pgn,include_setup_tag)						"Write tag 'Setup' (if needed)"
set Option(pgn,include_variant_tag)						"Write tag 'Variant' (if needed)"
set Option(pgn,include_position_tag)					"Write tag 'Position' (if needed)"
set Option(pgn,exclude_extra_tags)						"Exclude extraneous tags"
set Option(pgn,indent_variations)						"Indent variations"
set Option(pgn,indent_comments)							"Indent comments"
set Option(pgn,column_style)								"Column style (one move per line)"
set Option(pgn,symbolic_annotation_style)				"Symbolic annotation style (!, !?)"
set Option(pgn,extended_symbolic_style)				"Extended symbolic annotation style (+=, +/-)"
set Option(pgn,convert_null_moves)						"Convert null moves to comments"
set Option(pgn,space_after_move_number)				"Add space after move numbers"
set Option(pgn,shredder_fen)								"Write Shredder-FEN (default is X-FEN)"
set Option(pgn,convert_lost_result_to_comment)		"Write comment for result '0-0'"
set Option(pgn,write_any_rating_as_elo)				"Write any rating as ELO"
set Option(pgn,append_mode_to_event_type)				"Add mode after event type"
set Option(pgn,comment_to_html)							"Write comment in HTML style"
set Option(pgn,exclude_games_with_illegal_moves)	"Exclude games with illegal moves"
set Option(pgn,use_utf8_encoding)						"Use UTF-8 encoding"

} ;# namespace mc

namespace eval si3 {
	# Annotator, EventDate und White/BlackCountry seit 26.12.19-b10: der
	# si3-Encoder liess sie bis dahin stets weg, sie standen hier nicht zur Wahl.
	# Neue Schluessel muessen in die Vorgabe, sonst setzt BuildFrame sie bei
	# gespeicherter Auswahl auf 0.
	array set DefaultTags {
		Annotator			1
		Board					1
		EventCountry		1
		EventDate			1
		EventType			1
		FICSGamesDBGameNo	1
		Mode					1
		Remark				1
		Source				1
		TimeControl			1
		TimeMode				1
		Variant				1
		Termination			1
		White/BlackClock	1
		White/BlackCountry	1
		White/BlackFideId	1
		White/BlackTitle	1
	}
}
namespace eval sci {
	# White/BlackRatingDiff seit 26.12.06-b33 in der Vorgabe: die Wertungsaenderung
	# gehoert bei Online-Partien zum Datensatz und ging beim Export sonst verloren.
	array set DefaultTags {
		Board							1
		BughouseDBGameNo			1
		EventCategory				1
		EventRounds					1
		FICSGamesDBGameNo			1
		Remark						1
		Source						1
		SourceDate					1
		TimeControl					1
		White/BlackClock			1
		White/BlackRatingDiff	1
		White/BlackTeam			1
		White/BlackTeamCountry	1
	}
}

namespace eval si3 { array set Tags [array get DefaultTags] }
namespace eval sci { array set Tags [array get DefaultTags] }

variable Info

# NOTE: order must coincide with flags in db::Writer/db::PgnWriter.
array set Flags {
	pgn,include_varations						 0
	pgn,include_comments							 1
	pgn,include_annotation						 2
	pgn,include_moveinfo							 3
	pgn,include_marks								 4
	pgn,include_termination_tag				 5
	pgn,include_mode_tag							 6
	pgn,include_opening_tag						 7
	pgn,include_setup_tag						10
	pgn,include_variant_tag						11
	pgn,include_position_tag					12
	pgn,include_time_mode_tag					13
	pgn,exclude_extra_tags						14
	pgn,indent_variations						15
	pgn,indent_comments							16
	pgn,column_style								17
	pgn,symbolic_annotation_style				18
	pgn,extended_symbolic_style				29
	pgn,convert_null_moves						20
	pgn,space_after_move_number				21
	pgn,shredder_fen								22
	pgn,convert_lost_result_to_comment		23
	pgn,append_mode_to_event_type				24
	pgn,comment_to_html							25
	pgn,use_chessbase_format					26
	pgn,use_scidb_import_format				27
	pgn,use_utf8_encoding						28
	pgn,use_strict_pgn_standard				29
	pgn,write_any_rating_as_elo				30
	pgn,exclude_games_with_illegal_moves	31
}

array set Defaults {
	scid,comments,languages							{{*} {} {} {} {} {} {}}
	scidb,comments,languages						{{*} {} {} {} {} {} {}}

	pgn,flag,include_varations						1
	pgn,flag,include_comments						1
	pgn,flag,include_annotation					1
	pgn,flag,include_moveinfo						1
	pgn,flag,include_marks							1
	pgn,flag,include_termination_tag				1
	pgn,flag,include_mode_tag						1
	pgn,flag,include_opening_tag					1
	pgn,flag,include_setup_tag						1
	pgn,flag,include_variant_tag					1
	pgn,flag,include_position_tag					1
	pgn,flag,include_time_mode_tag				1
	pgn,flag,exclude_extra_tags					0
	pgn,flag,indent_variations						1
	pgn,flag,indent_comments						0
	pgn,flag,column_style							0
	pgn,flag,symbolic_annotation_style			1
	pgn,flag,extended_symbolic_style				0
	pgn,flag,convert_null_moves					0
	pgn,flag,space_after_move_number				0
	pgn,flag,shredder_fen							0
	pgn,flag,convert_lost_result_to_comment	1
	pgn,flag,map_lost_result_to_unknown			1
	pgn,flag,append_mode_to_event_type			0
	pgn,flag,use_chessbase_format					0
	pgn,flag,comment_to_html						0
	pgn,flag,use_scidb_import_format				0
	pgn,flag,use_utf8_encoding						0
	pgn,flag,use_strict_pgn_standard				0
	pgn,flag,write_any_rating_as_elo				0
	pgn,flag,exclude_games_with_illegal_moves	0

	pgn,comments,languages							{{*} {} {} {} {} {} {}}
}

array set Values [array get Defaults]

set Values(Type)					pgn
set Values(Types)					{pgn}

set Values(pgn,encoding)		iso8859-1
set Values(scid,encoding)		utf-8
set Values(scidb,encoding)		utf-8

array set Fields {
	pgn	{	include_varations include_comments include_moveinfo include_marks indent_variations
				indent_comments convert_lost_result_to_comment use_scidb_import_format
				use_chessbase_format use_strict_pgn_standard append_mode_to_event_type
				symbolic_annotation_style extended_symbolic_style shredder_fen column_style
				convert_null_moves write_any_rating_as_elo comment_to_html space_after_move_number
				include_opening_tag include_setup_tag include_variant_tag include_position_tag
				exclude_extra_tags exclude_games_with_illegal_moves use_utf8_encoding
			}
	scid	{}
}


proc open {parent args} {
	variable icon::32x32::IconPGN
	variable ::scidc::clipbaseName
	variable Info
	variable Values

	array set opts $args
	array unset Info
	set Info(base) $opts(-base)
	set Info(variant) $opts(-variant)
	set Info(extension) $opts(-extension)
	if {[info exists opts(-view)]} { set Info(view) $opts(-view) }
	if {[info exists opts(-name)]} { set Info(name) $opts(-name) }
	if {[info exists opts(-index)]} { set Info(index) $opts(-index) }
	if {[info exists opts(-title)]} { set Info(title) $opts(-title) }
	if {[info exists opts(-languages)]} { set Info(languages) $opts(-languages) }
	if {[info exists opts(-preferred)]} { set Info(preferred) $opts(-preferred) }
	if {[info exists Info(languages)] && ![info exists Info(preferred)]} {
		set Info(preferred) {}
	}
	unset opts

	if {	![info exists Info(index)]
		&& [::scidc::view::count games $Info(base) $Info(variant) $Info(view)] == 0} {
		::dialog::info -parent $parent -message $mc::NoGamesForExport
		return
	}

	set Info(after) {}

	set dlg [tk::toplevel $parent.export -class Dialog]
	bind $dlg <Alt-Key> [list tk::AltKeyInDialog $dlg %A]
#	if {$closeViewAfterExit} { bind $dlg <Destroy> [namespace code CloseView] }
	wm withdraw $dlg
	set top [ttk::frame $dlg.top]
	pack $top

	array set icons [list          \
		scidb	$::icon::32x32::logo  \
		scid	$::icon::32x32::scid3 \
		pgn	$IconPGN              \
	]
	set bwd 2

	if {[info exists Info(index)]} {
		set Values(Types) {pgn}
		set Values(Type) pgn
		set tabs {	options OptionsSetup
						comment CommentsSetup}
		if {[info exists Info(title)]} {
			set initialfile "$::mc::Game-$Info(title)"
		} else {
			set initialfile "$::mc::Game-$Info(index)"
		}
	} else {
		set Values(Type) scidb
		set Values(Types) {scidb scid pgn}
		# Scid-Datenbanken nehmen nur Normal und Three-Check auf
		# (db::Database, Vorbedingung in db_database.cpp). Bis 26.12.08-b4 bot
		# der Dialog "Scid" auch fuer Crazyhouse & Co. an, das Exportieren
		# endete mit einer Vorbedingungsverletzung.
		if {$Info(variant) ni {Normal ThreeCheck}} {
			set Values(Types) {scidb pgn}
		}
		set tabs {	options OptionsSetup
						tags_si3 TagsSetup
						tags_sci TagsSetup
						comment CommentsSetup}
		set initialfile [file rootname [file tail $Info(base)]]
		if {$initialfile eq $clipbaseName} { set initialfile $::util::clipbaseName }
	}

	set height [llength $Values(Types)]
	set list [::tlistbox $top.list -height $height -usescroll no -padx 10 -pady 7 -ipady 4]
	pack $list -expand yes -fill both
	$list addcol combined -id item
	foreach type $Values(Types) {
		$list insert [list [list $icons($type) $mc::FormatName($type)]]
		set Info($type,flags) 0
	}
	$list resize

	set nb [ttk::notebook $top.nb -takefocus 1]
	bind $list <<ListboxSelect>> [namespace code [list Select $nb %d]]
	bind $nb <ButtonPress-1> [list focus $nb]
	ttk::notebook::enableTraversal $nb
	lappend opts -okcommand [namespace code [list DoExport $parent $dlg]]
	lappend opts -cancelcommand [list destroy $dlg]
	lappend opts -parent $nb
	lappend opts -embed 1
	# Kein eigenes -validatecommand: fsbox setzt dann ValidateFile ein (wie bei
	# jeder Dateiauswahl hier), und DoExport prueft Schreibrecht und Nur-Lesen.
	lappend opts -initialfile $initialfile
	lappend opts -filetypes {{dummy .___}}
	lappend opts -width 720
	lappend opts -class export
	set Info(fsbox) [::dialog::saveFile {*}$opts]
	$nb add $Info(fsbox) -sticky nsew
	::widget::notebookTextvarHook $nb $Info(fsbox) [namespace current]::mc::FileSelection

	foreach {tab var} $tabs {
		set f [ttk::frame $nb.$tab]
		$nb add $f -sticky nsew
		::widget::notebookTextvarHook $nb $f [namespace current]::mc::$var
		set Info(build-$tab) 1
	}

	grid [options::BuildFrame $nb.options.f] -row 1 -column 1 -sticky nsew
	grid rowconfigure $nb.options 1 -weight 1

	grid $list	-row 1 -column 1 -sticky ns
	grid $nb		-row 1 -column 3 -sticky nsew
	
	grid columnconfigure $top {0 2 4} -minsize $::theme::padding
	grid rowconfigure $top {0 2} -minsize $::theme::padding

	set index [lsearch -exact $Values(Types) $Values(Type)]
	Select $nb $index
	$list select $index

	wm withdraw $dlg
	if {[info exists Info(index)]} {
		set title "$mc::ExportCurrentGameTitle (#$Info(index))"
	} else {
		set title [format $mc::ExportDatabaseTitle $Info(name)]
	}
	wm title $dlg $title
	wm protocol $dlg WM_DELETE_WINDOW [list destroy $dlg]
	wm resizable $dlg false false
	wm transient $dlg $parent
	::util::place $dlg -parent [winfo toplevel $parent] -position center
	wm deiconify $dlg

	ttk::grabWindow $dlg
	tkwait window $dlg
	ttk::releaseGrab $dlg
}


proc buildPgnOptionsFrame {parent} {
	return [options::BuildFrame $parent.options]
}


proc getPgnFlags {} {
	variable Flags
	variable Values

	set flags 0
	foreach attr [array names Flags] {
		if {$Values(pgn,flag,[lindex [split $attr ,] 1])} {
			set flags [expr {$flags | [Pow2 $Flags($attr)]}]
		}
	}
	return $flags
}


proc testUTF8Flag {} {
	variable Values
	return $Values(pgn,flag,use_utf8_encoding)
}


proc Pow2 {x} { return [expr {1 << $x}] }
namespace export Pow2


namespace eval options {

namespace import [namespace parent]::Pow2


proc Exclude {type flag} {
	variable [namespace parent]::Info
	variable [namespace parent]::Flags

	set Info($type,flags) [expr {$Info($type,flags) & ~[Pow2 $Flags($type,$flag)]}]
}


proc BuildFrame {w} {
	variable [namespace parent]::Flags
	variable [namespace parent]::Values
	variable [namespace parent]::Fields
	variable [namespace parent]::Info

	ttk::frame $w -takefocus 0
	set flags [Pow2 $Flags(pgn,include_annotation)]
	set count 0
	set nrows [expr {([llength $Fields(pgn)] + 1)/2}]

	foreach field $Fields(pgn) {
		ttk::checkbutton $w.$field \
			-variable [namespace parent]::Values(pgn,flag,$field) \
			-text [set [namespace parent]::mc::Option(pgn,$field)] \
			-command [namespace code [list SetupFlags $w pgn]] \
			;
		set row [expr {2*($count % $nrows) + 3}]
		set col [expr {2*($count / $nrows) + 1}]
		grid $w.$field -row $row -column $col -sticky we
		incr count
	}
	set Info(options:nrows) $nrows
	set parent [winfo parent $w]

	if {[winfo toplevel $parent] eq $parent} {
		::widget::dialogButtons $parent reset
		$parent.reset configure -command [namespace code [list ResetFlags $w pgn]]
		::tooltip::tooltip $parent.reset [namespace parent]::mc::ResetDefaults
		incr count 2
		grid rowconfigure $w $count -minsize $::theme::padding
		bind $w <FocusIn> { focus [tk_focusNext %W] }
	} else {
		set var [namespace parent]::mc::ResetDefaults
		set b [ttk::frame $w.buttons]
		ttk::button $b.reset -text [set $var] -command [namespace code [list ResetFlags $w pgn]]
		if {$count % 2} { incr count }
		incr count 2
		grid $b.reset -row 0 -column 0 -sticky w
		grid columnconfigure $b 1 -minsize $::theme::padding
		grid $b -row [expr {$count + 1}] -column 1 -columnspan 3 -sticky w
		grid rowconfigure $w $count -minsize [expr {2*$::theme::padding}]
	}

	for {set i 0} {$i < $count} {incr i 2} { lappend rows $i }
	grid rowconfigure $w $rows -minsize $::theme::padding
	grid rowconfigure $w [expr {$count + 2}] -minsize $::theme::padding
	grid columnconfigure $w {0 4} -minsize $::theme::padding
	grid columnconfigure $w 2 -minsize [expr {2*$::theme::padding}]
	SetupFlags $w pgn

	return $w
}


proc ResetFlags {w type} {
	variable [namespace parent]::Defaults
	variable [namespace parent]::Values

	foreach field [array names Defaults -glob $type,flag,*] {
		set Values($field) $Defaults($field)
	}

	if {$type eq"pgn"} {
		SetupFlags $w $type
	}
}


proc SetupFlags {w type} {
	variable [namespace parent]::Values
	variable [namespace parent]::Info
	variable [namespace parent]::Flags
	variable [namespace parent]::Fields

	set flags 0
	foreach field $Fields($type) {
		if {$Values($type,flag,$field)} {
			set flags [expr {$flags | [Pow2 $Flags($type,$field)]}]
		}
	}
	set Info($type,flags) $flags

	switch $type {
		pgn {
			if {$Values(pgn,flag,use_chessbase_format) || $Values(pgn,flag,use_scidb_import_format)} {
				if {$Values(pgn,flag,use_scidb_import_format)} {
					$w.use_chessbase_format configure -state disabled
					$w.use_scidb_import_format configure -state normal
					$w.use_strict_pgn_standard configure -state disabled
					$w.write_any_rating_as_elo configure -state disabled
				} else {
					$w.use_chessbase_format configure -state normal
					$w.use_scidb_import_format configure -state disabled
					$w.use_strict_pgn_standard configure -state disabled
				}
				foreach field $Fields(pgn) {
					switch $field {
						use_chessbase_format -
						use_scidb_import_format -
						use_strict_pgn_standard -
						exclude_games_with_illegal_moves -
						column_style -
						indent_comments -
						indent_variations -
						space_after_move_number -
						include_opening_tag -
						write_any_rating_as_elo {}
						default { $w.$field configure -state disabled }
					}
				}
			} elseif {$Values(pgn,flag,use_strict_pgn_standard)} {
				$w.use_strict_pgn_standard configure -state normal
				foreach field $Fields(pgn) {
					switch $field {
						include_varations -
						include_comments -
						include_moveinfo -
						include_marks -
						include_variant_tag -
						append_mode_to_event_type -
						symbolic_annotation_style -
						use_strict_pgn_standard -
						exclude_games_with_illegal_moves -
						column_style -
						indent_comments -
						indent_variations -
						space_after_move_number -
						include_opening_tag -
						write_any_rating_as_elo {}
						default { $w.$field configure -state disabled }
					}
				}
			} else {
				foreach field $Fields(pgn) { $w.$field configure -state normal }
				if {$Values(pgn,flag,symbolic_annotation_style)} {
					$w.extended_symbolic_style configure -state normal
				} else {
					$w.extended_symbolic_style configure -state disabled
					Exclude pgn extended_symbolic_style
				}
				if {$Values(pgn,flag,exclude_games_with_illegal_moves)} {
					set flags [expr {$flags & ~[Pow2 $Flags($type,$field)]}]
				}
			}
		}
	}
}

} ;# namespace options


namespace eval tags_si3 { proc BuildFrame {w} { [namespace parent]::tags::BuildFrame $w } }
namespace eval tags_sci { proc BuildFrame {w} { [namespace parent]::tags::BuildFrame $w } }


namespace eval tags {

proc BuildFrame {w} {
	variable [namespace parent]::Values

	switch $Values(Type) {
		scid	{ set type si3 }
		scidb	{ set type sci }
	}

	variable [namespace parent]::${type}::Tags

	set extraTags [lsort [::scidc::misc::extraTags $type]]
	set tagList {}

	foreach tag $extraTags {
		if {[string match White* $tag]} {
			set blackTag "Black[string range $tag 5 end]"
			if {$blackTag in $extraTags} {
				lappend tagList "White/$blackTag"
			} else {
				lappend tagList $tag
			}
		} elseif {[string match Black* $tag]} {
			set whiteTag "White[string range $tag 5 end]"
			if {$whiteTag ni $extraTags} { lappend tagList $tag }
		} else {
			lappend tagList $tag
		}
	}
	set tagList [lsort -ascii $tagList]
	lappend tagList ExtraTag

	ttk::label $w.header -textvar [namespace parent]::mc::SelectExportedTags
	set font [$w.header cget -font]
	if {[llength $font] == 0} { set font TkDefaultFont }
	set bold [list [font configure $font -family]  [font configure $font -size] bold]
	$w.header configure -font $bold
	grid $w.header -row 1 -column 1 -columnspan 5 -sticky w

	set nrows [expr {([llength $tagList] + 2)/3}]
	set lastRow [expr {2*$nrows + 3}]
	set count 0

	foreach tag $tagList {
		if {![info exists Tags($tag)]} { set Tags($tag) 0 }
		set btn $w.[string tolower $tag 0 0]
		if {$tag eq "ExtraTag"} {
			set text [set [namespace parent]::mc::ExtraTags]
			set row [expr {$lastRow - 2}]
		} else {
			set text $tag
			set row [expr {2*($count % $nrows) + 3}]
		}
		ttk::checkbutton $btn \
			-text $text \
			-variable [namespace parent]::${type}::Tags($tag) \
			;
		set col [expr {2*($count/$nrows) + 1}]
		grid $btn -row $row -column $col -sticky w
		incr count
	}

	foreach tag [array names Tags] {
		if {$tag ni $tagList} { array unset Tags $tag }
	}

	ttk::frame $w.buttons
	grid $w.buttons -row $lastRow -column 1 -columnspan 5 -sticky w

	ttk::button $w.buttons.include \
		-textvar [namespace parent]::mc::IncludeAllTags \
		-command [namespace code [list ResetTags $type 1]] \
		;
	ttk::button $w.buttons.exclude \
		-textvar [namespace parent]::mc::ExcludeAllTags \
		-command [namespace code [list ResetTags $type 0]] \
		;
	ttk::button $w.buttons.reset \
		-textvar [namespace parent]::mc::ResetDefaults \
		-command [namespace code [list ResetTags $type -1]] \
		;
	grid $w.buttons.include -row 0 -column 0
	grid $w.buttons.exclude -row 0 -column 2
	grid $w.buttons.reset   -row 0 -column 4
	grid columnconfigure $w.buttons {1 3} -minsize $::theme::padding

	for {set i 2} {$i <= $lastRow} {incr i 2} { lappend rows $i }
	grid rowconfigure $w $rows -minsize $::theme::padding
	set rows [list 0 2 [expr {$lastRow - 1}] [expr {$lastRow + 1}]]
	grid rowconfigure $w $rows -minsize [expr {2*$::theme::padding}]
	grid columnconfigure $w {0 6} -minsize $::theme::padding
	grid columnconfigure $w {2 4} -minsize [expr {4*$::theme::padding}]

	return $w
}


proc ResetTags {type value} {
	variable [namespace parent]::${type}::Tags
	variable [namespace parent]::${type}::DefaultTags

	if {$value == -1} {
		foreach tag [array names Tags] { set Tags($tag) 0 }
		array set Tags [array get DefaultTags]
	} else {
		foreach tag [array names Tags] { set Tags($tag) $value }
	}
}

} ;# namespace tags


namespace eval comment {

proc BuildFrame {pane} {
	variable [namespace parent]::Info
	variable [namespace parent]::Values

	set type $Values(Type)

	set lt [ttk::labelframe $pane.lt -text [set [namespace parent]::mc::LanguageSelection]]

	if {[info exists Info(languages)] && [llength $Info(languages)] == 0} {
		ttk::label $lt.msg -text [set [namespace parent]::mc::GameDoesNotHaveComments]
		grid $lt -row 1 -column 1 -sticky ns
		grid rowconfigure $pane {1} -weight 1
		grid columnconfigure $pane {0 2} -minsize $::theme::padding
		pack $lt.msg -padx $::theme::padding -pady $::theme::padding
		set Info(chosen) {}
		return
	}

	### Choose Languages ####################################################################
	set sel [ttk::frame $lt.selection -borderwidth 0]
	if {[info exists Info(languages)]} {
		lremove Info(languages) ""
		lremove Info(preferred) ""
		# die Wahl fuer eine einzelne Partie steht in Info(chosen), nicht in
		# Values: Values wird gespeichert und traegt dort die Liste des
		# Datenbankexports
		set Info(chosen) {}
		set row 1
		grid rowconfigure $sel 0 -minsize $::theme::padding
		foreach lang $Info(languages) {
			set country [set ::mc::langToCountry($lang)]
			set flag $::country::icon::flag($country)
			set Info(lang:check:$lang) $sel.lang$lang
			set Info(lang:check:$lang:value) [expr {$lang in $Info(preferred)}]
			if {$Info(lang:check:$lang:value)} { lappend Info(chosen) $lang }
			ttk::checkbutton $sel.lang$lang \
				-compound left \
				-text [::encoding::languageName $lang] \
				-image $flag \
				-variable [namespace parent]::Info(lang:check:$lang:value) \
				-command [namespace code [list AddRemoveLang $lang]] \
				;
			grid $sel.lang$lang -row $row -column 1 -sticky ew
			grid rowconfigure $sel [expr {$row + 1}] -minsize $::theme::padding
			incr row 2
		}
		grid columnconfigure $sel {0 2} -minsize $::theme::padding
		if {[llength $Info(preferred)] == 0} {
			set mode none
		} elseif {[llength $Info(languages)] == [llength $Info(preferred)]} {
			set mode all
		} else {
			set mode ""
		}
		set Info(lang,comments,languages) $mode
	} else {
		set row 1
		set n [llength $Values($type,comments,languages)]
		for {set i 1} {$i < $n} {incr i} {
			set Info(lang:box$i) $sel.list$i
			set Info(lang:check$i) $sel.check$i
			set Info(lang:check$i:value) 0
			ttk::label $sel.no$i -text "$i."
			::languagebox $sel.list$i -none [expr {$i > 1}] -width 0
			ttk::checkbutton $sel.check$i -variable [namespace parent]::Info(lang:check$i:value)
			bind $sel.list$i <<ComboboxCurrent>> +[namespace code [list UpdateLanguages $i]]
			grid $sel.no$i    -row $row -column 1 -sticky w
			grid $sel.list$i  -row $row -column 3 -sticky ew
			grid $sel.check$i -row $row -column 5 -sticky ew
			incr row 2
		}
		grid rowconfigure $sel {2 4 6 8 10} -minsize $::theme::padding
		grid columnconfigure $sel {2 4} -minsize $::theme::padding
		grid columnconfigure $sel {3} -weight 1
		set Info(lang,comments,languages) $Values($type,comments,languages)
	}

	ttk::separator $lt.sep
	ttk::radiobutton $lt.none \
		-text [set [namespace parent]::mc::NoComments] \
		-variable [namespace parent]::Info(lang,comments,languages) \
		-command [namespace code ConfigureWidgets] \
		-value none \
		;
	ttk::radiobutton $lt.all \
		-text [set [namespace parent]::mc::AllLanguages] \
		-variable [namespace parent]::Info(lang,comments,languages) \
		-command [namespace code ConfigureWidgets] \
		-value all \
		;
	ttk::radiobutton $lt.select \
		-text [set [namespace parent]::mc::SelectLanguages] \
		-variable [namespace parent]::Info(lang,comments,languages) \
		-command [namespace code ConfigureWidgets] \
		-value {} \
		;

	grid $lt.none   -row 1 -column 1 -sticky we
	grid $lt.all    -row 3 -column 1 -sticky we
	grid $lt.select -row 5 -column 1 -sticky we
	grid $lt.sep    -row 7 -column 1 -sticky we
	grid $sel       -row 9 -column 1 -sticky we

	grid rowconfigure $lt {0 2 4 6 8 10} -minsize $::theme::padding

	if {![info exists Info(languages)]} {
		set Info(lang,descr) [message $lt.descr \
			-relief sunken \
			-borderwidth 1 \
			-justify left \
			-anchor nw \
			-text [set [namespace parent]::mc::LanguageSelectionDescr] \
			-width 240 \
		]
		grid $lt.descr -row 1 -column 3 -sticky nswe -rowspan 9
		grid columnconfigure $lt {0 2 4} -minsize $::theme::padding
	} else {
		grid columnconfigure $lt {0 2} -minsize $::theme::padding
	}

	### Gridding ############################################################################
	grid $lt -row 1 -column 1 -sticky ns
	grid rowconfigure $pane {0 2} -minsize $::theme::padding
	grid rowconfigure $pane {1} -weight 1
	grid columnconfigure $pane {0 2} -minsize $::theme::padding
}


proc AddRemoveLang {lang} {
	variable [namespace parent]::Info

	if {$Info(lang:check:$lang:value)} {
		if {$lang ni $Info(chosen)} {
			lappend Info(chosen) $lang
		}
	} else {
		set i [lsearch -exact $Info(chosen) $lang]
		if {$i >= 0} { set Info(chosen) [lreplace $Info(chosen) $i $i] }
	}
}


proc ConfigureWidgets {} {
	variable [namespace parent]::Info
	variable [namespace parent]::Values

	set type $Values(Type)
	set selection $Info(lang,comments,languages)

	if {[info exists Info(languages)]} {
		switch $selection {
			all	{ set Info(chosen) $Info(languages) }
			none	{ set Info(chosen) {} }
			default {
				set Info(chosen) {}
				foreach lang $Info(languages) {
					if {$Info(lang:check:$lang:value)} {
						lappend Info(chosen) $lang
					}
				}
			}
		}
	} else {
		# bis 26.12.06-b38 blieb die Wahl der Radioknoepfe hier stehen, und
		# DoExport las die alte aus Values
		lset Values($type,comments,languages) 0 $selection
	}

	if {$selection in {all none}} {
		set color gray
		set state disabled
	} else {
		set color black
		set state readonly
	}

	if {![info exists Info(languages)]} {
		$Info(lang,descr) configure -foreground $color

		set n [llength $Values($type,comments,languages)]
		for {set i 1} {$i < $n} {incr i} {
			$Info(lang:box$i) configure -state $state
			$Info(lang:check$i) configure -state $state
		}
	} else {
		foreach lang $Info(languages) {
			$Info(lang:check:$lang) configure -state $state
		}
	}
}


proc Setup {{pane ""}} {
	variable [namespace parent]::Info
	variable [namespace parent]::Values

	if {[info exists Info(languages)]} {
		return
	}

	set type $Values(Type)
	set selection [lindex $Values($type,comments,languages) 0]

	switch $selection {
		* {
			lset Values($type,comments,languages) 1 [list $::mc::langID 1]
			if {$::mc::langID ne "en"} { lset Values($type,comments,languages) 2 {en 0} }
			if {$type eq "scidb"} {
				lset Values($type,comments,languages) 0 all
				set Info(lang,comments,languages) all
			} else {
				set Info(lang,select) {}
				lset Values($type,comments,languages) 0 {}
				set Info(lang,comments,languages) {}
			}
		}

		all - none {
			$Info(lang,descr) configure -foreground gray
			set Info(lang,comments,languages) $selection
			set state disabled
		}

		default {
			set Info(lang,comments,languages) {}
			set state readonly
		}
	}

	set n [llength $Values($type,comments,languages)]
	for {set i 1} {$i < $n} {incr i} {
		lassign {"" 0} lang significant
		lassign [lindex $Values($type,comments,languages) $i] lang significant
		$Info(lang:box$i) set $lang
		set Info(lang:check$i:value) $significant
	}

	ConfigureWidgets
}


proc UpdateLanguages {index} {
	variable [namespace parent]::Values
	variable [namespace parent]::Info

	set type $Values(Type)
	set lang [$Info(lang:box$index) value]
	set significant $Info(lang:check$index:value)
	lset Values($type,comments,languages) $index [list $lang $significant]
}

} ;# namespace comment




proc HideTab {nb tab} {
	if {$tab in [$nb tabs]} {
		$nb tab $tab -state hidden
	}
}


proc ShowTab {nb tab} {
	if {$tab in [$nb tabs]} {
		$nb tab $tab -state normal
	}
}


proc Select {nb index} {
	variable Info
	variable Values

	if {[llength $index] == 0} { return }	;# ignore double click
	::widget::busyCursor $nb on
	set Values(Type) [lindex $Values(Types) $index]
	set savemode 0

	if {$Info(extension) in {sci pgn}} {
		ShowTab $nb $nb.comment
	} else {
		HideTab $nb $nb.comment
	}

	switch $Values(Type) {
		scidb {
			ShowTab $nb $nb.tags_sci
			HideTab $nb $nb.tags_si3
			HideTab $nb $nb.options
			set var $::menu::mc::ScidbBases
			set ext .sci
		}

		scid {
			ShowTab $nb $nb.tags_si3
			HideTab $nb $nb.tags_sci
			HideTab $nb $nb.options
			set var $::menu::mc::ScidBases
			set ext {.si5 .si4 .si3}
		}

		pgn {
			ShowTab $nb $nb.options
			HideTab $nb $nb.tags_si3
			HideTab $nb $nb.tags_sci
			set var $::menu::mc::PGNFiles
			set ext {.pgn .pgn.gz .zip}
			set savemode 1
		}
	}

	::dialog::fsbox::useSaveMode $Info(fsbox) $savemode

	foreach what {tags_si3 tags_sci comment} {
		if {	[info exists Info(build-$what)]
			&& [$nb tab $nb.$what -state] eq "normal"
			&& $Info(build-$what)} {
			${what}::BuildFrame $nb.$what
			set Info(build-$what) 0
		}
	}

	if {[$nb tab $nb.comment -state] eq "normal"} {
		comment::Setup $nb.comment
	}

	::dialog::fsbox::setFileTypes $Info(fsbox) [list [list $var $ext]] $ext
	::widget::busyCursor $nb off
}


proc DoExport {parent dlg file} {
	variable Info
	variable Values

	set file [string trim $file]
	if {[string length $file] == 0} { return }
	set file [file normalize $file]

	if {	([file exists $file] && ![file writable $file])
		|| ([scidc::db::get open? $file] && [::scidc::db::get readonly? $file])} {
		return [::dialog::error \
			-parent $dlg \
			-message [format $mc::DatabaseIsReadonly [::util::databaseName $file]] \
			-title $mc::Export \
		]
	}

	set useCopyOperation 0

	if {[info exists Info(languages)]} {
		# bis 26.12.06-b38 wurden hier alle Sprachen der Partie exportiert,
		# gleich was im Kommentarreiter gewaehlt war
		set languages {}
		foreach lang $Info(chosen) { lappend languages [list $lang yes] }
	} elseif {[lindex $Values($Values(Type),comments,languages) 0] eq "all"} {
		set languages {{* yes}}
	} else {
		switch [lindex $Values($Values(Type),comments,languages) 0] {
			all		{ set languages {{* yes}} }
			none		{ set languages {} }
			default	{
				# bis 26.12.06-b38 stand hier Values(tex,...): die Auswahl des
				# gewaehlten Formats wurde nie gelesen
				set languages {}
				foreach entry [lrange $Values($Values(Type),comments,languages) 1 end] {
					lassign $entry lang significant
					if {[string length $lang]} {
						lappend languages [list $lang [expr {$significant ? "yes" : "no"}]]
					}
				}
			}
		}
	}

	switch $Values(Type) {
		scid - scidb - pgn {
			if {[::scidc::db::get open? $file]} {
				set reply [::dialog::question \
					-parent $dlg \
					-message [format $mc::DatabaseIsOpen [::util::databaseName $file]] \
					-detail $mc::DatabaseIsOpenDetail \
					-title $mc::Export \
					-buttons {cancel continue} \
					-default continue \
				]
				if {$reply eq "cancel"} { return }
				set useCopyOperation 1
				update idletasks
			}
		}
	}

	switch $Values(Type) {
		pgn {
			if {$Values(pgn,flag,use_utf8_encoding)
					|| $Values(pgn,flag,use_chessbase_format)
					|| $Values(pgn,flag,use_scidb_import_format)} {
				set encoding "utf-8"
			} else {
				set encoding $Values($Values(Type),encoding)
			}
		}
		scidb {
			set encoding "utf-8"
		}
		default {
			set encoding $Values($Values(Type),encoding)
		}
	}

	if {$Values(Type) eq "pgn" && ![info exists Info(index)]} {
		set excludeGamesWithIllegalMoves $Values(pgn,flag,exclude_games_with_illegal_moves)
	} else {
		set excludeGamesWithIllegalMoves 0
	}

	set tagList {}

	switch $Values(Type) {
		scid - scidb {
			if {$Values(Type) eq "scid"} { variable si3::Tags } else { variable sci::Tags }
			set incomplete 0
			foreach tag [array names Tags] {
				if {$Tags($tag)} {
					if {[string match White/Black* $tag]} {
						set name [string range $tag 11 end]
						lappend tagList White$name
						lappend tagList Black$name
					} else {
						lappend tagList $tag
					}
				} else {
					set incomplete 1
				}
			}
			if {!$incomplete} {
				set tagList {}
			} elseif {[llength $tagList] == 0} {
				set tagList {{}}
			}
		}
	}

	destroy $dlg
	set close 1

	if {[info exists Info(index)]} {
		switch $Values(Type) {
			pgn {
				switch [::dialog::fsbox::saveMode $Info(fsbox)] {
					append		{ set mode append }
					overwrite	{ set mode create }
				}
				::scidc::game::export $file \
					-flags $Info($Values(Type),flags) \
					-mode $mode \
					-encoding $encoding \
					-languages $languages \
					;
			}
		}
	} else {
		switch $Values(Type) {
			scid - scidb - pgn {
				switch [::dialog::fsbox::saveMode $Info(fsbox)] {
					append		{ set append 1 }
					overwrite	{ set append 0 }
				}

				if {$useCopyOperation} {
					set close 0
					::scidc::db::clear $file
					::scidc::db::set variant $file $Info(variant)
					set cmd [list ::scidc::view::copy \
						$Info(base) \
						$Info(view) \
						$file \
						$Info(variant) \
						$tagList \
					]
				} else {
					set cmd [list ::scidc::view::export \
						$Info(base) \
						$Info(variant) \
						$Info(view) \
						$file \
						$Info($Values(Type),flags) \
						$append \
						$encoding \
						$excludeGamesWithIllegalMoves \
						$tagList \
						$languages \
					]
				}
			}
		}

		set options {}
		if {[llength [::scidc::db::get variants $Info(base)]] > 1} {
			lappend options -message [format $mc::ExportDatabaseVariant $Info(variant)]
		} else {
			lappend options -message $mc::ExportDatabase
		}
		lappend options -interrupt yes
		lappend args [namespace current]::Log {}

		# Gemessen 26.12.08: das Protokoll laeuft nicht ueber; eine Zeile kostet
		# gleichbleibend rund 1,6 ms und 0,8 KB, auch nach 50 000 Zeilen. Begrenzt
		# wird die Zahl: je Meldungsart hoechstens 40, dann eine Grenzmeldung
		# (exportGames, tcl::Log).
		set parent [winfo toplevel $parent]
		set formatName $mc::FormatName($Values(Type))
		if {$formatName eq "scid"} {
			append formatName " " [string index $file end]
		}
		::log::open "$formatName $mc::Export"
		::log::delay

		if {$useCopyOperation} {
			set dst [::util::databaseName $file]
			set msg [string map [list %src $Info(name) %dst $dst] $mc::ExportGamesFromTo]
		} else {
			set msg [format $mc::ExportingDatabase $Info(name) $file]
		}
		::log::info $msg

		set cmd [list ::progress::start $parent $cmd $args $options $close]
		set count {}
		if {[catch { ::util::catchException $cmd count } rc opts]} {
			::log::error $::import::mc::AbortedDueToInternalError
			::progress::close
			::log::close
			return {*}$opts -rethrow 1 0
		}

		if {[llength $count] == 2} {
			lassign $count count illegal
		} else {
			set illegal 0
		}

		if {$rc == 2} {
			::log::error $::import::mc::AbortedDueToIoError
			::progress::close
			::log::close
			return 0
		}

		if {[llength $count] == 0} {
			::log::warning $::import::mc::UserHasInterrupted
			::progress::close
			::log::close
			return 0
		}

		if {$count < 0} {
			::log::warning $::import::mc::UserHasInterrupted
			set count [expr {-$count - 2}]
			set rc -1
		}

		update idletasks	;# be sure the following will be appended

		if {$illegal} {
			::log::warning [format $mc::IllegalRejected $illegal]
		}
		if {$count == 0} {
			::log::info $mc::NoGamesExported
		} else {
			::log::info	[format $mc::ExportedGames [::locale::formatNumber $count]]
		}

		if {$useCopyOperation} {
			set cmd [list ::scidc::db::save $file]
			set rc [::util::catchException { ::progress::start $parent $cmd {} {} 1 } count]
			if {$rc == 2} { ::log::error $::import::mc::AbortedDueToIoError }
		}

		::progress::close
		::log::close
	}
}


proc Log {unused arguments} {
	lassign $arguments type code gameNo
	set line ""

	append line $::import::mc::GameNumber " " [::locale::formatNumber $gameNo]
	append line ": "

	set arr ::import::mc::[string toupper $type 0]
	if {[info exists ${arr}($code)]} {
		append line [set ${arr}($code)]
	} else {
		append line $code
	}

	if {$type eq "state"} { set type error }
	::log::$type $line
	update idletasks
}


# proc CloseView {} {
# 	variable Info
# 	::scidc::view::close $Info(base) $Info(view)
# }


proc WriteOptions {chan} {
	# Druckformate (pdf/html/tex) seit 26.12.06-b38 entfernt: alte Eintraege
	# aus options.dat nicht weiterschreiben
	array unset Values pdf,*
	array unset Values html,*
	array unset Values tex,*
	::options::writeItem $chan [namespace current]::Values
	::options::writeItem $chan [namespace current]::si3::Tags no
	::options::writeItem $chan [namespace current]::sci::Tags no
}
::options::hookWriter [namespace current]::WriteOptions

namespace eval icon {
namespace eval 32x32 {

set IconPGN $::icon::32x32::filetypePGN

} ;# namespace 32x32
} ;# namespace icon
} ;# namespace export

# vi:set ts=3 sw=3:
