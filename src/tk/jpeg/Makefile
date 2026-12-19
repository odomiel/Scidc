# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../../Makefile.in

.SUFFIXES: .cpp

INCLUDE	= -I.
CXXFLAGS	+= $(OPTIMIZE) $(CXX_DEBUG) $(SYS_CXXFLAGS)

SRC_CXX = \
	jpeg_base.cpp \
	jpeg_bit_stream.cpp \
	jpeg_color_conv.cpp \
	jpeg_component.cpp \
	jpeg_dct.cpp \
	jpeg_decoder.cpp \
	jpeg_exception.cpp \
	jpeg_huffman.cpp \
	jpeg_image.cpp \
	jpeg_reader.cpp \
	jpeg_scanline.cpp \
	jpeg_stream.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libjpegd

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

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)
