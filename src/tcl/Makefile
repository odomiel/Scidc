# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in
include ../../Makefile.version

.SUFFIXES: .cpp
.PRECIOUS:

INCLUDE	= -I. -I../util/libTeXt -I../mstl -I../sys -I../util -I../util/expat -I../util/universalchardet -I../app -I../db -I../db/si3 -I../db/sci
ALL_INCLUDE	= $(INCLUDE) $(TCL_INCLUDE) $(TK_INCLUDE) $(ZLIB_INC)
CXXFLAGS	+= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(EXTRA_DEBUG_FLAGS) $(SYS_CXXFLAGS) $(SCIDB_VERSION) $(SCIDB_REVISION)

SRC_CXX = \
	tcl_application.cpp \
	tcl_base.cpp \
	tcl_board.cpp \
	tcl_compare.cpp \
	tcl_crosstable.cpp \
	tcl_database.cpp \
	tcl_engine.cpp \
	tcl_exception.cpp \
	tcl_fam.cpp \
	tcl_file.cpp \
	tcl_game.cpp \
	tcl_http.cpp \
	tcl_log.cpp \
	tcl_misc.cpp \
	tcl_pgn_reader.cpp \
	tcl_player.cpp \
	tcl_position.cpp \
	tcl_progress.cpp \
	tcl_sort.cpp \
	tcl_tree.cpp \
	tcl_view.cpp \
	tcl_zlib.cpp \

SRC	= $(SRC_CXX) #$(SRC_C)
OBJS	= $(SRC_CXX:.cpp=.o) #$(SRC_C:.c=.o)
LIB	= libtcl

all: $(LIB).a

clean:
	@echo "Clean `pwd`"
	@rm -f $(wildcard *.d */*.d */*/*.d)
	@rm -f $(LIB).a $(OBJS) Makefile.bak

depend:
	@: # Abhaengigkeiten entstehen beim Uebersetzen (-MMD -MP)

$(LIB).a: $(OBJS)
	@echo "Building $(LIB).a"
	@$(AR) $(ARFLAGS) $(LIB).a $(OBJS)
	@$(RANLIB) $(LIB).a

.cpp.o:
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CXXFLAGS:  = )]"
	@$(CXX) -c -o $@ -MMD -MP $(CXXFLAGS) $(EXTRA_CXXFLAGS) $(ALL_INCLUDE) $<

tcl_misc.o: ../../Makefile.version

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)
