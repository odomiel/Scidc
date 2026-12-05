# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================
#
# Uebersetzt den Auszug aus dem LZMA SDK (7-Zip, C/) zu liblzma7z.a.
# Der Name ist absichtlich nicht liblzma: so heisst xz-utils, und eine
# Verwechslung beim Binden faele nicht auf.
#
# -DZ7_ST:            einfaedig, ohne MtCoder/LzFindMt/Threads.
# -DZ7_PPMD_SUPPORT:  7zDec dekodiert auch PPMd-Bloecke.
# ======================================================================

include ../../../Makefile.in

.SUFFIXES: .c

OPTIMIZE	= -O2

CFLAGS	+= $(OPTIMIZE) -DZ7_ST -DZ7_PPMD_SUPPORT $(SYS_CFLAGS)

LIBOBJS =\
	7zAlloc.o \
	7zArcIn.o \
	7zBuf.o \
	7zCrc.o \
	7zCrcOpt.o \
	7zDec.o \
	7zStream.o \
	Alloc.o \
	Bcj2.o \
	Bra.o \
	Bra86.o \
	BraIA64.o \
	CpuArch.o \
	Delta.o \
	LzFind.o \
	LzFindOpt.o \
	Lzma2Dec.o \
	Lzma2Enc.o \
	LzmaDec.o \
	LzmaEnc.o \
	Ppmd7.o \
	Ppmd7Dec.o \

LIB = liblzma7z

all: $(LIB).a

$(LIB).a: $(LIBOBJS)
	@echo "Building $(LIB).a"
	@$(AR) rc $(LIB).a $(LIBOBJS)
	@$(RANLIB) $(LIB).a

clean:
	@echo "Clean `pwd`"
	@rm -f $(LIBOBJS) $(LIB).a

depend:
	# do nothing

.c.o:
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CFLAGS:  = )]"
	@$(CC) -c $(CFLAGS) $(EXTRA_CFLAGS) -MMD -MP -o $@ $<

-include $(LIBOBJS:.o=.d)

# vi:set ts=3 sw=3:
