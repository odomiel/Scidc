# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in

.SUFFIXES: .cpp
.PRECIOUS:

INCLUDE	= -I. -I../mstl -I../sys -I../util -I../util/libTeXt -I../util/universalchardet -I../db -I../db/sci -I../db/si3 -I../db/cql
ALL_INCLUDE = $(INCLUDE) $(ZLIB_INC)
CXXFLAGS	+= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(EXTRA_DEBUG_FLAGS) $(SYS_CXXFLAGS)

SRC_CXX = \
	app_application.cpp \
	app_book.cpp \
	app_chessbase_book.cpp \
	app_cql_engine.cpp \
	app_cursor.cpp \
	app_engine.cpp \
	app_exception.cpp \
	app_fam_service.cpp \
	app_move_list_thread.cpp \
	app_multi_cursor.cpp \
	app_player_dictionary.cpp \
	app_polyglot_book.cpp \
	app_subscriber.cpp \
	app_thread.cpp \
	app_tree_admin.cpp \
	app_uci_engine.cpp \
	app_view.cpp \
	app_winboard_engine.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libapp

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

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)
