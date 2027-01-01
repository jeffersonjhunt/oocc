# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# oocc: the native 65816 C library, lib/oocc-medium.lib (plans/c1e-libc.md, part 3; oocc.lib until 1.5), compiled
# by oocc itself (cc65 -O). Built by "make lib" (the top-level Makefile's, or here).
#
# What it holds:
#   ooclib/                 OOCLib, the C library, from PDCLib (CC0): see ooclib/README.md
#   ooclib/platform/oocc/   OOCLib's platform glue, over the system layer
#   sys/                    the system layer: the one place the library meets the machine (run816's mailbox)
#   stdlib/heap.c           malloc() and its family
#   cc65/                   cc65's library beyond C: strdup(), rand()'s sequence, htons() ... (answer 6)
#   time/                   cc65's time functions in C (zlib, altered versions, marked)
#   conio/                  conio stubs for programs that clear the screen or wait for a key
#   objc/                   2.0's groundwork (oocc#117, #118, #183): the Objective-C messenger, its cache, its lookup,
#                           the tables of classes and categories, +load, the records' layout symbol, and the object
#                           API (oocc#184); oocc#188: NSObject and NSAutoreleasePool, Objective-C (.m), built
#                           with the rest
#   crt0.s, rt816.s         the startup code and the runtime helpers the code generator calls (rt816ll.s: the
#                           64-bit ones, oocc#123)
#   setjmp.s                setjmp() and longjmp()
#   string/                 C3(a): memcpy(), memmove(), memset() and memcmp() in assembly, PDCLib's C out; 1.8:
#                           memchr(), strchr(), strrchr() and strcpy() too (oocc#90)
#   far/                    1.5: <far.h>'s _fmemchr() to _fstrstr(), LARGE's routines for MEDIUM; far/large/, LARGE's
#   oo2/                    C2: the OO-2's startup and system layer, for images its ROM monitor calls
#   oodos/                  C6(a): OODOS 2.x's startup, system layer, heap and fopen modes, for cl65 -t oodos
#   muldiv/                 oocc#293: -muldiv's start-up check (mdstart.s, in lib/muldiv.lib) and its failure's
#                           message (mdfail.c, in each target's library)
#
# lib/muldiv.lib (oocc#293) is -muldiv's, for every target and model: rt816.s and rt816ll.s on the NorthBridge's
# multiply and divide unit, and the start-up check (below).
#
# ../cfg/run816.cfg, ld65's configuration for run816, is copied beside the library as lib/run816.cfg; the OO-2's
# configs are in ../cfg too. ld65 finds them by name in cfg/ (beside its bin/, or installed in share/oocc/cfg).
#
# lib/oo2-medium.lib and lib/oo2.cfg (plans/c2-oo2.md, answer 5; oo2.lib until 1.5) are the same library for the
# OO-2 under its ROM's monitor: every object but crt0 and the system layer (sys/sys.c, sys/host.s) is
# oocc-medium.lib's, and oo2/'s take their place.
#
# lib/oodos.lib and lib/oodos.cfg (C6(a), plans/c6-oodos-programs.md) are the large model's library for OODOS 2.x
# programs: every object of oocc-large.lib's but crt0, the system layer, the heap and OOCLib's fopen modes
# (_OOCLIB_filemode), and oodos/'s in their place. oodos.cfg's source is ../cfg/oodos.cfg, where ld65 -t oodos
# finds it; lib/oodos-bank.cfg, ../cfg/oodos-bank.cfg's copy, is the same with every segment bank-aligned
# (cl65 -t oodos --bank-align, plans/o816-bank-relocs.md).
#
# lib/oocc-free-large.lib and lib/oocc-free-medium.lib (plans/oodos-kernel-asks.md, ask 1; MEDIUM's from 1.5) are
# each model's freestanding library, for an image with no crt0 (OODOS's OOFS.BIN, LARGE): string.h's freestanding
# functions, the runtime helpers and free/model.s (MEDIUM's, free/model-medium.s), which exports the model's marker;
# the model's own objects (oocc-large.lib's, oocc-medium.lib's) but the marker's. No crt0, system layer or heap, and
# no config: the image brings its own (doc/oodos.md; spec/abi-65816.md 9.7).
#
# C4(c): each is built for both models (spec/abi-65816.md section 9): MEDIUM's as above, and LARGE's,
# lib/oocc-large.lib with run816-large.cfg and lib/oo2-large.lib with oo2-large.cfg. The C sources are compiled
# once per model (cc65 --model large for LARGE), each model in its own work folder (MEDIUM's libwrk/oocc); each
# assembly source is assembled once per model too, LARGE's with __OOCC_LARGE__ defined (ca65 -D), which selects
# its code and the marker it imports (9.1). rt816.s and oo2/bios.s are model-free: one object each, in both
# models' libraries.

ifneq ($(shell echo),)
  CMD_EXE = 1
endif

TOP     := ..
BIN     := $(TOP)/bin
WRK     := $(TOP)/libwrk/oocc
LIB     := $(TOP)/lib/oocc-medium.lib
CFG     := $(TOP)/lib/run816.cfg
WRK2    := $(TOP)/libwrk/oo2
LIB2    := $(TOP)/lib/oo2-medium.lib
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
CFGDB   := $(TOP)/lib/oodos-bank.cfg
LIB2L   := $(TOP)/lib/oo2-large.lib
CFG2L   := $(TOP)/lib/oo2-large.cfg
# -muldiv's (oocc#293): model-free, one for every target and model
WRKMD   := $(TOP)/libwrk/muldiv
LIBMD   := $(TOP)/lib/muldiv.lib
# The freestanding ones (plans/oodos-kernel-asks.md), LARGE's and MEDIUM's
WRKF    := $(TOP)/libwrk/oocc-free-large
LIBF    := $(TOP)/lib/oocc-free-large.lib
WRKFM   := $(TOP)/libwrk/oocc-free-medium
LIBFM   := $(TOP)/lib/oocc-free-medium.lib

CC65    := $(BIN)/cc65
# ca65 names each file it reads in the object. Found in its own asminc/ (.macpack longbranch, in all cc65's output),
# longbranch.mac would be named by the tree's full path, so the libraries' bytes, and the work of a linker that
# reads them, would depend on the folder the tree is in (oocc#166). Given here by a path relative to libsrc/, it is
# the same file, named the same in any folder.
CA65    := $(BIN)/ca65 -I $(TOP)/asminc
AR65    := $(BIN)/ar65

# The library's code goes in LIBCODE, which run816.cfg places in a bank of its own; optimised (C3(c))
CFLAGS  := -O --code-name LIBCODE -I $(TOP)/include -I sys

# OOCLib is C99; cc65's own sources (time/) want cc65's mode, which declares _tz
OOCLIB_FLAGS := --standard c99

# OOCLib's functions are all built but for these, which the library has in assembly (string/, C3(a)); their
# files stay for their test drivers (test/oocc/ooclib.sh). What PDCLib had that oocc doesn't build (floating point,
# dlmalloc, its time functions and tzcode, rand()) went in the clean fork's unit 6 (plans/clean-fork.md), with its
# long long and 8-byte-struct functions, written again since: long long's and imaxdiv by oocc#216, ldiv by oocc#210.
# See ooclib/README.md
OOCLIB_OUT :=
OOCLIB_OUT += ooclib/functions/string/memcpy.c
OOCLIB_OUT += ooclib/functions/string/memmove.c
OOCLIB_OUT += ooclib/functions/string/memset.c
OOCLIB_OUT += ooclib/functions/string/memcmp.c
OOCLIB_OUT += ooclib/functions/string/memchr.c
OOCLIB_OUT += ooclib/functions/string/strchr.c
OOCLIB_OUT += ooclib/functions/string/strrchr.c
OOCLIB_OUT += ooclib/functions/string/strcpy.c

C_SRCS :=                                                                                                     \
    $(filter-out $(OOCLIB_OUT),$(wildcard ooclib/functions/*/*.c))                                            \
    $(wildcard ooclib/platform/oocc/functions/*/*.c)                                                          \
    $(wildcard sys/*.c)                                                                                       \
    $(wildcard stdlib/*.c)                                                                                    \
    $(wildcard cc65/*.c)                                                                                      \
    $(wildcard time/*.c)                                                                                      \
    $(wildcard conio/*.c)                                                                                     \
    $(wildcard objc/*.c)                                                                                      \
    $(wildcard muldiv/*.c)

# Objective-C's (oocc#188): the Foundation's classes, NSObject and NSAutoreleasePool, a module each
M_SRCS := $(wildcard objc/*.m)

# Assembled once per model, but for the model-free rt816.s and rt816ll.s (MODEL_FREE), assembled once, into
# MEDIUM's folder. rt816ll.s is the 64-bit helpers (oocc#123), a module of their own, linked only by a program
# that calls them
S_SRCS := crt0.s rt816.s rt816ll.s setjmp.s sys/host.s string/memcpy.s string/memmove.s string/memset.s string/memcmp.s \
          string/memchr.s string/strchr.s string/strrchr.s string/strcpy.s objc/msgsend.s objc/cache.s objc/seltab.s \
          objc/cattab.s objc/classtab.s objc/abi.s stdlib/printll.s stdlib/scanll.s
MODEL_FREE := rt816.s rt816ll.s

# One object per source, named by its file (ar65 keeps modules by name, so no two sources share one)
C_NAMES := $(notdir $(C_SRCS:.c=.o)) $(notdir $(M_SRCS:.m=.o))
S_NAMES := $(notdir $(S_SRCS:.s=.o))
RT_OBJ  := $(WRK)/rt816.o
RTLL_OBJ := $(WRK)/rt816ll.o
BIOS_OBJ := $(WRK2)/bios.o

vpath %.c $(sort $(dir $(C_SRCS)))
vpath %.s . sys string objc stdlib
vpath %.m objc

.PHONY: all lib mostlyclean clean install zip ooclib-srcs
.SUFFIXES:

lib: all

all: $(LIB) $(CFG) $(LIB2) $(CFG2) $(LIBL) $(CFGL) $(LIB2L) $(CFG2L) $(LIBD) $(CFGD) $(CFGDB) $(LIBF) $(LIBFM) $(LIBMD)

# The model-free objects
$(RT_OBJ): rt816.s Makefile | $(WRK)
	$(CA65) -o $@ $<

$(RTLL_OBJ): rt816ll.s Makefile | $(WRK)
	$(CA65) -o $@ $<

$(BIOS_OBJ): oo2/bios.s Makefile | $(WRK2)
	$(CA65) -o $@ $<

# -muldiv's library (oocc#293), model-free: rt816.s and rt816ll.s assembled with OOCC_MULDIV, the same helpers on the
# NorthBridge's multiply and divide unit, and the start-up check's constructor (muldiv/mdstart.s). cl65 -muldiv links
# it before the target's library, so a helper's call meets these and the target's rt816 and rt816ll are never linked:
# each unit module exports what its plain one does, and one module of it, forced by the compiler's import of
# __oocc_muldiv, forces in the others. The check's failure, _oocc_muldiv_fail, is each target library's own
# (muldiv/mdfail.c, built with the rest of the C; the freestanding ones', free/mdfail.s).
MD_OBJS := $(addprefix $(WRKMD)/,rt816.o rt816ll.o mdstart.o)

$(WRKMD)/rt816.o: rt816.s muldiv/md.inc Makefile | $(WRKMD)
	$(CA65) -D OOCC_MULDIV=1 -o $@ $<

$(WRKMD)/rt816ll.o: rt816ll.s muldiv/md.inc Makefile | $(WRKMD)
	$(CA65) -D OOCC_MULDIV=1 -o $@ $<

$(WRKMD)/mdstart.o: muldiv/mdstart.s Makefile | $(WRKMD)
	$(CA65) -o $@ $<

$(LIBMD): $(MD_OBJS) | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $^

$(WRKMD):
	mkdir -p $@

# MODEL_RULES W, W2, LIB, CFG, LIB2, CFG2, CFGSRC, CFG2SRC, CC65FLAGS, CA65FLAGS: one model's two libraries, their
# objects in W (run816's and the shared ones) and W2 (the OO-2's), and their link configurations
define MODEL_RULES
$(1)_C_OBJS := $(addprefix $(1)/,$(C_NAMES))
$(1)_S_OBJS := $(foreach o,$(S_NAMES),$(if $(filter $(o),$(MODEL_FREE:.s=.o)),$(WRK)/$(o),$(1)/$(o)))

# The OO-2's: the shared objects (all but the run816 startup and system layer), and oo2/'s
$(1)_SHARED := $$(filter-out $(1)/crt0.o $(1)/host.o $(1)/sys.o $(1)/sysl.o,$$($(1)_C_OBJS) $$($(1)_S_OBJS))

$(5): $$($(1)_SHARED) $(2)/crt0.o $(BIOS_OBJ) $(2)/sys.o $(2)/sysl.o | $(TOP)/lib
	$$(RM) $$@
	$$(AR65) a $$@ $$^

$(6): $(8) | $(TOP)/lib
	cp $(8) $$@

$(2)/sys.o: oo2/sys.c sys/oocc_sys.h $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h) \
               $(CC65) Makefile | $(2)
	$$(CC65) $$(CFLAGS) $(9) -o $(2)/sys.s $$<
	$$(CA65) -o $$@ $(2)/sys.s

$(2)/sysl.o: oo2/sysl.c sys/oocc_sys.h $(CC65) Makefile | $(2)
	$$(CC65) $$(CFLAGS) $(9) -o $(2)/sysl.s $$<
	$$(CA65) -o $$@ $(2)/sysl.s

$(2)/crt0.o: oo2/crt0.s Makefile | $(2)
	$$(CA65) $(10) -o $$@ $$<

$(3): $$($(1)_C_OBJS) $$($(1)_S_OBJS) | $(TOP)/lib
	$$(RM) $$@
	$$(AR65) a $$@ $$^

$(4): $(7) | $(TOP)/lib
	cp $(7) $$@

$(1)/%.o: %.c $(CC65) | $(1)
	$$(CC65) $$(CFLAGS) $(9) $$(if $$(filter ooclib/%,$$<),$$(OOCLIB_FLAGS)) -o $(1)/$$*.s $$<
	$$(CA65) -o $$@ $(1)/$$*.s

$(1)/%.o: %.s | $(1)
	$$(CA65) $(10) -o $$@ $$<

$(1)/%.o: %.m $(CC65) | $(1)
	$$(CC65) $$(CFLAGS) $(9) -o $(1)/$$*.s $$<
	$$(CA65) -o $$@ $(1)/$$*.s

# string/'s, by a static pattern rule: the .c rule above would find OOCLib's sources of the same names by vpath;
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
$(eval $(call MODEL_RULES,$(WRKL),$(WRK2L),$(LIBL),$(CFGL),$(LIB2L),$(CFG2L),$(TOP)/cfg/run816-large.cfg,$(TOP)/cfg/oo2-large.cfg,--model large,-D __OOCC_LARGE__=1))

# <far.h>'s functions (1.5, spec/abi-65816.md 9.10), in every library of each model. MEDIUM's (FAR_M, in MEDIUM's
# folder) are LARGE's routines under their far names: far/_f*.c OOCLib's, compiled with --model large, and
# far/_f*.s string/'s, assembled as LARGE's (they say so themselves). None imports LARGE's marker: the compiler's
# import of it is taken out, as the routines keep the freestanding library's guarantee (9.7) and run in any model.
# LARGE's (FAR_L) are far/large/'s, each its plain function under a second name.
FAR_MC := $(addprefix $(WRK)/,$(notdir $(patsubst %.c,%.o,$(wildcard far/_f*.c))))
FAR_MS := $(addprefix $(WRK)/,$(notdir $(patsubst %.s,%.o,$(wildcard far/_f*.s))))
FAR_M  := $(FAR_MC) $(FAR_MS)
FAR_L  := $(addprefix $(WRKL)/,$(notdir $(patsubst %.s,%.o,$(wildcard far/large/_f*.s))))

$(FAR_MC): $(WRK)/%.o: far/%.c $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h) $(CC65) Makefile | $(WRK)
	$(CC65) $(CFLAGS) $(OOCLIB_FLAGS) --model large -o $(WRK)/$*.tmp $<
	grep -q '^	\.forceimport	__oocc_model_large$$' $(WRK)/$*.tmp
	sed '/^	\.forceimport	__oocc_model_large$$/d' $(WRK)/$*.tmp >$(WRK)/$*.s
	$(RM) $(WRK)/$*.tmp
	$(CA65) -o $@ $(WRK)/$*.s

$(FAR_MS): $(WRK)/%.o: far/%.s $(wildcard string/*.s) string/farmove.inc Makefile | $(WRK)
	$(CA65) -o $@ $<

$(FAR_L): $(WRKL)/%.o: far/large/%.s Makefile | $(WRKL)
	$(CA65) -o $@ $<

$(LIB) $(LIB2): $(FAR_M)
$(LIBL) $(LIB2L) $(LIBD): $(FAR_L)

# OODOS 2.x's (C6(a)): the large model's shared objects but its heap and OOCLib's fopen modes, and oodos/'s. argv is
# mainargs.o and args.o, linked only for a main() that takes parameters (plans/lean-start.md). The POSIX functions
# (getcwd ... spawn) are a module each, so a program with its own of any (D-Flat's getcwd and chdir) still links.
# getenv is oodos/'s, in place of OOCLib's, which finds nothing; setenv and unsetenv a module of their own (oocc#158).
# The POSIX file calls (open ... rmdir; oocc#174) are a module each too, on stdio's descriptors; close and unlink are
# oodos/'s, in place of cc65/'s. sysl.o is fread's and fwrite's large requests' system calls (oocc#177), linked only
# with them
#
# oocc#254, threads: errno.o is each thread's errno, in place of OOCLib's; thlock.o, mtx.o, mtxinit.o and thrd.o are
# <threads.h>, and timespec.o C11's timespec_get. OODOS_LOCKED are OOCLib's sources with lock points (_OOCLIB_LOCK):
# built again for oodos.lib with __OODOS__, where <threads.h> is, their LARGE objects (built without, lock points
# empty) left out of it. FILE's layout is the same in both (its mtx_t is in every target's).
OODOS_OBJS := $(addprefix $(WRKD)/,crt0.o thhook.o mainargs.o args.o oscall.o sys.o heap.o clock.o filemode.o oserr.o \
                fattime.o getcwd.o chdir.o getpid.o isatty.o stat.o access.o utime.o realpath.o spawn.o ooap.o \
                ooapjob.o ooapop.o sixel.o sixquant.o getenv.o setenv.o open.o read.o write.o lseek.o close.o unlink.o \
                mkdir.o rmdir.o sysl.o errno.o thlock.o mtx.o mtxinit.o thrd.o timespec.o)
OODOS_LOCKED := ooclib/functions/_OOCLIB/_OOCLIB_init_file_t.c \
                $(addprefix ooclib/functions/stdio/,clearerr.c fclose.c fflush.c fgetc.c fgetpos.c fgets.c fopen.c \
                fputc.c fputs.c fread.c freopen.c fseek.c fsetpos.c ftell.c fwrite.c getc.c perror.c puts.c remove.c \
                rename.c setvbuf.c ungetc.c vfprintf.c vfscanf.c) \
                $(addprefix ooclib/functions/stdlib/,atexit.c at_quick_exit.c exit.c quick_exit.c) \
                ooclib/platform/oocc/functions/_OOCLIB/_OOCLIB_stdinit.c
OODOS_LOCKED_OBJS := $(addprefix $(WRKD)/,$(notdir $(OODOS_LOCKED:.c=.o)))
OODOS_SHARED := $(filter-out $(WRKL)/heap.o $(WRKL)/_OOCLIB_filemode.o $(WRKL)/getenv.o $(WRKL)/close.o \
                $(WRKL)/unlink.o $(WRKL)/errno.o $(addprefix $(WRKL)/,$(notdir $(OODOS_LOCKED:.c=.o))), \
                $($(WRKL)_SHARED))

$(LIBD): $(OODOS_SHARED) $(OODOS_OBJS) $(OODOS_LOCKED_OBJS) | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $^

$(CFGD): $(TOP)/cfg/oodos.cfg | $(TOP)/lib
	cp $< $@

$(CFGDB): $(TOP)/cfg/oodos-bank.cfg | $(TOP)/lib
	cp $< $@

$(WRKD)/%.o: oodos/%.c sys/oocc_sys.h oodos/oodos_lib.h $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h) \
               $(CC65) Makefile | $(WRKD)
	$(CC65) $(CFLAGS) -t oodos -D __OOCC_LARGE__=1 -o $(WRKD)/$*.s $<
	$(CA65) -o $@ $(WRKD)/$*.s

# OODOS_LOCKED's, one rule each (their names are OOCLib's, not oodos/'s)
define OODOS_LOCKED_RULE
$(WRKD)/$(notdir $(1:.c=.o)): $(1) $(wildcard $(TOP)/include/*.h $(TOP)/include/*/*.h) $(CC65) Makefile | $(WRKD)
	$$(CC65) $$(CFLAGS) $$(OOCLIB_FLAGS) -t oodos -o $(WRKD)/$(notdir $(1:.c=.s)) $$<
	$$(CA65) -o $$@ $(WRKD)/$(notdir $(1:.c=.s))
endef
$(foreach f,$(OODOS_LOCKED),$(eval $(call OODOS_LOCKED_RULE,$(f))))

# (ooapop.s includes include/ooap/ooap.inc, ooap's vendored header: oocc issue 140)
$(WRKD)/%.o: oodos/%.s $(TOP)/include/ooap/ooap.inc Makefile | $(WRKD)
	$(CA65) -D __OOCC_LARGE__=1 -I $(TOP)/include -o $@ $<

$(WRKD):
	mkdir -p $@

# The freestanding libraries, one per model: string.h's functions that need nothing outside the set (strtok,
# strerror, the _s functions but strnlen_s, which has no runtime-constraints, and cc65's extras reach the constraint
# handler, OOCLib's locale and stdio, or malloc: doc/oodos.md), memcpy, memmove and memset (LARGE's with their stack
# stub, string/farmove.inc), the runtime helpers, the marker (free/model.s, LARGE's; free/model-medium.s,
# MEDIUM's), and the long long imports' stand-ins (free/llhooks.s). test/oocc/free/link.sh checks that every import is met within each.
#
# FREE_FAR (1.5's unit 5, oocc#18): the functions of <far.h> (_fmemcpy and the rest), which need nothing outside the
# set, by name as FREE_STRING's. In MEDIUM's freestanding library they are LARGE's routines (FAR_M, below); in LARGE's
# each is its plain function under a second name, and brings it.
FREE_STRING := memchr memcmp memcpy memmove memset strcat strchr strcmp strcoll strcpy strcspn strlen strncat \
               strncmp strncpy strnlen_s strpbrk strrchr strspn strstr strxfrm
FREE_FAR := $(notdir $(basename $(wildcard far/large/_f*.s)))
FREE_OBJS := $(addprefix $(WRKL)/,$(addsuffix .o,$(FREE_STRING) $(FREE_FAR))) $(RT_OBJ) $(RTLL_OBJ) $(WRKF)/model.o \
             $(WRKF)/llhooks.o $(WRKF)/mdfail.o
FREE_OBJS_M := $(addprefix $(WRK)/,$(addsuffix .o,$(FREE_STRING) $(FREE_FAR))) $(RT_OBJ) $(RTLL_OBJ) $(WRKFM)/model.o \
               $(WRKF)/llhooks.o $(WRKF)/mdfail.o

$(LIBF): $(FREE_OBJS) Makefile | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $(filter %.o,$^)

$(LIBFM): $(FREE_OBJS_M) Makefile | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $(filter %.o,$^)

$(WRKF)/model.o: free/model.s Makefile | $(WRKF)
	$(CA65) -o $@ $<

$(WRKFM)/model.o: free/model-medium.s Makefile | $(WRKFM)
	$(CA65) -o $@ $<

# The long long imports' stand-ins (oocc#216), model-free: one object for both
$(WRKF)/llhooks.o: free/llhooks.s Makefile | $(WRKF)
	$(CA65) -o $@ $<

# -muldiv's check's failure in a freestanding image (oocc#293), model-free
$(WRKF)/mdfail.o: free/mdfail.s Makefile | $(WRKF)
	$(CA65) -o $@ $<

$(WRKF) $(WRKFM):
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

# The OOCLib sources built, one a line, for test/oocc/ooclib.sh
ooclib-srcs:
	@for f in $(filter ooclib/%,$(C_SRCS)); do echo $$f; done
