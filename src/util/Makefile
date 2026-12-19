# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in

INCLUDE	= -I. -I../mstl -I../sys -Ilibhyphenate -Izlib -Iminizip -Iexpat
CXXFLAGS	+= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(SYS_CXXFLAGS) $(TCL_INCLUDE)

SRC_CXX = \
	u_base64_decoder.cpp \
	u_block_file.cpp \
	u_bit_stream.cpp \
	u_byte_stream.cpp \
	u_emoticons.cpp \
	u_exception.cpp \
	u_html.cpp \
	u_http.cpp \
	u_match.cpp \
	u_misc.cpp \
	u_path.cpp \
	u_piped_progress.cpp \
	u_progress.cpp \
	u_rkiss.cpp \
	u_sevenzip.cpp \
	u_zlib_ostream.cpp\
	u_zstream.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libutil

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
	@$(CXX) -c -o $@ -MMD -MP $(CXXFLAGS) $(EXTRA_CXXFLAGS) $(INCLUDE) $<

# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)
