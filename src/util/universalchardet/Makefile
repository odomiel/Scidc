# ======================================================================
# Makefile for universalchardet
# ======================================================================
# Inhalt seit 26.12.20-b16: uchardet 0.0.8 (freedesktop.org), src/ und
# src/LangModels/ unveraendert, ohne uchardet.cpp/.h (C-Schnittstelle, hier
# ungenutzt), CMake-Dateien und tools/. Eigene Datei ist allein
# TclCharsetDetector.* (Namen auf Tcl-Kodierungen abbilden).

include ../../../Makefile.in

.SUFFIXES: .cpp
.PRECIOUS:

INCLUDE  = -I.
CXXFLAGS += $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(SYS_CXXFLAGS)

SRC_CXX = \
	CharDistribution.cpp \
	JpCntx.cpp \
	TclCharsetDetector.cpp \
	nsBig5Prober.cpp \
	nsCharSetProber.cpp \
	nsEUCJPProber.cpp \
	nsEUCKRProber.cpp \
	nsEUCTWProber.cpp \
	nsEscCharsetProber.cpp \
	nsEscSM.cpp \
	nsGB2312Prober.cpp \
	nsHebrewProber.cpp \
	nsLatin1Prober.cpp \
	nsMBCSGroupProber.cpp \
	nsMBCSSM.cpp \
	nsSBCSGroupProber.cpp \
	nsSBCharSetProber.cpp \
	nsSJISProber.cpp \
	nsUTF8Prober.cpp \
	nsUniversalDetector.cpp \
	LangModels/LangArabicModel.cpp \
	LangModels/LangBulgarianModel.cpp \
	LangModels/LangCroatianModel.cpp \
	LangModels/LangCzechModel.cpp \
	LangModels/LangDanishModel.cpp \
	LangModels/LangEsperantoModel.cpp \
	LangModels/LangEstonianModel.cpp \
	LangModels/LangFinnishModel.cpp \
	LangModels/LangFrenchModel.cpp \
	LangModels/LangGermanModel.cpp \
	LangModels/LangGreekModel.cpp \
	LangModels/LangHebrewModel.cpp \
	LangModels/LangHungarianModel.cpp \
	LangModels/LangIrishModel.cpp \
	LangModels/LangItalianModel.cpp \
	LangModels/LangLatvianModel.cpp \
	LangModels/LangLithuanianModel.cpp \
	LangModels/LangMalteseModel.cpp \
	LangModels/LangNorwegianModel.cpp \
	LangModels/LangPolishModel.cpp \
	LangModels/LangPortugueseModel.cpp \
	LangModels/LangRomanianModel.cpp \
	LangModels/LangRussianModel.cpp \
	LangModels/LangSlovakModel.cpp \
	LangModels/LangSloveneModel.cpp \
	LangModels/LangSpanishModel.cpp \
	LangModels/LangSwedishModel.cpp \
	LangModels/LangThaiModel.cpp \
	LangModels/LangTurkishModel.cpp \
	LangModels/LangVietnameseModel.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libchardet

all: $(LIB).a

clean:
	@echo "Clean `pwd`"
	@rm -f $(wildcard *.d */*.d */*/*.d)
	@rm -f $(LIB).a $(OBJS) Makefile.bak

depend:
	@: # Abhaengigkeiten entstehen beim Uebersetzen (-MMD -MP)

$(LIB).a: $(OBJS)
	@echo "Building $(LIB).a"
	@rm -f $(LIB).a
	@$(AR) $(ARFLAGS) $(LIB).a $(OBJS)
	@$(RANLIB) $(LIB).a

# Die Suffix-Regel taugt nicht fuer Unterverzeichnisse (Objekt landete hier)
LangModels/%.o: LangModels/%.cpp
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CXXFLAGS:  = )]"
	@$(CXX) -c -o $@ -MMD -MP $(CXXFLAGS) $(EXTRA_CXXFLAGS) $(INCLUDE) $<

.cpp.o:
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CXXFLAGS:  = )]"
	@$(CXX) -c -o $@ -MMD -MP $(CXXFLAGS) $(EXTRA_CXXFLAGS) $(INCLUDE) $<

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
-include $(wildcard *.d LangModels/*.d)
