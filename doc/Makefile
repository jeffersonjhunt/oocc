# Altered for oocc by Jefferson J Hunt @ OOE, 2026.
# ---- Display info during parsing phase ----
SILENT:=$(findstring s,$(word 1, $(MAKEFLAGS)))
ifneq ($(SILENT),s)
    $(info Using Makefile: $(realpath $(firstword $(MAKEFILE_LIST))) $(MAKECMDGOALS))
endif

ifneq ($(shell echo),)
  CMD_EXE = 1
endif

.PHONY: all mostlyclean clean install zip

.SUFFIXES:

# The user guide is markdown, read as it is: nothing to build. install and zip
# copy it, keeping doc/'s layout so that its links between pages still work.
docdir = $(PREFIX)/share/doc/oocc$(DESTPACKAGE_SUFFIX)

DOCS  = getting-started.md oodos.md
GUIDE = $(wildcard guide/*.md)

ifdef CMD_EXE

install zip:

else # CMD_EXE

INSTALL = install

install:
	$(INSTALL) -d $(DESTDIR)$(docdir) $(DESTDIR)$(docdir)/guide
	$(INSTALL) -m0644 $(DOCS) $(DESTDIR)$(docdir)
	$(INSTALL) -m0644 $(GUIDE) $(DESTDIR)$(docdir)/guide

zip:
	@cd .. && zip oocc $(addprefix doc/,$(DOCS) $(GUIDE))

endif # CMD_EXE

all mostlyclean clean:
