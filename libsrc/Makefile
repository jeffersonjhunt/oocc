# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: the native 65816 C library, lib/oocc.lib (plans/c1e-libc.md, part 3), compiled by oocc itself
# (cc65 -O). Built by "make lib" (the top-level Makefile's, or here).
#
# What it holds:
#   pdclib/                 PDCLib (public domain, CC0), altered for oocc: see pdclib/README-oocc.md
#   pdclib/platform/oocc/   PDCLib's platform glue, over the system layer
#   sys/                    the system layer: the one place the library meets the machine (run816's mailbox)
#   stdlib/heap.c           malloc() and its family
#   cc65/                   cc65's library beyond C: strdup(), rand()'s sequence, htons() ... (answer 6)
#   time/                   cc65's time functions in C (zlib, altered versions, marked)
#   conio/                  conio stubs for programs that clear the screen or wait for a key
#   crt0.s, rt816.s         the startup code and the runtime helpers the code generator calls
#   setjmp.s                setjmp() and longjmp()
#   string/                 C3(a): memcpy(), memmove(), memset() and memcmp() in assembly, PDCLib's C out
#   oo2/                    C2: the OO-2's startup and system layer, for images its ROM monitor calls
#   oodos/                  C6(a): OODOS 2.x's startup, system layer, heap and fopen modes, for cl65 -t oodos
#
# ../cfg/run816.cfg, ld65's configuration for run816, is copied beside the library as lib/run816.cfg; the OO-2's
# configs are in ../cfg too. ld65 finds them by name in cfg/ (beside its bin/, or installed in share/oocc/cfg).
#
# lib/oo2.lib and lib/oo2.cfg (plans/c2-oo2.md, answer 5) are the same library for the OO-2 under its ROM's
# monitor: every object but crt0 and the system layer (sys/sys.c, sys/host.s) is oocc.lib's, and oo2/'s
# take their place.
#
# lib/oodos.lib and lib/oodos.cfg (C6(a), plans/c6-oodos-programs.md) are the large model's library for OODOS 2.x
# programs: every object of oocc-large.lib's but crt0, the system layer, the heap and PDCLib's fopen modes
# (_PDCLIB_filemode), and oodos/'s in their place. oodos.cfg's source is ../cfg/oodos.cfg, where ld65 -t oodos
# finds it.
#
# lib/oocc-free-large.lib (plans/oodos-kernel-asks.md, ask 1) is the large model's freestanding library, for an
# image with no crt0 (OODOS's OOFS.BIN): string.h's freestanding functions, the runtime helpers and free/model.s,
# which exports the model's mark; oocc-large.lib's own objects but the mark's. No crt0, system layer or heap,
# and no config: the image brings its own (doc/oodos.md; spec/abi-65816.md 9.7).
#
# C4(c): each is built for both data models (spec/abi-65816.md section 9): the small model's as above, and the
# large model's, lib/oocc-large.lib with run816-large.cfg and lib/oo2-large.lib with oo2-large.cfg. The C
# sources are compiled once per model (cc65 --data-model large for the large one), each model in its own work
# folder; each assembly source is assembled once per model too, the large one with __OOCC_LARGE__ defined
# (ca65 -D), which selects its code and the model it imports (9.1). rt816.s and oo2/bios.s are model-free: one
# object each, in both models' libraries.

ifneq ($(shell echo),)
  CMD_EXE = 1
endif

TOP     := ..
BIN     := $(TOP)/bin
WRK     := $(TOP)/libwrk/oocc
LIB     := $(TOP)/lib/oocc.lib
CFG     := $(TOP)/lib/run816.cfg
WRK2    := $(TOP)/libwrk/oo2
LIB2    := $(TOP)/lib/oo2.lib
CFG2    := $(TOP)/lib/oo2.cfg
# The large model's (C4(c))
WRKL    := $(TOP)/libwrk/oocc-large
LIBL    := $(TOP)/lib/oocc-large.lib
CFGL    := $(TOP)/lib/run816-large.cfg
WRK2L   := $(TOP)/libwrk/oo2-large
# OODOS 2.x's (C6(a))
WRKD    := $(TOP)/libwrk/oodos
LIBD    := $(TOP)/lib/oodos.lib
CFGD    := $(TOP)/lib/oodos.cfg
LIB2L   := $(TOP)/lib/oo2-large.lib
CFG2L   := $(TOP)/lib/oo2-large.cfg
# The freestanding large model's (plans/oodos-kernel-asks.md)
WRKF    := $(TOP)/libwrk/oocc-free-large
LIBF    := $(TOP)/lib/oocc-free-large.lib

CC65    := $(BIN)/cc65
CA65    := $(BIN)/ca65
AR65    := $(BIN)/ar65

# The library's code goes in LIBCODE, which run816.cfg places in a bank of its own; optimised (C3(c))
CFLAGS  := -O --code-name LIBCODE -I $(TOP)/include -I sys

# PDCLib is C99; cc65's own sources (time/) want cc65's mode, which declares _tz
PDCLIB_FLAGS := --standard c99

# PDCLib's functions are all built but for these, each with its reason:
PDCLIB_OUT :=
PDCLIB_OUT += $(wildcard pdclib/functions/math/*.c)                      # floating point: stage CF (BRIEF.md)
PDCLIB_OUT += $(wildcard pdclib/functions/_dlmalloc/*.c)                 # 32-bit and 64-bit only: stdlib/heap.c instead
PDCLIB_OUT += $(wildcard pdclib/functions/time/*.c)                      # cc65's time functions instead (time/)
PDCLIB_OUT += $(wildcard pdclib/functions/_tzcode/*.c)                   # the same
PDCLIB_OUT += pdclib/functions/_PDCLIB/_PDCLIB_is_leap.c                 # the same
PDCLIB_OUT += $(wildcard pdclib/functions/_PDCLIB/_PDCLIB_bigint*.c)     # floating point (printf's %f and its kin)
PDCLIB_OUT += $(wildcard pdclib/functions/_PDCLIB/_PDCLIB_fp_*.c)        # the same
PDCLIB_OUT += $(wildcard pdclib/functions/_PDCLIB/_PDCLIB_print_fp*.c)   # the same
PDCLIB_OUT += $(wildcard pdclib/functions/_PDCLIB/_PDCLIB_naive_*.c)     # the same (strtod's)
PDCLIB_OUT += pdclib/functions/stdlib/strtod.c                           # floating point
PDCLIB_OUT += pdclib/functions/stdlib/strtof.c                           # the same
PDCLIB_OUT += pdclib/functions/stdlib/strtold.c                          # the same
PDCLIB_OUT += pdclib/functions/stdlib/atoll.c                            # long long (cc65 has none)
PDCLIB_OUT += pdclib/functions/stdlib/llabs.c                            # the same
PDCLIB_OUT += pdclib/functions/stdlib/lldiv.c                            # the same
PDCLIB_OUT += pdclib/functions/stdlib/strtoll.c                          # the same
PDCLIB_OUT += pdclib/functions/stdlib/strtoull.c                         # the same
PDCLIB_OUT += pdclib/functions/stdlib/ldiv.c                             # an 8-byte struct by value (cc65 has 4 at most)
PDCLIB_OUT += pdclib/functions/inttypes/imaxdiv.c                        # the same
PDCLIB_OUT += pdclib/functions/stdlib/rand.c                             # cc65's sequence instead (cc65/rand.c)
PDCLIB_OUT += pdclib/functions/stdlib/srand.c                            # the same
PDCLIB_OUT += pdclib/functions/_PDCLIB/_PDCLIB_seed.c                    # the same
PDCLIB_OUT += pdclib/functions/string/memcpy.c                           # in assembly (string/, C3(a))
PDCLIB_OUT += pdclib/functions/string/memmove.c                          # the same
PDCLIB_OUT += pdclib/functions/string/memset.c                           # the same
PDCLIB_OUT += pdclib/functions/string/memcmp.c                           # the same

C_SRCS :=                                                                                                     \
    $(filter-out $(PDCLIB_OUT),$(wildcard pdclib/functions/*/*.c))                                            \
    $(wildcard pdclib/platform/oocc/functions/*/*.c)                                                          \
    $(wildcard sys/*.c)                                                                                       \
    $(wildcard stdlib/*.c)                                                                                    \
    $(wildcard cc65/*.c)                                                                                      \
    $(wildcard time/*.c)                                                                                      \
    $(wildcard conio/*.c)

# Assembled once per model, but for the model-free rt816.s (MODEL_FREE), assembled once, into the small model's folder
S_SRCS := crt0.s rt816.s setjmp.s sys/host.s string/memcpy.s string/memmove.s string/memset.s string/memcmp.s
MODEL_FREE := rt816.s

# One object per source, named by its file (ar65 keeps modules by name, so no two sources share one)
C_NAMES := $(notdir $(C_SRCS:.c=.o))
S_NAMES := $(notdir $(S_SRCS:.s=.o))
RT_OBJ  := $(WRK)/rt816.o
BIOS_OBJ := $(WRK2)/bios.o

vpath %.c $(sort $(dir $(C_SRCS)))
vpath %.s . sys string

.PHONY: all lib mostlyclean clean install zip pdclib-srcs
.SUFFIXES:

lib: all

all: $(LIB) $(CFG) $(LIB2) $(CFG2) $(LIBL) $(CFGL) $(LIB2L) $(CFG2L) $(LIBD) $(CFGD) $(LIBF)

# The model-free objects
$(RT_OBJ): rt816.s Makefile | $(WRK)
	$(CA65) -o $@ $<

$(BIOS_OBJ): oo2/bios.s Makefile | $(WRK2)
	$(CA65) -o $@ $<

# MODEL_RULES W, W2, LIB, CFG, LIB2, CFG2, CFGSRC, CFG2SRC, CC65FLAGS, CA65FLAGS: one model's two libraries, their
# objects in W (run816's and the shared ones) and W2 (the OO-2's), and their link configurations
define MODEL_RULES
$(1)_C_OBJS := $(addprefix $(1)/,$(C_NAMES))
$(1)_S_OBJS := $(foreach o,$(S_NAMES),$(if $(filter $(o),$(MODEL_FREE:.s=.o)),$(RT_OBJ),$(1)/$(o)))

# The OO-2's: the shared objects (all but the run816 startup and system layer), and oo2/'s
$(1)_SHARED := $$(filter-out $(1)/crt0.o $(1)/host.o $(1)/sys.o,$$($(1)_C_OBJS) $$($(1)_S_OBJS))

$(5): $$($(1)_SHARED) $(2)/crt0.o $(BIOS_OBJ) $(2)/sys.o | $(TOP)/lib
	$$(RM) $$@
	$$(AR65) a $$@ $$^

$(6): $(8) | $(TOP)/lib
	cp $(8) $$@

$(2)/sys.o: oo2/sys.c sys/oocc_sys.h $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h) \
               $(CC65) Makefile | $(2)
	$$(CC65) $$(CFLAGS) $(9) -o $(2)/sys.s $$<
	$$(CA65) -o $$@ $(2)/sys.s

$(2)/crt0.o: oo2/crt0.s Makefile | $(2)
	$$(CA65) $(10) -o $$@ $$<

$(3): $$($(1)_C_OBJS) $$($(1)_S_OBJS) | $(TOP)/lib
	$$(RM) $$@
	$$(AR65) a $$@ $$^

$(4): $(7) | $(TOP)/lib
	cp $(7) $$@

$(1)/%.o: %.c $(CC65) | $(1)
	$$(CC65) $$(CFLAGS) $(9) $$(if $$(filter pdclib/%,$$<),$$(PDCLIB_FLAGS)) -o $(1)/$$*.s $$<
	$$(CA65) -o $$@ $(1)/$$*.s

$(1)/%.o: %.s | $(1)
	$$(CA65) $(10) -o $$@ $$<

# string/'s, by a static pattern rule: the .c rule above would find PDCLib's sources of the same names by vpath;
# farmove.inc, which three of them include, rebuilds them all
$(1)_STRING_OBJS := $(addprefix $(1)/,$(notdir $(filter string/%,$(S_SRCS:.s=.o))))
$$($(1)_STRING_OBJS): $(1)/%.o: string/%.s string/farmove.inc | $(1)
	$$(CA65) $(10) -o $$@ $$<

# A header change rebuilds everything: the headers are few and the library is small
$$($(1)_C_OBJS) $$($(1)_S_OBJS): Makefile
$$($(1)_C_OBJS): $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h sys/*.h time/*.h)

$(1) $(2):
	mkdir -p $$@
endef

$(eval $(call MODEL_RULES,$(WRK),$(WRK2),$(LIB),$(CFG),$(LIB2),$(CFG2),$(TOP)/cfg/run816.cfg,$(TOP)/cfg/oo2.cfg,,))
$(eval $(call MODEL_RULES,$(WRKL),$(WRK2L),$(LIBL),$(CFGL),$(LIB2L),$(CFG2L),$(TOP)/cfg/run816-large.cfg,$(TOP)/cfg/oo2-large.cfg,--data-model large,-D __OOCC_LARGE__=1))

# OODOS 2.x's (C6(a)): the large model's shared objects but its heap and PDCLib's fopen modes, and oodos/'s. argv is
# mainargs.o and args.o, linked only for a main() that takes parameters (plans/lean-start.md)
OODOS_OBJS := $(addprefix $(WRKD)/,crt0.o mainargs.o args.o oscall.o sys.o heap.o clock.o filemode.o)
OODOS_SHARED := $(filter-out $(WRKL)/heap.o $(WRKL)/_PDCLIB_filemode.o,$($(WRKL)_SHARED))

$(LIBD): $(OODOS_SHARED) $(OODOS_OBJS) | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $^

$(CFGD): $(TOP)/cfg/oodos.cfg | $(TOP)/lib
	cp $< $@

$(WRKD)/%.o: oodos/%.c sys/oocc_sys.h $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h) \
               $(CC65) Makefile | $(WRKD)
	$(CC65) $(CFLAGS) --data-model large -D __OOCC_LARGE__=1 -D __OODOS__=1 -o $(WRKD)/$*.s $<
	$(CA65) -o $@ $(WRKD)/$*.s

$(WRKD)/%.o: oodos/%.s Makefile | $(WRKD)
	$(CA65) -D __OOCC_LARGE__=1 -o $@ $<

$(WRKD):
	mkdir -p $@

# The freestanding large model's: string.h's functions that need nothing outside the set (strtok, strerror, the _s
# functions but strnlen_s, which has no runtime-constraints, and cc65's extras reach the constraint handler,
# PDCLib's locale and stdio, or malloc: doc/oodos.md),
# memcpy, memmove and memset with their stack stub (string/farmove.inc), the runtime helpers, and the mark.
# test/oocc/free/link.sh checks that every import is met within it.
FREE_STRING := memchr memcmp memcpy memmove memset strcat strchr strcmp strcoll strcpy strcspn strlen strncat \
               strncmp strncpy strnlen_s strpbrk strrchr strspn strstr strxfrm
FREE_OBJS := $(addprefix $(WRKL)/,$(addsuffix .o,$(FREE_STRING))) $(RT_OBJ) $(WRKF)/model.o

$(LIBF): $(FREE_OBJS) Makefile | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $(filter %.o,$^)

$(WRKF)/model.o: free/model.s Makefile | $(WRKF)
	$(CA65) -o $@ $<

$(WRKF):
	mkdir -p $@

$(TOP)/lib:
	mkdir -p $@

mostlyclean:
	$(RM) -r $(TOP)/libwrk

clean:
	$(RM) -r $(TOP)/libwrk $(TOP)/lib

# install and zip (cc65's libsrc/Makefile's, zlib, altered for oocc): lib/, asminc/, cfg/, include/ and include/'s
# folders, each folder's files (a name with a dot) into $(datadir)
datadir = $(PREFIX)/share/oocc

OUTPUTDIRS := lib asminc cfg include \
              $(subst $(TOP)/,,$(filter-out $(wildcard $(TOP)/include/*.*),$(wildcard $(TOP)/include/*)))

INSTALL = install

define INSTALL_recipe

$(INSTALL) -d $(DESTDIR)$(datadir)/$(dir)
$(INSTALL) -m0644 $(TOP)/$(dir)/*.* $(DESTDIR)$(datadir)/$(dir)

endef # INSTALL_recipe

install:
	$(foreach dir,$(OUTPUTDIRS),$(INSTALL_recipe))

define ZIP_recipe

@cd $(TOP) && zip oocc $(dir)/*.*

endef # ZIP_recipe

zip:
	$(foreach dir,$(OUTPUTDIRS),$(ZIP_recipe))

# The PDCLib sources built, one a line, for test/oocc/pdclib.sh
pdclib-srcs:
	@for f in $(filter pdclib/%,$(C_SRCS)); do echo $$f; done
