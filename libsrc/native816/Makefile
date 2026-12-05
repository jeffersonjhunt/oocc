# oocc: the native 65816 C library, lib/native816.lib (plans/c1e-libc.md, part 3), compiled by oocc itself
# (cc65 --native816). Built by "make -C libsrc native816"; not part of "make all", so the 6502 targets build as
# they did.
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
#
# native.cfg, ld65's configuration for run816, is installed beside the library as lib/native816.cfg.

ifneq ($(shell echo),)
  CMD_EXE = 1
endif

TOP     := ../..
BIN     := $(TOP)/bin
WRK     := $(TOP)/libwrk/native816
LIB     := $(TOP)/lib/native816.lib
CFG     := $(TOP)/lib/native816.cfg

CC65    := $(BIN)/cc65
CA65    := $(BIN)/ca65
AR65    := $(BIN)/ar65

# The library's code goes in LIBCODE, which native.cfg places in a bank of its own
CFLAGS  := --native816 --code-name LIBCODE -I $(TOP)/include/native816 -I $(TOP)/include -I sys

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

C_SRCS :=                                                                                                     \
    $(filter-out $(PDCLIB_OUT),$(wildcard pdclib/functions/*/*.c))                                            \
    $(wildcard pdclib/platform/oocc/functions/*/*.c)                                                          \
    $(wildcard sys/*.c)                                                                                       \
    $(wildcard stdlib/*.c)                                                                                    \
    $(wildcard cc65/*.c)                                                                                      \
    $(wildcard time/*.c)                                                                                      \
    $(wildcard conio/*.c)

S_SRCS := crt0.s rt816.s setjmp.s sys/host.s

# One object per source, named by its file (ar65 keeps modules by name, so no two sources share one)
C_OBJS := $(addprefix $(WRK)/,$(notdir $(C_SRCS:.c=.o)))
S_OBJS := $(addprefix $(WRK)/,$(notdir $(S_SRCS:.s=.o)))

vpath %.c $(sort $(dir $(C_SRCS)))
vpath %.s . sys

.PHONY: all clean pdclib-srcs
.SUFFIXES:

all: $(LIB) $(CFG)

$(LIB): $(C_OBJS) $(S_OBJS) | $(TOP)/lib
	$(RM) $@
	$(AR65) a $@ $^

$(CFG): native.cfg | $(TOP)/lib
	cp native.cfg $@

$(WRK)/%.o: %.c $(CC65) | $(WRK)
	$(CC65) $(CFLAGS) $(if $(filter pdclib/%,$<),$(PDCLIB_FLAGS)) -o $(WRK)/$*.s $<
	$(CA65) -o $@ $(WRK)/$*.s

$(WRK)/%.o: %.s | $(WRK)
	$(CA65) -o $@ $<

# A header change rebuilds everything: the headers are few and the library is small
$(C_OBJS) $(S_OBJS): Makefile
$(C_OBJS): $(wildcard $(TOP)/include/native816/*.h $(TOP)/include/native816/*/*.h sys/*.h time/*.h)

$(WRK) $(TOP)/lib:
	mkdir -p $@

clean:
	$(RM) -r $(WRK) $(LIB) $(CFG)

# The PDCLib sources built, one a line, for test/oocc/pdclib.sh
pdclib-srcs:
	@for f in $(filter pdclib/%,$(C_SRCS)); do echo $$f; done
