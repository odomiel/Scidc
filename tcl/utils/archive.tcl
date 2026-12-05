# ======================================================================
# Author : $Author$
# Version: $Revision: 609 $
# Date   : $Date: 2013-01-02 17:35:19 +0000 (Wed, 02 Jan 2013) $
# Url    : $URL$
# ======================================================================

# ======================================================================
# Copyright: (C) 2012-2013 Gregor Cramer
# ======================================================================

# ======================================================================
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
# ======================================================================

namespace eval archive {
namespace eval mc {

set CorruptedArchive			"Archive '%s' is corrupted."
set NotAnArchive				"'%s' is not an archive."
set CorruptedHeader			"Archive header in '%s' is corrupted."
set CannotCreateFile			"Failed to create file '%s'."
set FailedToExtractFile		"Failed to extract file '%s'."
set UnknownCompression		"Unknown compression method '%s'."
set ChecksumError				"Checksum error while extracting '%s'."
set ChecksumErrorDetail		"The extracted file '%s' will be corrupted."
set FileNotReadable			"File '%s' is not readable."
set UsingRawInstead			"Using compression method 'raw' instead."
set CannotOpenArchive		"Cannot open archive '%s'."
set CouldNotCreateArchive	"Could not create archive '%s'."

set PackFile					"Pack %s"
set UnpackFile					"Unpack %s"

}

namespace import ::tcl::mathfunc::min


# The user has to overwrite these procedures.
proc setModTime {file time} {}
proc tick {progress n} {}
proc setMaxTick {progress n} {}
proc setInformation {progress msg} {}
proc logError {msg detail} {}


# Ein Archiv ist eine fremde Datei: Namen und Werte stehen ungeprueft darin.
# Angenommen wird deshalb nur, was hier aufgezaehlt ist. Ein unbekannter
# Eintrag wird uebergangen und nie als Variable gesetzt -- frueher machte
# 'set $attr $value' aus <destDir> das Ziel des Entpackens.
variable HeaderAttrs		{TotalSize Count Format Type}
variable EntryAttrs		{FileName URI FileSize Size Compression Checksum Modified}
variable NumericAttrs	{TotalSize Count FileSize Size Checksum Modified}
variable SizeAttrs		{TotalSize FileSize Size}


# Ein Eintrag landet immer unmittelbar im Zielordner: Ordnerteile (/ und \)
# fallen weg, ein Name, der danach leer, "." oder ".." ist, ist unbrauchbar
# und liefert "". Dieselbe Regel wie bei SC7 (src/util/u_sevenzip.h).
proc entryName {name} {
	set name [lindex [split $name "/\\"] end]
	if {$name in {"" . ..}} { return "" }
	return $name
}


# Liest Attributzeilen bis zur Endmarke und liefert {attr value ...}.
# Wirft, wenn die Datei vorher endet (sonst liefe die Schleife ewig weiter)
# oder ein Zahlenwert keine Zahl ist.
proc ReadAttrs {fd endMark allowed} {
	variable NumericAttrs
	variable SizeAttrs

	set attrs {}
	while {1} {
		if {[gets $fd line] < 0} { return -code error "unexpected end of file" }
		if {$line eq $endMark} { return $attrs }
		if {![regexp {^<([A-Za-z]+)>[ \t]*(.*)$} $line _ attr value]} { continue }
		if {$attr ni $allowed} { continue }
		set value [string trim $value]
		if {$attr in $NumericAttrs && ![string is entier -strict $value]} {
			return -code error "invalid value for $attr"
		}
		if {$attr in $SizeAttrs && $value < 0} {
			return -code error "invalid value for $attr"
		}
		lappend attrs $attr $value
	}
}


# Prueft die Angaben eines Eintrags: Pflichtfelder, ein brauchbarer Name, und
# ein Datenbereich, der innerhalb der Datei liegt. Liefert den bereinigten
# Namen; wirft sonst.
proc CheckEntry {attrs remaining} {
	array set a $attrs
	foreach attr {FileName Size} {
		if {![info exists a($attr)]} { return -code error "missing $attr" }
	}
	set name [entryName $a(FileName)]
	if {[string length $name] == 0} { return -code error "invalid file name" }
	if {$a(Size) > $remaining} { return -code error "data exceeds file" }
	return $name
}


proc inspect {arch {destDir ""}} {
	variable HeaderAttrs
	variable EntryAttrs

	if {[catch {set fd [open $arch "r"]} err]} {
		logError [format $mc::CannotOpenArchive $arch] ""
		return {}
	}
	fconfigure $fd -translation lf
	set fileSize [file size $arch]
	set entries {}
	set header {}
	gets $fd line

	if {$line ne "iveArch"} {
		logError [format $mc::NotAnArchive $arch] ""
		close $fd
		return {}
	}

	if {[string length $destDir] == 0} {
		set destDir [file dirname $arch]
	}

	if {[catch { ReadAttrs $fd "<-- H E A D -->" $HeaderAttrs } attrs]} {
		logError [format $mc::CorruptedHeader $arch] $attrs
		close $fd
		return {}
	}
	foreach {attr value} $attrs { lappend header [list $attr $value] }
	set line "<-- H E A D -->"

	foreach attr {Format Type} {
		if {[lsearch -exact -index 0 $header $attr] == -1} {
			logError [format $mc::CorruptedHeader $arch] ""
			close $fd
			return {}
		}
	}

	while {[tell $fd] < $fileSize} {
		if {$line ne "<-- H E A D -->"} {
			logError [format $mc::CorruptedArchive $arch] ""
			close $fd
			return {}
		}
		if {[catch {
				set raw [ReadAttrs $fd "<-- D A T A -->" $EntryAttrs]
				set name [CheckEntry $raw [expr {$fileSize - [tell $fd]}]]
			} err]} {
			logError [format $mc::CorruptedHeader $arch] $err
			close $fd
			return {}
		}
		set attrs {}
		foreach {attr value} $raw {
			if {$attr eq "FileName"} { set value [file join $destDir $name] }
			if {$attr eq "Size"} { set Size $value }
			lappend attrs [list $attr $value]
		}
		lappend entries $attrs
		seek $fd $Size current
		gets $fd line
		gets $fd line
	}

	close $fd
	return [list $header $entries]
}


proc packFiles {arch baseDir sources progress procCompression
						procGetName {procCount {}} {mapExtension {}}} {
	set TotalSize 0
	set Count 0
	array set formats {}
	set Type single
	set fileAttrs {}
	array set filenames {}
	set fileCount 0
	set pathList {}
	set basedir {}

	foreach f $sources {
		set path [file join $baseDir $f]
		if {[string match http:* $f]} {
			lappend pathList $f
		} elseif {![file readable $path]} {
			logError [format $mc::FileNotReadable $path] ""
		} elseif {[file isdirectory $path]} {
			lappend pathList {*}[GlobDir $path $f]
		} else {
			lappend pathList $f
		}
	}

	foreach f $pathList {
		if {![string match http:* $f]} {
			set path [file join $baseDir $f]
			if {![file readable $path]} {
				logError [format $mc::FileNotReadable $path] ""
			} else {
				file stat $path info
				set FileSize $info(size)
				set Modified $info(mtime)
				set Size $FileSize

				if {[llength $procCount] && $Count >= 0} {
					set count [$procCount $path]
					if {[llength $count] > 0} {
						incr Count $count
					} else {
						set Count -1
					}
				}

				incr TotalSize $FileSize
				set ext [string range [file extension $f] 1 end]
				set Compression [$procCompression $ext]
				switch $Compression {
					raw - zlib {}
					default {
						logError \
							[format $mc::UnknownCompression $Compression] \
							[format $mc::UsingRawInstead] \
							;
						set Compression raw
					}
				}
				if {[llength $mapExtension]} { set ext [$mapExtension $ext] }
				set formats($ext) 1
			}
		}

		set rootname [file rootname  $f]
		if {[info exists filenames($rootname)]} { set Type multi }
		set filenames($rootname) 1
		set attrs [list FileName $f]
		lappend attrs PathName $path

		if {![string match http:* $f]} {
			foreach attr {FileSize Compression Modified} {
				lappend attrs $attr [string trim [set $attr]]
			}
		}

		lappend fileAttrs $attrs
	}

	if {[catch {set fd [open $arch wb]} err]} {
		logError [format $mc::CannotCreateFile $arch] ""
		return -1
	}
	fconfigure $fd -translation lf
	setMaxTick $progress [expr {$TotalSize + 1}]

	puts $fd "iveArch"
	puts $fd "<TotalSize> $TotalSize"
	if {$Count >= 0} { puts $fd "<Count> $Count" }
	puts $fd "<Format> [join [array names formats] ","]"
	puts -nonewline $fd "<Type> $Type"

	foreach attrs $fileAttrs {
		puts $fd ""
		puts $fd "<-- H E A D -->"

		foreach {attr value} $attrs {
			set $attr [string trim $value]
			if {$attr ne "PathName"} { puts $fd "<$attr> $value" }
		}

		setInformation $progress [format $mc::PackFile [$procGetName $FileName]]

		if {![string match http:* $FileName]} {
			puts -nonewline $fd "<Size> "
			set sizeOffs [tell $fd]
			puts $fd "           " ;# placeholder for Size

			puts -nonewline $fd "<Checksum> "
			set checksumOffs [tell $fd]
			puts $fd "           " ;# placeholder for Checksum
		}

		puts $fd "<-- D A T A -->"

		if {![string match http:* $FileName]} {
			if {[catch {set f [open $PathName rb]} err]} {
				logError [format $mc::FileNotReadable $f] ""
				logError [format $mc::CouldNotCreateArchive $arch] ""
				close $fd
				file delete $arch
				return -1
			}
			fconfigure $f -buffering none
			switch $Compression {
				zlib {
					lassign [::zlib::deflate $f $fd [namespace current]::tick $progress] size crc
				}
				raw {
					set size 0
					set buf ""
					set crc 0
					while {$size < $FileSize} {
						set data [read $f 65536]
						incr size [string length $data]
						set crc [::zlib::crc $data $crc]
						puts -nonewline $fd $data
						tick $progress [string length $data]
					}
				}
			}
			close $f
			seek $fd $sizeOffs start
			puts -nonewline $fd $size
			seek $fd $checksumOffs start
			puts -nonewline $fd $crc
			seek $fd 0 end
			incr fileCount
		}
	}

	close $fd
	return $fileCount
}


proc packStreams {arch baseDir sources formats compression
						modified count procWrite procGetName progress} {
	set TotalSize 0
	set Count $count
	set Type single
	set fileAttrs {}
	set fileCount 0

	if {[catch {set fd [open $arch wb]} err]} {
		logError [format $mc::CannotCreateFile $arch] ""
		return -1
	}
	fconfigure $fd -translation lf

	puts $fd "iveArch"
	puts -nonewline $fd "<TotalSize> "
	set offs(TotalSize) [tell $fd]
	puts $fd "           " ;# placeholder
	puts $fd "<Count> $Count"
	puts $fd "<Format> [join $formats ","]"
	puts -nonewline $fd "<Type> single"

	set TotalSize 0

	foreach FileName $sources {
		if {![string match http:* $FileName]} {
			set PathName [file join $baseDir $FileName]
			setInformation $progress [format $mc::PackFile [$procGetName $FileName]]

			puts $fd ""
			puts $fd "<-- H E A D -->"

			# Nur der Dateiname: die Quellen sind hier volle Pfade, und ein Leser
			# legt jeden Eintrag ohnehin unmittelbar im Zielordner ab.
			puts $fd "<FileName> [file tail $FileName]"
			puts -nonewline $fd "<FileSize> "
			set offs($FileName,FileSize) [tell $fd]
			puts $fd "           " ;# placeholder
			puts $fd "<Compression> $compression"
			puts $fd "<Modified> $modified"

			foreach attr {Size Checksum} {
				puts -nonewline $fd "<$attr> "
				set offs($FileName,$attr) [tell $fd]
				puts $fd "           " ;# placeholder
			}

			puts $fd "<-- D A T A -->"

			lassign [$procWrite $PathName $fd $progress] FileSize Size Checksum
			incr $TotalSize $FileSize

			foreach attr {FileSize Size Checksum} {
				seek $fd $offs($FileName,$attr) start
				puts -nonewline $fd [set $attr]
			}

			seek $fd 0 end
		}
	}

	seek $fd $offs(TotalSize) start
	puts -nonewline $fd $TotalSize
	close $fd

	return $fileCount
}


proc unpack {arch procGetName progress {destDir ""}} {
	variable HeaderAttrs
	variable EntryAttrs

	if {[catch {set fd [open $arch "r"]} err]} {
		logError [format $mc::CannotCreateFile $arch] ""
		return 0
	}
	fconfigure $fd -translation lf
	set fileSize [file size $arch]
	set entries {}
	set header {}
	gets $fd line

	if {$line ne "iveArch"} {
		logError [format $mc::NotAnArchive $arch] ""
		close $fd
		return 0
	}

	set TotalSize 0
	if {[catch { ReadAttrs $fd "<-- H E A D -->" $HeaderAttrs } attrs]} {
		logError [format $mc::CorruptedHeader $arch] $attrs
		close $fd
		return 0
	}
	foreach {attr value} $attrs { set $attr $value }
	set line "<-- H E A D -->"

	setMaxTick $progress [expr {$TotalSize + 1}]

	if {[string length $destDir] == 0} {
		set destDir [file dirname $arch]
	}

	set rc 1

	while {[tell $fd] < $fileSize} {
		if {$line ne "<-- H E A D -->"} {
			logError [format $mc::CorruptedArchive $arch] ""
			close $fd
			return 0
		}
		set attrs {}
		set Compression raw
		unset -nocomplain FileName URI FileSize Size Checksum Modified
		if {[catch {
				set raw [ReadAttrs $fd "<-- D A T A -->" $EntryAttrs]
				set name [CheckEntry $raw [expr {$fileSize - [tell $fd]}]]
			} err]} {
			logError [format $mc::CorruptedHeader $arch] $err
			close $fd
			return 0
		}
		# Nur Namen aus EntryAttrs, also keine der eigenen Variablen.
		foreach {attr value} $raw { set $attr $value }
		set FileName $name
		setInformation $progress [format $mc::UnpackFile [$procGetName $FileName]]
		lappend entries $attrs
		set destFilename [file join $destDir $FileName]
		if {[info exists URI] && [string match http:* $URI]} {
			# TODO
		} else {
			set dir [file dirname $destFilename]
			if {![file exists $dir]} { file mkdir $dir }
			if {[catch {set f [open $destFilename wb]} err]} {
				logError [format $mc::CannotCreateFile $destFilename] ""
				set rc 0
				seek $fd $Size current 
				tick $progress $Size
			} else {
				fconfigure $f -buffering none
				set ok 1
				switch $Compression {
					zlib {
						lassign [::zlib::inflate $fd $f $Size [namespace current]::tick $progress] size crc
					}
					raw {
						# Die Daten sind Bytes, keine Zeilen: der Kanal steht fuer den
						# Kopf auf Text, und unter Tcl 9 bricht das Lesen dann am ersten
						# Byte ab, das kein UTF-8 ist (etwa in einer .pgn.gz).
						set enc [fconfigure $fd -encoding]
						fconfigure $fd -translation binary
						set remaining $Size
						set crc 0
						set buf ""
						while {$remaining > 0} {
							set data [read $fd [min $remaining 65536]]
							if {[string length $data] == 0} { break }
							set remaining [expr {$remaining - [string length $data]}]
							tick $progress [string length $data]
							switch $Compression {
								zlib {
									set data [::zlib::inflate $data $buf]
									set buf $data
								}
							}
							set crc [::zlib::crc $data $crc]
							puts -nonewline $f $data
						}
						fconfigure $fd -translation lf -encoding $enc
					}
					default {
						logError \
							[format $mc::FailedToExtractFile $FileName] \
							[format $mc::UnknownCompression $Compression] \
							;
						set rc 0
						set ok 0
						seek $fd $Size current 
						tick $progress $Size
					}
				}
				close $f
				if {$ok} {
					if {[info exists Modified]} {
						setModTime $destFilename $Modified
					}
					if {[info exists Checksum]} {
						if {$crc != $Checksum} {
							logError \
								[format $mc::ChecksumError $FileName] \
								[format $mc::ChecksumErrorDetail $destFilename] \
								;
							set rc 0
						}
					}
				} else {
					file delete $destFilename
				}
			}
		}
		gets $fd line
		gets $fd line
	}

	close $fd
	return $rc
}


proc GlobDir {dir subdir} {
	set result {}

	foreach f [glob -directory $dir *] {
		if {[file isdirectory $f]} {
			lappend result {*}[GlobDir $f [file join $subdir [file tail $f]]]
		} else {
			lappend result [file join $subdir [file tail $f]]
		}
	}

	return $result
}

} ;# namespace archive

# vi:set ts=3 sw=3:
