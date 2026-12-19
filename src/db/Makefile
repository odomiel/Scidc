# ======================================================================
# Makefile for Scidc for Unix operating systems
# ======================================================================

include ../../Makefile.in

.SUFFIXES: .cpp
.PRECIOUS:

INCLUDE	= -I. -Icql -Isci -Isci/v91 -Isci/v92 -Isci/v93 -Isi3 -I../mstl -I../util -I../util/libTeXt -I../util/universalchardet -I../util/expat -I../sys $(ZLIB_INC)
CXXFLAGS	+= $(OPTIMIZE) $(PROFILING) $(CXX_DEBUG) $(EXTRA_DEBUG_FLAGS) $(SYS_CXXFLAGS) $(TCL_INCLUDE) -DSCI_NAMEBASE_FIX=1

SRC_CXX = \
	cql/cql_common.cpp \
	cql/cql_designator.cpp \
	cql/cql_engine.cpp \
	cql/cql_match.cpp \
	cql/cql_match_board.cpp \
	cql/cql_match_info.cpp \
	cql/cql_match_move.cpp \
	cql/cql_pawn_count.cpp \
	cql/cql_transform.cpp \
	cql/cql_piece_type_designator.cpp \
	cql/cql_position.cpp \
	cql/cql_relation.cpp \
	db_annotation.cpp \
	db_board.cpp \
	db_board_base.cpp \
	db_bpgn_reader.cpp \
	db_clock.cpp \
	db_comment.cpp \
	db_common.cpp \
	db_consumer.cpp \
	db_database.cpp \
	db_database_content.cpp \
	db_database_codec.cpp \
	db_date.cpp \
	db_eco.cpp \
	db_edit_key.cpp \
	db_edit_node.cpp \
	db_engine_list.cpp \
	db_exception.cpp \
	db_file_offsets.cpp \
	db_filter.cpp \
	db_game.cpp \
	db_game_data.cpp \
	db_game_info.cpp \
	db_guess.cpp \
	db_guess_antichess.cpp \
	db_guess_eval.cpp \
	db_home_pawns.cpp \
	db_info_consumer.cpp \
	db_line.cpp \
	db_log.cpp \
	db_mark.cpp \
	db_mark_set.cpp \
	db_move.cpp \
	db_move_info.cpp \
	db_move_info_set.cpp \
	db_move_list.cpp \
	db_move_node.cpp \
	db_multi_base.cpp \
	db_namebase.cpp \
	db_namebase_entry.cpp \
	db_namebases.cpp \
	db_pgn_reader.cpp \
	db_pgn_writer.cpp \
	db_player.cpp \
	db_player_stats.cpp \
	db_probe.cpp \
	db_producer.cpp \
	db_provider.cpp \
	db_query.cpp \
	db_reader.cpp \
	db_search.cpp \
	db_selector.cpp \
	db_signature.cpp \
	db_site.cpp \
	db_statistic.cpp \
	db_tablebase.cpp \
	db_tag_set.cpp \
	db_time_table.cpp \
	db_tournament_table.cpp \
	db_tree.cpp \
	db_tree_info.cpp \
	db_tree_cache.cpp \
	db_time.cpp \
	db_var_consumer.cpp \
	db_writer.cpp \
	sci/sci_codec.cpp \
	sci/sci_consumer.cpp \
	sci/sci_decoder.cpp \
	sci/sci_decoder_position.cpp \
	sci/sci_encoder.cpp \
	sci/sci_encoder_position.cpp \
	sci/v91/sci_v91_codec.cpp \
	sci/v91/sci_v91_decoder.cpp \
	sci/v91/sci_v91_decoder_position.cpp \
	sci/v92/sci_v92_codec.cpp \
	sci/v92/sci_v92_decoder.cpp \
	sci/v92/sci_v92_decoder_position.cpp \
	sci/v93/sci_v93_codec.cpp \
	sci/v93/sci_v93_decoder.cpp \
	sci/v93/sci_v93_decoder_position.cpp \
	si3/si3_codec.cpp \
	si3/si3_consumer.cpp \
	si3/si3_decoder.cpp \
	si3/si3_decoder_position.cpp \
	si3/si3_encoder.cpp \
	si3/si3_encoder_position.cpp \
	si3/si3_name_list.cpp \
	si3/si3_stored_line.cpp \

SRC	= $(SRC_CXX)
OBJS	= $(SRC_CXX:.cpp=.o)
LIB	= libdb

all: $(LIB).a

clean:
	@echo "Clean `pwd`"
	@rm -f $(wildcard *.d */*.d */*/*.d)
	@rm -f $(LIB).a $(LIB)stubs.a $(OBJS) db_eco_table.o db_eco_table_stubs.o Makefile.bak

depend:
	@: # Abhaengigkeiten entstehen beim Uebersetzen (-MMD -MP)

$(LIB).a: $(OBJS) db_eco_table.o
	@echo "Building $(LIB).a"
	@$(AR) $(ARFLAGS) $(LIB).a $(OBJS) db_eco_table.o
	@$(RANLIB) $(LIB).a

$(LIB)stubs.a: $(OBJS) db_eco_table_stubs.o
	@echo "Building $(LIB)stubs.a"
	@$(AR) $(ARFLAGS) $(LIB)stubs.a $(OBJS) db_eco_table_stubs.o
	@$(RANLIB) $(LIB)stubs.a

db_eco_table_stubs.o: db_eco_table_stubs.cpp

.cpp.o:
	@echo "Compiling `awk 'BEGIN { printf "%-30s", "$<" }'`  [$(CXXFLAGS:  = )]"
	@$(CXX) -c -o $@ -MMD -MP $(CXXFLAGS) $(EXTRA_CXXFLAGS) $(INCLUDE) $<

# vi:set ts=3 sw=3:
# Abhaengigkeiten erzeugt der Compiler beim Uebersetzen (-MMD -MP, seit 26.12.19-b16).
# Die frueheren makedepend-Listen waren veraltet: neue Einheiten fehlten, und nach einer
# Header-Aenderung wurde nicht alles neu uebersetzt.
-include $(wildcard *.d */*.d */*/*.d)
