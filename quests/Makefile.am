AM_CPPFLAGS = -I$(top_srcdir)/quests $(WARNINGS) $(DEBUG_LEVEL) $(OPT_LEVEL) $(CPPFLAGS)
if BUILD_EXULT
noinst_LTLIBRARIES = libquests.la
libquests_la_SOURCES =	\
	quest_defs.cc	\
	quest_defs.h	\
	quest_expr.cc	\
	quest_expr.h	\
	quest_hints.cc	\
	quest_hints.h	\
	quest_state.cc	\
	quest_state.h	\
	worldmap_art.cc	\
	worldmap_art.h	\
	worldmap_geo.cc	\
	worldmap_geo.h	\
	worldmap_places.cc	\
	worldmap_places.h	\
	worldmap_poi.cc	\
	worldmap_poi.h	\
	worldmap_store.cc	\
	worldmap_store.h
# Pure logic with no game types; the test builds the sources directly.
check_PROGRAMS = quests_test quest_hints_test worldmap_test
TESTS = quests_test quest_hints_test worldmap_test
quests_test_SOURCES = quests_test.cc quest_defs.cc quest_defs.h quest_expr.cc quest_expr.h quest_state.cc quest_state.h
quests_test_CPPFLAGS = $(AM_CPPFLAGS)
quest_hints_test_SOURCES = quest_hints_test.cc quest_hints.cc quest_hints.h quest_defs.cc quest_defs.h quest_expr.cc quest_expr.h
quest_hints_test_CPPFLAGS = $(AM_CPPFLAGS)
worldmap_test_SOURCES = worldmap_test.cc worldmap_art.cc worldmap_art.h worldmap_geo.cc worldmap_geo.h worldmap_store.cc worldmap_store.h worldmap_places.cc worldmap_places.h worldmap_poi.cc worldmap_poi.h \
	quest_defs.cc quest_defs.h quest_expr.cc quest_expr.h quest_state.cc quest_state.h
worldmap_test_CPPFLAGS = $(AM_CPPFLAGS)
EXTRA_DIST = 		\
	module.mk
endif
CLEANFILES = *~
