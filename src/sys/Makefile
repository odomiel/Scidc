# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in

.SUFFIXES: .cpp
.PRECIOUS:

INCLUDE		= -I. -I../util -I../tcl -I../mstl
ALL_INCLUDE	= $(INCLUDE) $(TCL_INCLUDE) $(TK_INCLUDE)
CXXFLAGS		+= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(THR_SUPPORT) $(SYS_CXXFLAGS)
CXXFLAGS		+= $(HAVE_INOTIFY) $(SYS_INOTIFY) $(HAVE_LIBFAM) $(HAVE_STATVFS)

SRC_CXX = \
	sys_info.cpp \
	sys_fam.cpp \
	sys_file.cpp \
	sys_pipe.cpp \
	sys_process.cpp \
	sys_signal.cpp \
	sys_thread.cpp \
	sys_time.cpp \
	sys_timer.cpp \
	sys_utf8.cpp \
	sys_utf8_codec.cpp \
	sys_vfs.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libsys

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

# explciit dependency is required
sys_fam.o: sys_inotify.h

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)
