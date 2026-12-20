# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../Makefile.in
include ../Makefile.version

.SUFFIXES: .cpp

TK_PROGRAM		= tkscidc$(SUFFIX)
TCL_PROGRAM		= tclscidc$(SUFFIX)

INCLUDE			= -I. -Imstl -Iutil -Idb -Idb/sci -Idb/si3 -Iutil/universalchardet -Iapp -Itcl -Itk -Isys
ALL_INCLUDE		= $(INCLUDE) $(TCL_INCLUDE) $(TK_INCLUDE) $(X_INCLUDE) $(ZLIB_INC)
ALL_CXXFLAGS	= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(CXXFLAGS) $(SYS_CXXFLAGS)
MINIZIP_LIB		= -Lutil/minizip -lminizip

MAKEFLAGS		+= --no-print-directory
LDFLAGS			+= $(SYS_LDFLAGS)

LIBS_BASE = \
	mstl/libmstl.a \

LIBS_STUBS = \
	db/libdbstubs.a \
	util/libutil.a \
	util/libTeXt/libTeXt.a \
	mstl/libmstl.a \

LIBS = \
	app/libapp.a \
	db/libdb.a \
	mstl/libmstl.a \
	util/libutil.a \
	sys/libsys.a \
	util/libTeXt/libTeXt.a \
	mstl/libmstl.a \
	util/libhyphenate/libhyphenate.a \
	util/universalchardet/libchardet.a \
	util/lzma/liblzma7z.a \

TCL_LIBS = \
	tcl/libtcl.a \

TK_LIBS = \
	tk/libtk.a \
	tk/svg/libsvg.a \
	tk/svg/agg/libagg.a \
	tk/jpeg/libjpegd.a \
	tk/treectrl/libtreectrl.a \
	tk/html/libTkhtml3.a \
	tk/tkdnd/libtkDnd.a \

ifneq ($(USE_INLINE_TEXT),)
	TK_LIBS += tk/text/libTkText.a
endif

SRC = \
	best_move.cpp \
	cdb2sci.cpp \
	code2eco.cpp \
	dump_eco.cpp \
	eco2code.cpp \
	extend_eco.cpp \
	pawn_progress.cpp \
	pgn_split_eco.cpp \
	recover_index.cpp \
	tkscidc.cpp \
	tclscidc.cpp \

ALL_LIBS = $(LIBS) $(TCL_LIBRARY) $(ZZIPLIB_LIB) $(MINIZIP_LIB) $(ZLIB_LIB) $(EXPAT_LIB) $(FAM_LIB) -lpthread
ALL_TK_LIBS = $(TCL_LIBS) $(TK_LIBS) $(TK_LIBRARY) $(X_LIBRARY)
#ALL_TK_LIBS = $(TCL_LIBS) $(TK_LIBS) -L/usr/local/lib -ltk $(X_LIBRARY)

SUBDIRS = db app mstl sys tcl tk/jpeg tk/svg/agg tk/svg tk/treectrl tk/html tk/text tk/tkdnd tk util util/minizip util/libTeXt util/universalchardet util/libhyphenate util/lzma $(LIB_SUBDIRS)

TARGETS = extend_eco dump_eco code2eco eco2code best_move guess_move pawn_progress cdb2sci $(TK_PROGRAM) $(TCL_PROGRAM)

# Tests der DB-Schicht (Lage 2). Sie binden dieselben Bibliotheken wie
# cdb2sci und brauchen weder Tcl-Oberflaeche noch Bildschirm.
TEST_PROGRAM	= dbtest
TEST_SRC = \
	tests/t_main.cpp \
	tests/t_byte_stream.cpp \
	tests/t_decoder.cpp \
	tests/t_date.cpp \
	tests/t_board.cpp \
	tests/t_signature.cpp \
	tests/t_sci_decoder.cpp \
	tests/t_si5_name_list.cpp \
	tests/t_mark.cpp \
	tests/t_bit_functions.cpp \
	tests/t_sevenzip.cpp \
	tests/t_range_list.cpp \
	tests/t_guess_eval.cpp \
	tests/t_pawn_count.cpp \
	tests/t_transform.cpp \
	tests/t_ring.cpp \
	tests/t_mstl_move.cpp \
	tests/t_move.cpp \
	tests/t_chardet.cpp \

# tkRangeList.c gehoert zum Text-Widget (libTkText.a); fuer t_range_list
# wird nur diese eine Datei uebersetzt, das Widget selbst braucht Tk.
TEST_OBJ = $(TEST_SRC:.cpp=.o) tests/tk_range_list.o

# Erst die Bibliotheken, dann binden -- in zwei Aufrufen nacheinander, wie bei
# "check". Standen "recursive" und die Programme als gleichrangige Voraussetzungen
# da, lief unter make -j das Binden neben dem Bau der Bibliotheken her: die
# Regeln fuer $(LIBS) haben keine Voraussetzungen, eine vorhandene .a galt als
# aktuell, und gebunden wurde gegen den alten Stand (bis 26.12.19-b16). Im
# zweiten Aufruf werden die .a frisch angesehen.
all: check-mtime
	@$(MAKE) recursive
	@$(MAKE) cdb2sci $(TK_PROGRAM) $(TCL_PROGRAM)

tkscidc-only:
	@$(MAKE) recursive
	@$(MAKE) $(TK_PROGRAM)

check-mtime:
	@if [ -f $(TK_PROGRAM) ]; then                             \
		if [ $(TK_PROGRAM) -ot ../Makefile.in ]; then           \
			echo "src/$(TK_PROGRAM) is older than Makefile.in."; \
			echo "It is recommended to use \"make clean\" at";   \
			echo "first. Touch src/$(TK_PROGRAM) if you think";  \
			echo "you don't need this.";                         \
			exit 1;                                              \
		fi                                                      \
	fi

install-executables: recursive cdb2sci $(TK_PROGRAM)
	@echo "Install executables"
	@install -m 755 -d $(BINDIR)
	@install -m 755 -p $(TK_PROGRAM) $(BINDIR)
	@install -m 755 -p $(TCL_PROGRAM) $(BINDIR)
	@install -m 755 -p cdb2sci $(BINDIR)

uninstall-executables:
	@echo "Uninstall executables"
	@rm -f $(BINDIR)/$(TK_PROGRAM)
	@rm -f $(BINDIR)/$(TCL_PROGRAM)
	@rm -f $(BINDIR)/cdb2sci

install-scripts:
	@echo "Install TeXt scripts"
	@install -m 755 -d $(SHAREDIR)/scripts
	@install -m 644 -p util/libTeXt/plain.eXt $(SHAREDIR)/scripts

uninstall-scripts:
	@echo "Uninstall TeXt scripts"
	@if [ -d $(SHAREDIR)/scripts ]; then                                                        \
		rm -f $(SHAREDIR)/scripts/plain.eXt;                                                     \
		if [ "`find $(SHAREDIR)/scripts -type d -empty`" = "`ls -d $(SHAREDIR)/scripts`" ]; then \
			rmdir $(SHAREDIR)/scripts;                                                            \
		fi;                                                                                      \
	fi

# Nur die Dateien, die zur Laufzeit tatsaechlich gelesen werden. Frueher stand
# hier "data/*.*", was das gesamte Verzeichnis mitinstallierte - auch reine
# Bau-Eingaben (eco.orig), die Konvertierskripte und historische Ratinglisten,
# die kein Codepfad mehr oeffnet. Wer hier etwas ergaenzt, pruefe zuerst, ob
# load.tcl (oder ein anderer Aufrufer von ::scidc::app::load) die Datei anfasst.
RUNTIME_DATA = eco.bin engines.txt cities.txt players_list.zip

install-data:
	@echo "Install data"
	@install -m 755 -d $(SHAREDIR)/data
	@for f in $(RUNTIME_DATA); do install -m 644 -p data/$$f $(SHAREDIR)/data; done

uninstall-data:
	@echo "Uninstall data files"
	@if [ -d $(SHAREDIR)/data ]; then                                                     \
		for f in $(RUNTIME_DATA); do rm -f $(SHAREDIR)/data/$$f; done;                     \
		if [ "`find $(SHAREDIR)/data -type d -empty`" = "`ls -d $(SHAREDIR)/data`" ]; then \
			rmdir $(SHAREDIR)/data;                                                         \
		fi;                                                                                \
	fi

install-hyphen:
	@echo "Install hyphenation files"
	@install -m 755 -d $(SHAREDIR)/hyphen/pattern
	@install -m 755 -d $(SHAREDIR)/hyphen/dict
	@install -m 644 -p util/libhyphenate/pattern/*.dat $(SHAREDIR)/hyphen/pattern
	@install -m 644 -p util/libhyphenate/dict/*.dat $(SHAREDIR)/hyphen/dict

uninstall-hyphen:
	@echo "Uninstall hyphenation files"
	@if [ -d $(SHAREDIR)/hyphen ]; then                                                       \
		for dir in pattern dict; do                                                            \
			dst=$(SHAREDIR)/hyphen/$$dir;                                                       \
			if [ -d $$dst ]; then                                                               \
				for f in `ls util/libhyphenate/$$dir/*.dat`; do                                  \
					rm -f $$dst/`basename $$f`;                                                   \
				done;                                                                            \
				if [ "`find $$dst -type d -empty`" = "`ls -d $$dst`" ]; then                     \
					rmdir $$dst;                                                                  \
				fi;                                                                              \
			fi;                                                                                 \
		done;                                                                                  \
		if [ "`find $(SHAREDIR)/hyphen -type d -empty`" = "`ls -d $(SHAREDIR)/hyphen`" ]; then \
			rmdir $(SHAREDIR)/hyphen;                                                           \
		fi;                                                                                    \
	fi

install: install-executables install-scripts install-data install-hyphen

uninstall: uninstall-executables uninstall-scripts uninstall-data uninstall-hyphen
	@if [ -d $(SHAREDIR) ]; then                                                \
		if [ "`find $(SHAREDIR) -type d -empty`" = "`ls -d $(SHAREDIR)`" ]; then \
			rmdir $(SHAREDIR);                                                    \
		fi;                                                                      \
	fi

clean:
	@echo "Clean `pwd`"
	@rm -f $(wildcard *.d */*.d */*/*.d)
	@rm -f $(TARGETS) Makefile.bak
	@rm -f $(SRC:.cpp=.o)
	@rm -f $(TEST_PROGRAM) $(TEST_OBJ) $(TEST_OBJ:.o=.d)
	@for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir clean; \
	done

clean-db:
	@for dir in app db; do \
		$(MAKE) -C $$dir clean; \
	done

depend:
	@: # Abhaengigkeiten entstehen beim Uebersetzen (-MMD -MP)
	@for dir in $(SUBDIRS); do  \
		$(MAKE) -C $$dir depend; \
	done

recursive:
	@for dir in $(SUBDIRS); do           \
		$(MAKE) -C $$dir;                 \
		if [ $$? != 0 ]; then exit 1; fi; \
	done

mstl/libmstl.a:
	$(MAKE) -C mstl

sys/libsys.a:
	$(MAKE) -C sys

util/libutil.a:
	$(MAKE) -C util

util/minizip/libminizip.a:
	$(MAKE) -C util/libminizip

util/zzip/libzzip.a:
	$(MAKE) -C util/zzip

util/libTeXt/libTeXt.a:
	$(MAKE) -C util/libTeXt

util/universalchardet/chardet.a:
	$(MAKE) -C util/universalchardet

util/libhyphenate/libhyphenate.a:
	$(MAKE) -C util/libhyphenate

util/lzma/liblzma7z.a:
	$(MAKE) -C util/lzma

tcl/libtcl.a:
	$(MAKE) -C tcl

tk/libtk.a:
	$(MAKE) -C tk

tk/jpeg/libjpegd.a:
	$(MAKE) -C tk/jpeg

tk/svg/libsvg.a:
	$(MAKE) -C tk/svg

tk/svg/agg/libagg.a:
	$(MAKE) -C tk/svg/agg

tk/treectrl/libtreectrl.a:
	$(MAKE) -C tk/treectrl

tk/html/libTkhtml3.a:
	$(MAKE) -C tk/html

tk/text/libTkText.a:
	$(MAKE) -C tk/html

db/libapp.a:
	$(MAKE) -C app

db/libdb.a:
	$(MAKE) -C db

db/libdbstubs.a:
	$(MAKE) -C db libdbstubs.a

#permute_eco: permute_eco.o $(LIBS)
#	@echo "Building $@"
#	@$(CXX) -o $@ $< $(LDFLAGS) $(LIBS_STUBS)

extend_eco: extend_eco.o $(LIBS_STUBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(LIBS_STUBS)

dump_eco: dump_eco.o $(LIBS_STUBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) -Idb/si3 -DBROKEN_LINKER_HACK=1 $(LIBS_STUBS)

eco2code: eco2code.o $(LIBS_STUBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(LIBS_STUBS)

code2eco: code2eco.o $(LIBS_STUBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(LIBS_STUBS)

pawn_progress: pawn_progress.o $(LIBS_STUBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(LIBS_STUBS)

best_move: best_move.o $(LIBS) $(TCL_LIBS) $(TK_LIBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(ALL_TK_LIBS) $(ALL_LIBS)

pgn_split_eco: pgn_split_eco.o $(LIBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(ALL_LIBS)

cdb2sci: cdb2sci.o $(LIBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(PROFILING) $(ALL_LIBS)

recover_index: recover_index.o $(LIBS)
	@echo "Building $@"
	@$(CXX) -o $@ $< $(LDFLAGS) $(PROFILING) $(ALL_LIBS)

$(TEST_PROGRAM): $(TEST_OBJ) $(LIBS)
	@echo "Building $@"
	@$(CXX) -o $@ $(TEST_OBJ) $(LDFLAGS) $(ALL_LIBS)

# -MMD/-MP erzeugt die Abhaengigkeiten mit: ohne sie uebersieht make eine
# geaenderte t_assert.h oder einen geaenderten Kopf der DB-Schicht, und ein
# veraltetes Objekt laeuft mit einer anderen Zusicherung weiter.
tests/%.o: tests/%.cpp
	@echo "Compiling $@"
	@$(CXX) -c -o $@ -MMD -MP $(ALL_CXXFLAGS) $(EXTRA_CXXFLAGS) $(EXTRA_DEBUG_FLAGS) \
		$(ALL_INCLUDE) -DSHAREDIR=\"$(DATADIR)\" $(SCIDB_VERSION) $(SCIDB_REVISION) $<

tests/tk_range_list.o: tk/text/tkRangeList.c
	@echo "Compiling $@"
	@$(CC) -c -o $@ -MMD -MP -std=c99 $(CFLAGS) $(EXTRA_CFLAGS) -DMODULE_SCOPE="" \
		-Itk/text $(TCL_INCLUDE) $(TK_INCLUDE) $(X_INCLUDE) $<

-include $(TEST_OBJ:.o=.d)

# Erst die Bibliotheken, dann das Testprogramm, dann laufen lassen --
# nacheinander, weil $(LIBS) hier keine eigenen Regeln haben.
check:
	@$(MAKE) recursive
	@$(MAKE) $(TEST_PROGRAM)
	@./$(TEST_PROGRAM)

# Dieselbe Reihe unter -fsanitize=undefined. Einige Zusagen lassen sich am
# Ergebnis nicht pruefen: ein Schieben um die ganze Typbreite ist undefiniert,
# der x86-Befehl maskiert die Weite aber selbst -- tests/t_bit_functions.cpp
# ist darum auch am alten Stand gruen. Das Skript baut in einen eigenen
# Objektbaum (build-ubsan/), damit hier keine instrumentierten Objekte liegen
# bleiben; Einzelheiten in seinem Kopf.
check-ubsan:
	@bash ../tools/check-ubsan.sh

$(TCL_PROGRAM): tclscidc.o $(TCL_LIBS) $(ZLIB_LIB)
	@echo "Building $(TCL_PROGRAM)"
	@$(CXX) -o $@ $< $(LDFLAGS) $(TCL_LIBRARY) $(ZLIB_LIB)

$(TK_PROGRAM): tkscidc.o $(LIBS) $(TCL_LIBS) $(TK_LIBS)
	@echo "Building $(TK_PROGRAM)"
	@$(CXX) -o $@ $< $(LDFLAGS) $(PROFILING) $(ALL_TK_LIBS) $(ALL_LIBS)

.cpp.o:
	@echo "Compiling $@  [$(ALL_CXXFLAGS:  = )]"
	@$(CXX) -c -o $@ -MMD -MP $(ALL_CXXFLAGS) $(EXTRA_CXXFLAGS) $(EXTRA_DEBUG_FLAGS) $(ALL_INCLUDE) -DSHAREDIR=\"$(DATADIR)\" $(SCIDB_VERSION) $(SCIDB_REVISION) $<

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)

# ======================================================================
# Versionsverwaltung
# ======================================================================
.PHONY: all tkscidc-only recursive bump-version check check-ubsan
bump-version:
	@python3 ../tools/bump-version.py
