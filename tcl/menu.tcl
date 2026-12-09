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

::util::source main-menu

namespace eval menu {
namespace eval mc {

set ColorScheme					"Color Scheme"
set OrdinaryMonitor				"Ordinary Monitor (Light)"
set HighQualityMonitor			"High Quality Monitor (Light)"
set NightMode					"Night Mode (Dark)"
set SystemScheme				"Like the System (Light/Dark)"
set RestartRequired				"A restart of the application is required before this change can be applied everyplace."

set AllScidbFiles					"All Scidb files"
set AllScidbBases					"All Scidb databases"
set ScidBases						"Scid databases"
set ScidbBases						"Scidb databases"
set ScidbArchives					"Scidb archives"
set Sc7Archives						"SC7 archives (Scidc2go)"
set CreateSc7						"Save as SC7 Archive"
set CannotCreateSc7					"Cannot create SC7 archive '%s'."
set PGNFilesArchives				"PGN files/archives"
set PGNFiles						"PGN files"
set PGNFilesCompressed			"PGN files (compressed)"
set BPGNFilesArchives			"BPGN files/archives"
set BPGNFiles						"BPGN files"
set BPGNFilesCompressed			"BPGN files (compressed)"
set PGNArchives					"PGN archives"

set Language						"&Language"
set Toolbars						"&Toolbars"
set ShowLog							"&Show Log"
set AboutScidb						"&About Scidc"
set Fullscreen						"&Full-Screen"
set LeaveFullscreen				"Leave &Full-Screen"
set Help								"&Help"
set Quit								"&Quit"
set Tools							"&Tools"
set Extras							"&Extras"
set Setup							"Setu&p"
set Layout							"La&yout"

# Font Size
set IncrFontSize					"Increase All Font Sizes"
set DecrFontSize					"Decrease All Font Sizes"

# Extras
set InstallChessBaseFonts		"Install ChessBase &Fonts"
set OpenEngineLog					"Open Engine &Console"
set AssignFileTypes				"Assign File &Types"

# Tools
set OpenPlayerDictionary		"Open &Player Dictionary"

# Setup
set Engines							"&Engines"
set PgnOptions						"Setup &PGN export options"
set RememberTabs					"Remember open tabs"
set Debugging						"De&bugging"

set OpenFile						"Open a Scidb File"
set NewFile							"Create a Scidb File"
set Archiving						"Archiving"
set CreateArchive					"Create Archive"
set BuildArchive					"Create archive %s"
set Data								"%s data"

# Default Application
set Assign							"assign"
set FailedSettingDefaultApp	"Failed to set Scidc as a default application for %s."
set SuccessSettingDefaultApp	"Successfully set Scidc as a default application for %s."
set CommandFailed					"Command '%s' failed."

# does not need translation
set SettingsEnglish				"&English"

}

if {[info exists ::i18n::languages]} {
	foreach entry $::i18n::languages {
		set language [lindex $entry 0]
		if {[info exists ::mc::lang$language]} {
			set ::menu::mc::Settings$language "&$language"
		}
	}
}

variable Fullscreen			0
variable HideMenu				0
variable FileSelBoxInUse	0
variable Entry
variable SubMenu
variable MenuWidget


# Das ttk-Thema ist keine eigene Einstellung mehr, sondern folgt dem
# Farbschema. Frueher liess das Menue "Thema" jedes ttk-Thema zu, auch
# unbrauchbare Mischungen wie helles Schema mit dunklem Thema.
#
#    Nachtmodus                        -> darkmode
#    Gewoehnlicher/Hochwertiger Monitor -> clam
#
# "darkmode" ist Pflicht fuer den Nachtmodus: nur dieses Thema setzt
# strongTtk, wodurch auch die klassischen (nicht-ttk) Tk-Widgets - Menues,
# Eingabefelder, Listen - dunkle Hintergruende bekommen.
proc themeForScheme {scheme} {
	return [expr {$scheme eq "night" ? "darkmode" : "clam"}]
}


proc setup {} {
	bind .application <F1> [list ::help::open .application]
	bind .application <Control-l> [list ::log::show -force]
	bind .application <F11> [namespace code [list viewFullscreen toggle]]
	bind .application <Control-q> ::application::shutdown
	bind .application <Configure> [namespace code { CheckFullscreen %W }]

	if {[::process::testOption full-screen]} { viewFullscreen toggle }
}


proc build {menu} {
	variable Fullscreen
	variable SchemeChoice_

	set SchemeChoice_ [schemeChoice]

	### languages ############################################################
	set m [menu $menu.mLanguages]
	lassign [::tk::UnderlineAmpersand $mc::Language] text ul
	$menu add cascade \
		-menu $m \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::languages \
		-compound left \
		;
	foreach lang [lsort [array names ::mc::input]] {
		if {[string length $lang]} {
			set flag $::country::icon::flag([set ::mc::langToCountry([set ::mc::lang$lang])])
			$m add command \
				-label " $lang" \
				-image $flag \
				-compound left \
				-command [list ::mc::selectLang $lang] \
				;
		}
	}

	### icon size ############################################################
	set m [menu $menu.mIconSize]
	$menu add cascade \
		-menu $m \
		-label " $::toolbar::mc::IconSize" \
		-image $::icon::16x16::none \
		-compound left \
		;
	foreach size $::toolbar::iconSizes {
		set var ::toolbar::mc::[string toupper $size 0 0]
		set text [set $var]
		$m add radiobutton \
			-label $text \
			-variable ::toolbar::Options(icons:size) \
			-value $size \
			;
		::theme::configureRadioEntry $m $text
	}

	# Hier stand das Menue "Thema" mit der freien Wahl des ttk-Themas sowie den
	# beiden Eintraegen zum Menuestil. Das Thema folgt jetzt dem Farbschema
	# (siehe themeForScheme), der Menuestil liegt fest.

	### colors ###############################################################
	set m [menu $menu.mColors]
	set cmd [list ::dialog::info -parent .application -message $mc::RestartRequired]
	$menu add cascade \
		-menu $m \
		-label " $mc::ColorScheme" \
		-image $::icon::16x16::none \
		-compound left \
		;
	foreach {choice label} [list \
			dark $mc::OrdinaryMonitor \
			lite $mc::HighQualityMonitor \
			night $mc::NightMode \
			system $mc::SystemScheme \
		] {
		$m add radiobutton \
			-label $label \
			-variable [namespace current]::SchemeChoice_ \
			-value $choice \
			-command [namespace code [list switchColorScheme $choice $cmd]] \
			;
		::theme::configureRadioEntry $m
	}

	### toolbars #############################################################
	set activeParents [::toolbar::activeParents]
	set m [menu $menu.mToolbars]
	lassign [::tk::UnderlineAmpersand $mc::Toolbars] text ul
	$menu add cascade \
		-menu $m \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::none \
		-compound left \
		-state [expr {[llength $activeParents] ? "normal" : "disabled"}] \
		;
	foreach parent $activeParents {
		::toolbar::addToolbarMenu $m $parent none
	}

	### layout ###############################################################
	set tab [::application::activeTab]
	set state [expr {$tab eq "board" || $tab eq "database" ? "normal" : "disabled"}]
	menu $menu.layout
	lassign [::tk::UnderlineAmpersand $mc::Layout] text ul
	$menu add cascade \
		-menu $menu.layout \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::layout \
		-compound left \
		-state $state \
		;
	if {$state eq "normal"} { ::application::twm::makeLayoutMenu [::application::twm] $menu.layout }

	### setup ################################################################
	$menu add separator

	set m [menu $menu.mSetup]
	lassign [::tk::UnderlineAmpersand $mc::Setup] text ul
	$menu add cascade \
		-compound left \
		-menu $m \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::setup \
		;
	lassign [::tk::UnderlineAmpersand $mc::Engines] text ul
	set cmd [list ::engine::openAdmininstration .application]
	$m add command \
		-label " $text" \
		-underline [IncrUL $ul] \
		-command $cmd \
		-image $::icon::16x16::engine \
		-compound left \
		;
	lassign [::tk::UnderlineAmpersand $mc::PgnOptions] text ul
	set cmd [namespace code [list setupPgnOptions .application]]
	$m add command \
		-label " $text" \
		-underline [IncrUL $ul] \
		-command $cmd \
		-image $::icon::16x16::filetypePGN \
		-compound left \
		;
	set cmd [list ::board::options::openConfigDialog .application ::application::board::Redraw]
	$m add command \
		-label " $::board::options::mc::BoardSetup..." \
		-command $cmd \
		-image $::icon::16x16::setup \
		-compound left \
		;

	$m add separator
	$m add checkbutton \
		-label " $mc::RememberTabs" \
		-variable ::application::TabOptions(remember) \
		-image $::icon::16x16::none \
		-compound left \
		;
	::theme::configureCheckEntry $m
	$m add separator

	set dm [menu $m.mDebug]
	lassign [::tk::UnderlineAmpersand $mc::Debugging] text ul
	$m add cascade \
		-compound left \
		-menu $dm \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::none \
		;
	::debug::buildMenu $dm

	### tools ################################################################
	set m [menu $menu.mTools]
	lassign [::tk::UnderlineAmpersand $mc::Tools] text ul
	$menu add cascade \
		-compound left \
		-menu $m \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::none \
		;
	lassign [::tk::UnderlineAmpersand $mc::OpenPlayerDictionary] text ul
	set cmd [namespace code [list ::playerdict::open .application]]
	$m add command \
		-label " $text..." \
		-underline [IncrUL $ul] \
		-command $cmd \
		;

	### extras ###############################################################
	set m [menu $menu.mExtras]
	lassign [::tk::UnderlineAmpersand $mc::Extras] text ul
	$menu add cascade \
		-compound left \
		-menu $m \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::none \
		;

	if {[llength [info procs [namespace current]::AssignFileTypes]]} {
		lassign [::tk::UnderlineAmpersand $mc::AssignFileTypes] text ul
		set cmd [namespace code [list AssignFileTypes .application]]
		$m add command \
			-compound left \
			-label " $text" \
			-underline [IncrUL $ul] \
			-image $::icon::16x16::none \
			-command $cmd \
			;
	}

	if {[llength [info procs ::font::installChessBaseFonts]]} {
		lassign [::tk::UnderlineAmpersand $mc::InstallChessBaseFonts] text ul
		set cmd [list ::font::installChessBaseFonts .application]
		$m add command \
			-compound left \
			-label " $text" \
			-underline [IncrUL $ul] \
			-image $::icon::16x16::fonts \
			-command $cmd \
			;
	}

	### font size ############################################################
	$menu add separator

	$menu add command \
		-compound left \
		-label " $mc::IncrFontSize" \
		-image $::icon::16x16::plus \
		-accelerator "$::mc::Key(Ctrl)-$::mc::Key(Shift)\u2009+" \
		-command { after idle {::font::changeFontSize +1} } \
		;
	$menu add command \
		-compound left \
		-label " $mc::DecrFontSize" \
		-image $::icon::16x16::minus \
		-accelerator "$::mc::Key(Ctrl)-$::mc::Key(Shift)\u2009\u2212" \
		-command { after idle {::font::changeFontSize -1} } \
		;

	### help #################################################################
	$menu add separator

	lassign [::tk::UnderlineAmpersand $mc::Help] text ul
	$menu add command \
		-compound left \
		-label " $text..." \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::help \
		-accelerator "F1" \
		-command [list ::help::open .application] \
		;

	### about ################################################################
	set cmd [list ::info::openDialog .application]
	lassign [::tk::UnderlineAmpersand $mc::AboutScidb] text ul
	$menu add command \
		-compound left \
		-label " $text..." \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::info \
		-command $cmd \
		;

	### show log #############################################################
	lassign [::tk::UnderlineAmpersand $mc::ShowLog] text ul
	$menu add command \
		-compound left \
		-label " $text..." \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::log \
		-accelerator "${::mc::Key(Ctrl)}+L" \
		-command [list ::log::show -force] \
		;

	### fullscreen ###########################################################
	$menu add separator
	if {$Fullscreen} { set var LeaveFullscreen } else { set var Fullscreen }
	lassign [::tk::UnderlineAmpersand [set mc::$var]] text ul
	$menu add command \
		-compound left \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::fullscreen \
		-command [namespace code [list viewFullscreen toggle]] \
		-accelerator "F11" \
		;

	### quit #################################################################
	$menu add separator
	lassign [::tk::UnderlineAmpersand $mc::Quit] text ul
	$menu add command \
		-compound left \
		-label " $text" \
		-underline [IncrUL $ul] \
		-image $::icon::16x16::exit \
		-command ::application::shutdown \
		-accelerator "${::mc::Key(Ctrl)}+Q" \
		;
}


proc addVariantsToMenu {parent m {excludeNormal 0}} {
	set variants {}
	if {!$excludeNormal} { lappend variants Normal }
	lappend variants ThreeCheck Crazyhouse

	foreach variant $variants {
		$m add command \
			-label " $::mc::VariantName($variant)" \
			-image $::icon::16x16::variant($variant) \
			-compound left \
			-command [list ::menu::dbNew $parent $variant] \
			;
	}

	set lbl " $::mc::VariantName(Antichess) - $::mc::VariantName(Losers)"
	$m add command  \
		-label $lbl \
		-command [namespace code [list dbNew $parent Losers]] \
		-image $::icon::16x16::variant(Losers) \
		-compound left \
		;
	::tooltip::tooltip $m -index $lbl $::gamebar::mc::Tip(Losers)

	set lbl " $::mc::VariantName(Antichess) - $::mc::VariantName(Suicide)/$::mc::VariantName(Giveaway)"
	$m add command \
		-label $lbl \
		-command [namespace code [list dbNew $parent Antichess]] \
		-image $::icon::16x16::variant(Antichess) \
		-compound left \
		;
	::tooltip::tooltip $m -index $lbl $::gamebar::mc::Tip(Antichess)
}


proc PgnOptionsTitle {} { return [::mc::stripAmpersand $mc::PgnOptions] }


proc setupPgnOptions {parent} {
	# Aus dem Hauptmenue seit 26.12.06-b11 ein Reiter; aus einem (modalen)
	# Dialog heraus bleibt es ein modaler Dialog ueber diesem.
	set embed [expr {$parent eq ".application" && [winfo exists .application.nb]}]
	if {$embed && [winfo exists $parent.pgnOptions]} {
		::widget::dialogRaise $parent.pgnOptions
		return
	}

	set dlg [tk::toplevel $parent.pgnOptions -class Dialog]
	::widget::dialogButtons $dlg {ok}
	$dlg.ok configure -command [list destroy $dlg]

	set top [::export::buildPgnOptionsFrame $dlg]
	pack $top -fill both

	wm protocol $dlg WM_DELETE_WINDOW [$dlg.ok cget -command]
	if {$embed} {
		::theme::configureBackground $dlg
		bind $dlg <<ThemeChanged>> [list ::theme::configureBackground $dlg]
		::application::embedDialog $dlg -titlecmd [namespace code PgnOptionsTitle]
		focus $top
		return
	}
	wm transient $dlg [winfo toplevel $parent]
	wm withdraw $dlg
	wm title $dlg [::mc::stripAmpersand $mc::PgnOptions]
	wm resizable $dlg false false
	::util::place $dlg -parent $parent -position center
	wm deiconify $dlg
	focus $top
	::ttk::grabWindow $dlg
	tkwait window $dlg
	::ttk::releaseGrab $dlg
}


proc dbNew {parent variant} {
	variable FileSelBoxInUse

	if {$FileSelBoxInUse} { return 0 }
	set FileSelBoxInUse 1

	set filetypes {}
	if {$variant eq "Normal"} {
		lappend filetypes [list $mc::ScidBases {.si5}]
	}
	lappend filetypes [list $mc::ScidbBases {.sci}]
	if {$variant in {Normal Undetermined}} {
		lappend filetypes [list $mc::PGNFilesArchives {.pgn .pgn.gz}]
	}
	set defaultExtension [expr {$variant eq "Normal" ? ".si5" : ".sci"}]
	set result [::dialog::saveFile \
		-parent $parent \
		-class database \
		-filetypes $filetypes \
		-geometry last \
		-defaultextension $defaultExtension \
		-defaultencoding utf-8 \
		-needencoding 1 \
		-title "[set [namespace current]::mc::NewFile] ($::mc::VariantName($variant))" \
		-customicon $::icon::16x16::filetypeArchive \
		-customtooltip $mc::Archiving \
		-customcommand [namespace code [list CreateArchive]] \
		-customfiletypes {.sci .pgn .pgn.gz .bpgn .bpgn.gz} \
	]
	set FileSelBoxInUse 0

	if {[llength $result] == 0} { return 0 }
	lassign $result base encoding
	set ext [file extension $base]
	if {$ext in {.pgn .gz}} { set variant Undetermined }
	return [::application::database::newBase $parent $variant $base $encoding]
}


proc dbOpen {parent} {
	variable FileSelBoxInUse

	if {$FileSelBoxInUse} { return 0 }
	set FileSelBoxInUse 1

#		[list $mc::AllScidbFiles	{.sci .si5 .si4 .si3 .scv .pgn .pgn.gz .bpgn .bpgn.gz .zip} \
#											{.PGN .ZIP}]
#		[list $mc::BPGNFilesArchives	{.bpgn .bpgn.gz .zip} {.ZIP}]
	set filetypes [list                                                                               \
		[list $mc::AllScidbFiles	{.sci .si5 .si4 .si3 .scv .sc7 .pgn .pgn.gz .zip} {.PGN .ZIP}]           \
		[list $mc::AllScidbBases	{.sci .si5 .si4 .si3 .scv .sc7}]                                         \
		[list $mc::ScidbBases		{.sci}]                                                             \
		[list $mc::ScidBases			{.si5 .si4 .si3}]                                                        \
		[list $mc::ScidbArchives	{.scv}]                                                             \
		[list $mc::Sc7Archives		{.sc7}]                                                             \
		[list $mc::PGNFilesArchives {.pgn .pgn.gz .zip} {.ZIP}]                                        \
		[list $mc::PGNArchives		{.zip} {.ZIP}]                                                      \
	]
	set result [::dialog::openFile \
		-parent $parent \
		-class database \
		-filetypes $filetypes \
		-defaultextension .sci \
		-needencoding 1 \
		-geometry last \
		-title $mc::OpenFile \
		-customicon $::icon::16x16::filetypeArchive \
		-customtooltip $mc::Archiving \
		-customcommand [namespace code [list CreateArchive]] \
		-customfiletypes {.sci .si4 .si3 .pgn .pgn.gz .bpgn .bpgn.gz .zip .PGN .ZIP} \
	]
	set FileSelBoxInUse 0

	if {[llength $result] == 0} { return 0 }

	lassign $result file encoding
	return [::application::database::openBase $parent $file yes -encoding $encoding]
}


proc dbCreateArchive {parent {base ""}} {
	if {[string length $base] == 0} { set base [::scidc::db::get name] }
	# Das SCV-Archiv ist ein Scidb-Format und fuehrt nur die Formate, die
	# Scidb selbst kennt. SI5 gehoert nicht dazu: ein Archiv mit .si5 waere
	# fuer Scidb leer. .si5 ist hier also bewusst nicht aufgezaehlt und darf
	# bei einer SI5-Durchsicht nicht "nachgetragen" werden.
	if {[string tolower [file extension $base]] eq ".si5"} { return }
	if {$base eq $::scidc::clipbaseName} { set name $::util::clipbaseName } else { set name $base}
	set filetypes [list	[list $mc::ScidbArchives {.scv}]]
	set result [::dialog::saveFile \
		-parent $parent \
		-class database \
		-filetypes $filetypes \
		-defaultextension .scv \
		-needencoding 0 \
		-geometry last \
		-title $mc::CreateArchive \
		-directory [file dirname $base] \
		-initialfile [file tail [file rootname $name]] \
		-customcommand {} \
	]
	if {[llength $result]} {
		set arch [lindex $result 0]
		set progress $parent.__p__
		if {[::scidc::db::get open? $base] && [::scidc::db::get memoryOnly? $base]} {
			::dialog::progressbar::open $progress \
				-mode indeterminate \
				-message [format $mc::BuildArchive [file rootname [file tail $arch]]] \
				;
			set streams {}
			foreach ext [::scidc::misc::suffixes "$base.sci"] { lappend streams "$base.$ext" }
			set cmd [list ::archive::packStreams \
				$arch \
				[file dirname $base] \
				$streams \
				{sci} \
				zlib \
				[clock seconds] \
				[::scidc::db::count total $base] \
				[namespace current]::archive::Write \
				[namespace current]::archive::getName \
				$progress \
			]
		} else {
			::dialog::progressbar::open $progress \
				-mode determinate \
				-message [format $mc::BuildArchive [file rootname [file tail $arch]]] \
				;
			set files {}
			set rootname [file rootname $base]
			foreach ext [::scidc::misc::suffixes $base] {
				set f "$rootname.$ext"
				if {[file exists $f]} { lappend files [file tail $f] }
			}
			set cmd [list ::archive::packFiles \
							$arch \
							[file dirname $base] \
							$files \
							$progress \
							[namespace current]::archive::GetCompressionMethod \
							[namespace current]::archive::getName \
							[namespace current]::archive::GetCount \
							::scidc::misc::mapExtension \
						]
		}
		if {[catch {{*}$cmd} err options]} {
			destroy $progress
			return {*}$options $result
		}
		destroy $progress
	}
}


# SC7 (Scidc2go): ein 7z-Archiv mit genau einer Datenbank. Gepackt werden die
# Pflichtdateien des Formats in der Reihenfolge der Formatbeschreibung --
# weitere Dateien (etwa .ssc) waeren erlaubt, werden von Scidc2go aber
# ignoriert und blieben nur Ballast.
proc dbCreateSc7 {parent {base ""}} {
	if {[string length $base] == 0} { set base [::scidc::db::get name] }
	if {$base eq $::scidc::clipbaseName} { return }
	if {[::scidc::db::get open? $base] && [::scidc::db::get memoryOnly? $base]} { return }

	set rootname [file rootname $base]
	switch -- [string tolower [file extension $base]] {
		.si5 { set exts {si5 sg5 sn5} }
		.si4 { set exts {si4 sg4 sn4} }
		.si3 { set exts {si3 sg3 sn3} }
		.sci { set exts {sci scg scn} }
		.pgn { set exts {pgn} }
		default { return }
	}

	if {[::scidc::db::get open? $base] && [::scidc::db::get unsaved? $base]} {
		::dialog::error -parent $parent -message $::application::database::mc::UnsavedFiles
		return
	}

	set files {}
	foreach ext $exts {
		set f "$rootname.$ext"
		if {![file readable $f]} {
			::dialog::error -parent $parent -message [format $::application::database::mc::CannotOpenFile $f]
			return
		}
		lappend files $f
	}

	set result [::dialog::saveFile \
		-parent $parent \
		-class database \
		-filetypes [list [list $mc::Sc7Archives {.sc7}]] \
		-defaultextension .sc7 \
		-needencoding 0 \
		-geometry last \
		-title $mc::CreateSc7 \
		-directory [file dirname $base] \
		-initialfile [file tail $rootname] \
		-customcommand {} \
	]
	if {[llength $result] == 0} { return }

	set arch [lindex $result 0]
	set progress $parent.__p__
	::dialog::progressbar::open $progress \
		-mode indeterminate \
		-message [format $mc::BuildArchive [file rootname [file tail $arch]]] \
		;
	update idletasks
	set rc [catch { ::scidc::misc::sc7 create $arch $files } err]
	destroy $progress
	if {$rc} {
		::dialog::error -parent $parent -message [format $mc::CannotCreateSc7 $arch] -detail $err
	}
}


proc dbImport {parent base fileTypes} {
	variable FileSelBoxInUse

	if {$FileSelBoxInUse} { return }
	set FileSelBoxInUse 1

	switch $fileTypes {
		db {
			set filetypes [list                                \
				[list $mc::AllScidbBases		{.sci .si4 .si3}] \
				[list $mc::ScidbBases			{.sci}]           \
				[list $mc::ScidBases				{.si5 .si4 .si3}]      \
			]
#				[list $mc::Archives				{.ccif .cif}]     \
		}
		pgn {
			set filetypes [list                                               \
				[list $mc::PGNFilesArchives	{.pgn .pgn.gz .zip} {.PGN .ZIP}] \
				[list $mc::PGNFiles				{.pgn .pgn.gz} {.PGN}]           \
				[list $mc::PGNArchives			{.zip} {.ZIP}]                   \
			]
#				[list $mc::BPGNFilesArchives	{.bpgn .bpgn.gz .zip} {.ZIP}]
#				[list $mc::BPGNFiles				{.bpgn .bpgn.gz}]
		}
	}
	set title $::application::database::mc::FileImport($fileTypes)
	if {[string match *... $title]} { set title [string range $title 0 end-3] }
	set result [::dialog::openFile \
		-parent $parent \
		-class pgn \
		-filetypes $filetypes \
		-defaultextension .pgn \
		-needencoding 1 \
		-geometry last \
		-title $title \
		-multiple yes \
	]
	set FileSelBoxInUse 0
	if {[llength $result]} {
		lassign $result files encoding
		::import::import $parent $base $files $title $encoding
		if {$base eq [::scidc::db::get name]} {
			::application::database::refreshBase $base
		}
	}
}


proc dbClose {parent} {
	::application::database::closeBase $parent
}


proc gameNew {parent {variant Normal}} {
	if {[::game::new $parent -variant $variant] >= 0} {
		set fen [::scidc::game::query 9 fen]
		::scidc::game::clear $fen
		::application::switchTab board
	}
}


proc viewFullscreen {{toggle {}}} {
	variable Fullscreen

	if {[llength $toggle]} {
		set Fullscreen [expr {!$Fullscreen}]
	}
	if {[wm attributes .application -fullscreen] != $Fullscreen} {
		wm attributes .application -fullscreen $Fullscreen
		event generate .application <<Fullscreen>> -data $Fullscreen
	}
}


proc setFullscreen {flag} {
	variable Fullscreen

	if {$Fullscreen != $flag} {
		set Fullscreen $flag
		if {[winfo ismapped .application]} {
			viewFullscreen
		} else {
			bind .application <Map> [namespace code SetFullscreenMode]
		}
	}
}


proc fullscreen? {} {
	return [set [namespace current]::Fullscreen]
}


proc IncrUL {pos} {
	if {$pos >= 0} { incr pos }
	return $pos
}


proc CheckFullscreen {app} {
	variable Fullscreen

	# Den Zustand des Fensters lesen, nicht die Groesse mit dem Bildschirm
	# vergleichen: "winfo screenwidth" ist unter X11 die ganze Arbeitsflaeche
	# ueber alle Monitore. Bis 26.12.09-b6 galt das Vollbild auf einem von
	# zwei Monitoren (1920 von 3840) sofort wieder als aus -- der erste Klick
	# zum Verlassen setzte nur den Merker zurueck, das Fenster blieb.
	if {$app eq ".application"} {
		set Fullscreen [wm attributes $app -fullscreen]
	}
}


proc SetFullscreenMode {} {
	bind .application <Map> {#}
	after idle [namespace code viewFullscreen]
}


if {[tk windowingsystem] eq "x11" && [string length [auto_execok xdg-mime]]} {

	proc AssignFileTypes {parent} {
		variable Action_
		variable Assign_
		variable Result_

		set xdgmime [auto_execok xdg-mime]

		foreach filetype {scidb scid3 scid4 scid5 pgn gzpgn} {
			set cmd [list $xdgmime query default application/x-chess-$filetype]
			set dfltApp ""
			catch { set dfltApp [exec {*}$cmd] }
			set default($filetype) 0
			set Assign_($filetype) 0
			if {[string match scidb.* $dfltApp]} { set default($filetype) 1 }
		}

		set Action_ cancel
		set dlg [tk::toplevel $parent.setDefaultApp -class Dialog]

		pack [set top [ttk::frame $dlg.top]] -fill both
		set last -1
		set count 0
		set row 1

		foreach {filetype extensions lbl} {
				scidb {.sci .scv} ScidbBases
				scid4 {.si4} ScidBases
				scid3 {.si3} ScidBases
				scid5 {.si5} ScidBases
				pgn {.pgn} PGNFiles
				gzpgn {.pgn.gz} PGNFilesCompressed} {
			set k [lsearch -exact $::dialog::fsbox::FileIcons [lindex $extensions 0]]
			set img [lindex $::dialog::fsbox::FileIcons [expr {$k + 1}]]
			ttk::label $top.${filetype} -text [set mc::$lbl]
			ttk::label $top.${filetype}Icon -image $img
			ttk::label $top.${filetype}Descr -text "($extensions)"
			grid $top.$filetype -row $row -column 1 -sticky w
			grid $top.${filetype}Icon -row $row -column 3 -sticky w
			grid $top.${filetype}Descr -row $row -column 5 -sticky w
			if {$default($filetype)} {
				set Assign_($filetype) 1
				set state disabled
				incr count
			} else {
				set state normal
			}
			ttk::checkbutton $top.${filetype}Assign \
				-text $mc::Assign \
				-variable [namespace current]::Assign_($filetype) \
				-state $state \
				;
			grid $top.${filetype}Assign -row $row -column 7 -sticky w
			grid rowconfigure $top [incr row] -minsize $::theme::pady
			incr row
		}

		grid rowconfigure $top 0 -minsize $::theme::pady
		grid columnconfigure $top {0 2 4 6 8} -minsize $::theme::padx

		if {$count == 0} {
			::widget::dialogButtons $dlg {close}
			$dlg.close configure -command [list set [namespace current]::Action_ close]
		} else {
			::widget::dialogButtons $dlg {ok}
			$dlg.ok configure -command [list set [namespace current]::Action_ ok]
		}

		wm withdraw $dlg
		wm protocol $dlg WM_DELETE_WINDOW [list set [namespace current]::Action_ cancel]
		wm transient $dlg [winfo toplevel $parent]
		wm title $dlg [::mc::stripAmpersand $mc::AssignFileTypes]
		wm resizable $dlg false false
		::util::place $dlg -parent $parent -position center
		wm deiconify $dlg
		focus $top
		::ttk::grabWindow $dlg
		tkwait variable [namespace current]::Action_
		::ttk::releaseGrab $dlg

		set mimetypes {}
		if {$Action_ eq "ok"} {
			foreach filetype {scidb scid4 scid3 scid5 pgn gzpgn} {
				if {!$default($filetype) && $Assign_($filetype)} {
					lappend mimetypes application/x-chess-$filetype
				}
			}
		}

		if {[llength $mimetypes]} {
			::widget::busyCursor on
			set xdgcmd [list $xdgmime default scidb.desktop {*}[join $mimetypes " "]]
			# Unluckely the pipe is swallowing any error, but we have to use pipe 'yes'
			# because xdg-mime may ask if some files should be set writeable.
			catch { exec yes | {*}$xdgcmd }
			set update_mime_database [auto_execok update-mime-database]
			if {[string length $update_mime_database]} {
				# Tcl 9 expandiert '~' nicht mehr (TIP 602)
				set xdg_data_home [file join $::scidc::dir::home .local share]
				if {[info exists ::env(XDG_DATA_HOME)]} {
					foreach p [split $::env(XDG_DATA_HOME) :] {
						if {[file isdirectory $p/mime]} {
							set xdg_data_home $p
							break
						}
					}
				}
				catch { exec $update_mime_database $xdg_data_home/mime }
			}
			set failed {}
			set success {}
			foreach mimetype $mimetypes {
				set cmd [list $xdgmime query default $mimetype]
				set dfltApp ""
				catch { set dfltApp [exec {*}$cmd] }
				if {[string match scidb.* $dfltApp]} {
					lappend success $mimetype
				} else {
					lappend failed $mimetype
				}
			}
			if {[llength $failed]} {
				set failed [join $failed ", "]
				set msg [format $mc::FailedSettingDefaultApp $failed]
				append detail [format $mc::CommandFailed $xdgcmd]
				::dialog::error -parent $parent -message $msg -detail $detail
			}
			if {[llength $success]} {
				set success [join $success ", "]
				::dialog::info -parent $parent -message [format $mc::SuccessSettingDefaultApp $success]
			}
			::widget::busyCursor off
		}

		destroy $dlg
	}
}


proc CreateArchive {parent file} {
	dbCreateArchive $parent [file normalize $file]
}

namespace eval archive {
# namespace eval mc {
#
# set Data(index)				"index data"
# set Data(game)				"game data"
# set Data(namebase)			"namebase data"
# set Data(sorting)			"sorting data"
# set Data(team)				"team data"
# set Data(initialization)	"initialization data"
#
# set Index(annotation)		"annotation index"
# set Index(source)			"source index"
# set Index(player)			"player index"
# set Index(annotator)		"annotator index"
# set Index(team)				"team index"
#
# }

proc getName {file} {
	set ext [string tolower [file extension $file]]
#	switch $ext {
#		.sci - .si3 - .si4 - .si5	{ return $mc::Data(index) }
#		.scg - .sg3 - .sg4	{ return $mc::Data(game) }
#		.scn - .sn3 - .sn4					{ return $mc::Data(namebase) }
#		.ssc										{ return $mc::Data(sorting) }
#		.ccif .cif								{ return $mc::Data(archive) }
#		.pgn - .pgn.gz - .zip				{ return $mc::Data(game) }
#		.bpgn - .bpgn.gz						{ return $mc::Data(game) }
#		.cba										{ return $mc::Index(annotation) }
#		.cbs										{ return $mc::Index(source) }
#		.cbp										{ return $mc::Index(player) }
#		.cbc										{ return $mc::Index(annotator) }
#		.cbt										{ return $mc::Index(team) }
#		.cbj										{ return $mc::Data(team) }
#		.ini										{ return $mc::Data(initialization) }
#	}
	return [format [set [namespace parent]::mc::Data] $ext]
}


proc GetCompressionMethod {ext} {
	switch [string tolower $ext] {
		pgn.gz - bpgn.gz - zip	{ set method raw  }
		png - jpg - jpeg - gif	{ set method raw  }
		default						{ set method zlib }
	}

	return $method
}


proc GetCount {file} {
	# Das SCV-Archiv ist ein Scidb-Format und fuehrt nur die Formate, die
	# Scidb selbst kennt. SI5 gehoert nicht dazu: ein Archiv mit .si5 waere
	# fuer Scidb leer. .si5 ist hier also bewusst nicht aufgezaehlt und darf
	# bei einer SI5-Durchsicht nicht "nachgetragen" werden.
	switch [string tolower [file extension $file]] {
		.sci - .si3 - .si4 - .pgn - .pgn.gz - .bpgn - .bpgn.gz {
			return [::scidc::misc::size $file]
		}
	}
	return 0
}


proc Write {file chan progress} {
	set ext [file extension $file]
	set base [file rootname $file]

	return [::scidc::db::write \
		$base \
		[string range $ext 1 end] \
		$chan \
		[namespace current]::Progress \
		$progress \
	]
}


proc Progress {cmd w {value 0}} {
	switch $cmd {
		start {
			::dialog::progressbar::setMaximum $w $value
			update
		}

		update - finish {
			::dialog::progressbar::tick $w
			update
		}

		ticks {
			return $::dialog::progressbar::ticks
		}

		interrupted? {
			return [::dialog::progressbar::interrupted? $w]
		}
	}
}

} ;# namespace archive


# Die Wahl im Menue: eines der drei Schemata oder "system".
proc schemeChoice {} {
	if {$::colors::FollowSystem} { return system }
	return $::colors::Scheme
}


# "system" uebernimmt das Schema des Desktops und folgt ihm bei jedem Start
# (colors::applySystemScheme). Der Neustart-Hinweis kommt nur, wenn sich das
# Schema gegenueber dem Aufbau der Oberflaeche tatsaechlich aendert.
proc switchColorScheme {choice {restartCmd {}}} {
	if {$choice eq "system"} {
		set ::colors::FollowSystem 1
		::colors::applySystemScheme
	} else {
		set ::colors::FollowSystem 0
		set ::colors::Scheme $choice
	}
	# Das passende ttk-Thema zieht der naechste Start aus dem Schema nach
	# (end.tcl); gespeichert werden nur Schema und FollowSystem.
	set restart [expr {$::colors::Scheme ne $::colors::StartScheme}]
	if {$restart && [llength $restartCmd]} { uplevel #0 $restartCmd }
	return $restart
}


} ;# namespace menu

# vi:set ts=3 sw=3:
