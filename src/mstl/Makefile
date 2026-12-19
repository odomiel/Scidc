# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in

.SUFFIXES: .cpp
.PRECIOUS:

INCLUDE	= -I.
CFLAGS	+= $(OPTIMIZE) $(PROFILING) $(C_DEBUG) $(SYS_CFLAGS)
CXXFLAGS	+= $(CXX_DEBUG) $(OPTIMIZE) $(PROFILING) $(SYS_CXXFLAGS)

SRC_CXX = \
	m_algorithm.cpp \
	m_assert.cpp \
	m_backtrace.cpp \
	m_bitfield128.cpp \
	m_bit_functions.cpp \
	m_bitset.cpp \
	m_bitset_iterator.cpp \
	m_byte_buf.cpp \
	m_equiv_classes.cpp \
	m_exception.cpp \
	m_file.cpp \
	m_fstream.cpp \
	m_hash.cpp \
	m_ifstream.cpp \
	m_ios.cpp \
	m_istream.cpp \
	m_match.cpp \
	m_ofstream.cpp \
	m_ostream.cpp \
	m_sstream.cpp \
	m_string.cpp \
	m_uint128.cpp \

SRC_C = m_stdio.c

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o) $(SRC_C:.c=.o)
LIB	= libmstl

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

.c.o:
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CFLAGS:  = )]"
	@$(CC) -c -o $@ -MMD -MP $(CFLAGS) $(EXTRA_CFLAGS) $(INCLUDE) $*.c

.cpp.o:
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CXXFLAGS:  = )]"
	@$(CXX) -c -o $@ -MMD -MP $(CXXFLAGS) $(EXTRA_CXXFLAGS) $(INCLUDE) $*.cpp

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d)
