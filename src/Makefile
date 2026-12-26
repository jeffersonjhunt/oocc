# Altered for oocc by Jefferson J Hunt @ OOE, 2026.
# ---- Display info during parsing phase ----
SILENT:=$(findstring s,$(word 1, $(MAKEFLAGS)))
ifneq ($(SILENT),s)
    $(info Using Makefile: $(realpath $(firstword $(MAKEFILE_LIST))) $(MAKECMDGOALS))
endif

ifneq ($(shell echo),)
  CMD_EXE = 1
endif

PROGS = ar65 \
        ca65 \
        cc65 \
        cl65 \
        ld65 \
        od65

.PHONY: all mostlyclean clean install zip avail unavail bin $(PROGS)

.SUFFIXES:

bindir  := $(PREFIX)/bin
datadir := $(PREFIX)/share/oocc

OOCC_ASMINC = $(datadir)/asminc
OOCC_INC    = $(datadir)/include
OOCC_LIB    = $(datadir)/lib
OOCC_OBJ    = $(datadir)/lib
OOCC_CFG    = $(datadir)/cfg

ifdef CMD_EXE
  NULLDEV = nul:
  DIRLIST = $(strip $(foreach dir,$1,$(wildcard $(dir))))
  MKDIR = mkdir $(subst /,\,$1)
  RMDIR = $(if $(DIRLIST),rmdir /s /q $(subst /,\,$(DIRLIST)))
else
  NULLDEV = /dev/null
  MKDIR = mkdir -p $1
  RMDIR = $(RM) -r $1
endif

ifeq ($(SILENT),s)
    QUIET = 1
    NULLOUT = >$(NULLDEV)
    NULLERR = 2>$(NULLDEV)
endif

ifdef QUIET
    .SILENT:
    PQ = "QUIET=1"
    PD = --no-print-directory
ifndef CMD_EXE
    CATERR = 2> $@.errlog || (cat $@.errlog && false)
endif
endif

CC = $(CROSS_COMPILE)gcc
AR = $(CROSS_COMPILE)ar

ifdef CROSS_COMPILE
  $(info CC: $(CC))
  $(info AR: $(AR))
endif

ifdef USER_CFLAGS
  $(info USER_CFLAGS: $(USER_CFLAGS))
endif

ifndef BUILD_ID
  BUILD_ID := Git $(shell git rev-parse --short HEAD 2>$(NULLDEV) || svnversion 2>$(NULLDEV))
  ifneq ($(words $(BUILD_ID)),2)
    BUILD_ID := N/A
  endif
endif

ifneq ($(SILENT),s)
  $(info BUILD_ID: $(BUILD_ID))
endif

CFLAGS += -MMD -MP -O3 -I common \
          -Wall -Wextra -Wno-char-subscripts $(USER_CFLAGS) \
          -DOOCC_ASMINC="\"$(OOCC_ASMINC)\"" -DOOCC_INC="\"$(OOCC_INC)\"" \
          -DOOCC_LIB="\"$(OOCC_LIB)\"" -DOOCC_OBJ="\"$(OOCC_OBJ)\"" -DOOCC_CFG="\"$(OOCC_CFG)\"" \
          -DBUILD_ID="\"$(BUILD_ID)\""

LDLIBS += -lm

# oocc#123: a compile-time value (IValT, 64 bits on every host) printed with a narrower format is an error, on a
# 64-bit host as on a 32-bit one
../wrk/cc65/%.o ../wrk/common/%.o: CFLAGS += -Werror=format

ifdef CMD_EXE
  EXE_SUFFIX=.exe
endif

ifdef CROSS_COMPILE
  EXE_SUFFIX=.exe
endif

all bin: $(PROGS)
ifeq ($(MAKELEVEL),0)
ifndef PREFIX
ifndef DESTDIR
	$(warning Warning: PREFIX and DESTDIR are empty - make install will not work)
endif
endif
endif

mostlyclean:
	$(call RMDIR,../wrk)

clean:
	$(call RMDIR,../wrk ../bin ../oodos)

ifdef CMD_EXE

install avail unavail:

else # CMD_EXE

INSTALL = install

define AVAIL_recipe

ln -s $(abspath ../bin/$(prog)) /usr/local/bin/$(prog)

endef # AVAIL_recipe

define UNAVAIL_recipe

$(RM) /usr/local/bin/$(prog)

endef # UNAVAIL_recipe

install:
	$(INSTALL) -d $(DESTDIR)$(bindir)
	$(INSTALL) ../bin/* $(DESTDIR)$(bindir)

avail:
ifneq ($(patsubst %,../bin/%,$(PROGS)),$(wildcard $(patsubst %,../bin/%,$(PROGS))))
	$(error executables are missing, please run make first)
else
	$(foreach prog,$(PROGS),$(AVAIL_recipe))
endif

unavail:
	$(foreach prog,$(PROGS),$(UNAVAIL_recipe))

endif # CMD_EXE

zip:
	@cd .. && zip oocc bin/*

define OBJS_template

$1_OBJS := $$(patsubst %.c,../wrk/%.o,$$(wildcard $1/*.c))

$$($1_OBJS): | ../wrk/$1

../wrk/$1:
	@$$(call MKDIR,$$@)

DEPS += $$($1_OBJS:.o=.d)

endef # OBJS_template

define PROG_template

$$(eval $$(call OBJS_template,$1))

../bin/$1$(EXE_SUFFIX): $$($1_OBJS) ../wrk/common/common.a | ../bin
	$$(CC) $$(LDFLAGS) -o $$@ $$^ $$(LDLIBS)

$1: ../bin/$1$(EXE_SUFFIX)

endef # PROG_template

../wrk/%.o: %.c
	$(if $(QUIET),echo CC:$@)
	$(CC) -c $(CFLAGS) -o $@ $<

../bin:
	@$(call MKDIR,$@)

$(eval $(call OBJS_template,common))

../wrk/common/common.a: $(common_OBJS)
	$(if $(QUIET),echo AR:$@)
	$(AR) r $@ $? $(CATERR)

$(foreach prog,$(PROGS),$(eval $(call PROG_template,$(prog))))


-include $(DEPS)
