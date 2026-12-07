# TODO - it would be nice if LPATH could be set by the Makefile that
# includes us, since that has to now our path anyway.
LPATH := quests
LSRC := $(filter-out $(LPATH)/quests_test.cc $(LPATH)/worldmap_test.cc $(LPATH)/codex_test.cc,$(wildcard $(LPATH)/*.cc))
LPRODUCTS := 
# Common rules
include common.mk
