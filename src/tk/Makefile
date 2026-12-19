# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in

.SUFFIXES: .cpp
.PRECIOUS:

INCL_PRE		=  -I. -I../mstl -I../sys -I../util -I../util/zlib -I../tcl -Isvg -Isvg/agg -Ijpeg
INCL_POST	=
INCLUDE		= $(INCL_PRE) $(INCL_POST)
ALL_INCLUDE	= $(INCL_PRE) $(TCL_INCLUDE) $(TK_INCLUDE) $(X_INCLUDE) $(INCL_POST)
CFLAGS		+= $(OPTIMIZE) $(PROFILING) $(C_DEBUG) $(SYS_CFLAGS)
CXXFLAGS		+= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(SYS_CXXFLAGS) $(USE_INLINE_TEXT)

SRC_CXX = \
	tk_base.cpp \
	tk_busy.cpp \
	tk_fixes.cpp \
	tk_image.cpp \
	tk_init.cpp \
	tk_jpeg.cpp \
	tk_misc.cpp \
	tk_multiwindow.cpp \
	tk_notebook.cpp \
	tk_panedwindow.cpp \
	tk_png.cpp \
	tk_selection.cpp \
	tk_session_manager.cpp \
	tk_twm.cpp \
	tk_window_manager.cpp \
	tk_x11.cpp \
	tk_xcursor.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libtk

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
