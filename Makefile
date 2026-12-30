# Altered for oocc by Jefferson J Hunt @ OOE, 2026.
# ---- Display info during parsing phase ----
SILENT:=$(findstring s,$(word 1, $(MAKEFLAGS)))
ifneq ($(SILENT),s)
    $(info Using Makefile: $(realpath $(firstword $(MAKEFILE_LIST))) $(MAKECMDGOALS))
endif

.PHONY: all mostlyclean clean install zip avail unavail bin lib oodos-tools oodos-library test checkstyle check checkprefix

.SUFFIXES:

all:
	@$(MAKE) -C src         --no-print-directory $@
	@$(MAKE) -C libsrc      --no-print-directory $@
	@$(MAKE) checkprefix    --no-print-directory

zip:
	@$(MAKE) -C src         --no-print-directory $@
	@$(MAKE) -C libsrc      --no-print-directory $@
	@$(MAKE) -C doc         --no-print-directory $@

install:
ifndef PREFIX
ifndef DESTDIR
	$(error Error: PREFIX or DESTDIR must be set for install to work)
endif
endif
	@$(MAKE) -C src        --no-print-directory $@
	@$(MAKE) -C libsrc     --no-print-directory $@
	@$(MAKE) -C doc        --no-print-directory $@

mostlyclean clean:
	@$(MAKE) -C src        --no-print-directory $@
	@$(MAKE) -C libsrc     --no-print-directory $@
	@$(MAKE) -C test/asm   --no-print-directory clean

avail unavail:
# FIXME: actually not true, PREFIX is ignored?
#ifndef PREFIX
#    $(error Error: PREFIX must be set for avail/unavail to work)
#endif
	@$(MAKE) -C src        --no-print-directory $@

bin:
	@$(MAKE) -C src         --no-print-directory $@
	@$(MAKE) checkprefix    --no-print-directory

# the libraries are compiled by the tools, so lib waits for bin (make -j8 bin lib in a fresh tree)
lib: bin
	@$(MAKE) -C libsrc     --no-print-directory $@

%65:
	@$(MAKE) -C src        --no-print-directory $@

%:
	@$(MAKE) -C libsrc     --no-print-directory $@

checkprefix:
ifndef PREFIX
ifndef DESTDIR
	$(warning Warning: PREFIX and DESTDIR are empty - make install will not work)
endif
endif

# ca65, ld65 and cc65 as OODOS programs, oodos/CA65.816, LD65.816 and CC65.816 (src/oodos-tools.sh; doc/oodos.md)
oodos-tools: lib
	@sh src/oodos-tools.sh

# the system card's library, oodos/Library: the headers, oodos.lib and the link configs those tools find by default
# in SYSTEM:/System/Library, for oodos's card rule (src/oodos-library.sh; doc/oodos.md)
oodos-library: lib
	@sh src/oodos-library.sh

# check the code style
checkstyle:
	@$(MAKE) -C ci/style --no-print-directory $@

# check bsearch tables
sorted:
	@$(MAKE) -C ci/style --no-print-directory $@

# the assembler's and linker's tests (test/asm); oocc's own suites are ci/check.sh's
test:
	@$(MAKE) -C test/asm             --no-print-directory

# GNU "check" target, which runs all tests
check:
	@$(MAKE) -C ci/style checkstyle --no-print-directory
	@$(MAKE) -C ci/style sorted     --no-print-directory
	@$(MAKE) test
