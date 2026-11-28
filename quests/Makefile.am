AM_CPPFLAGS = -I$(top_srcdir)/quests $(WARNINGS) $(DEBUG_LEVEL) $(OPT_LEVEL) $(CPPFLAGS)
if BUILD_EXULT
noinst_LTLIBRARIES = libquests.la
libquests_la_SOURCES =	\
	quest_defs.cc	\
	quest_defs.h	\
	quest_expr.cc	\
	quest_expr.h	\
	quest_state.cc	\
	quest_state.h
# Pure logic with no game types; the test builds the sources directly.
check_PROGRAMS = quests_test
TESTS = quests_test
quests_test_SOURCES = quests_test.cc quest_defs.cc quest_defs.h quest_expr.cc quest_expr.h quest_state.cc quest_state.h
quests_test_CPPFLAGS = $(AM_CPPFLAGS)
EXTRA_DIST = 		\
	module.mk
endif
CLEANFILES = *~
