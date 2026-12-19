# oocc, Copyright (c) 2026 Jefferson J Hunt @ OOE, under the zlib licence (LICENSE).
# ld65's SELECTORS feature (oocc#117, doc/design/objc-message-send.md section 2): check.py links two modules and a
# library member that share selectors, and checks what ld65 made against what it works out itself.

ifneq ($(shell echo),)
  CMD_EXE = 1
endif

WORKDIR = ../../../testwrk/asm/selectors

.PHONY: all clean

all:
	python3 -I check.py ../../../bin $(WORKDIR)

clean:
	$(RM) -r $(WORKDIR)
