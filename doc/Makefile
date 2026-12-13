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

# The user guide and the release notes are markdown, read as they are: nothing
# to build. install and zip copy them with the files their pages link (README, CHANGELOG,
# LICENSE, TRADEMARKS.md, the spec, OOCLib's README and the licences), in the
# source tree's layout under share/doc/oocc, so that every link between them
# still works (R1R-9).
docdir = $(PREFIX)/share/doc/oocc$(DESTPACKAGE_SUFFIX)

DOCS     = getting-started.md oodos.md
RELEASE  = $(wildcard release/*.md)
GUIDE    = $(wildcard guide/*.md)
SPEC     = ../spec/abi-65816.md ../spec/run816-hostio.md
LICENSES = $(wildcard ../licenses/*)

ifdef CMD_EXE

install zip:

else # CMD_EXE

INSTALL = install

install:
	$(INSTALL) -d $(DESTDIR)$(docdir)/doc/guide $(DESTDIR)$(docdir)/doc/release $(DESTDIR)$(docdir)/spec \
		$(DESTDIR)$(docdir)/libsrc/ooclib $(DESTDIR)$(docdir)/licenses
	$(INSTALL) -m0644 ../README.md ../CHANGELOG.md ../LICENSE ../TRADEMARKS.md $(DESTDIR)$(docdir)
	$(INSTALL) -m0644 $(DOCS) $(DESTDIR)$(docdir)/doc
	$(INSTALL) -m0644 $(GUIDE) $(DESTDIR)$(docdir)/doc/guide
	$(INSTALL) -m0644 $(RELEASE) $(DESTDIR)$(docdir)/doc/release
	$(INSTALL) -m0644 $(SPEC) $(DESTDIR)$(docdir)/spec
	$(INSTALL) -m0644 ../libsrc/ooclib/README.md $(DESTDIR)$(docdir)/libsrc/ooclib
	$(INSTALL) -m0644 $(LICENSES) $(DESTDIR)$(docdir)/licenses

zip:
	@cd .. && zip oocc README.md CHANGELOG.md LICENSE TRADEMARKS.md $(addprefix doc/,$(DOCS) $(GUIDE) $(RELEASE)) $(SPEC:../%=%) libsrc/ooclib/README.md \
		$(LICENSES:../%=%)

endif # CMD_EXE

all mostlyclean clean:
