# Builds the PC reference (hostrun) from an upstream snesrev/smw checkout.
#   make -C tools/hostrun SMW=/path/to/smw
# The game code (smb1/, smbll/), the SNES emulator, the PPU and the rest of
# the PC runtime all come from upstream: the GBA build's changes to the game
# code (patches/smw-gba.patch) are all behind SMAS_GBA, so without it the
# reference runs the same game code the GBA build does.
SMW ?= ../../third_party/smw
GAME ?= $(SMW)
CC ?= cc
CFLAGS ?= -O2 -g
SAN ?=
CFLAGS += -fno-strict-aliasing -w -DSYSTEM_VOLUME_MIXER_AVAILABLE=0 -include stddef.h $(SAN)
INC := -I$(SMW) -I$(SMW)/src -I. -Iinclude

UPSTREAM_SRCS := $(filter-out $(SMW)/src/main.c $(SMW)/src/config.c $(SMW)/src/opengl.c $(SMW)/src/glsl_shader.c,$(wildcard $(SMW)/src/*.c)) $(wildcard $(SMW)/src/snes/*.c)
GAME_SRCS := $(wildcard $(GAME)/smb1/*.c $(GAME)/smbll/*.c)

OBJDIR := obj
OBJS := $(patsubst %.c,$(OBJDIR)/up/%.o,$(notdir $(UPSTREAM_SRCS))) \
        $(patsubst %.c,$(OBJDIR)/game/%.o,$(notdir $(GAME_SRCS))) \
        $(OBJDIR)/hostrun.o

vpath %.c $(SMW)/src $(SMW)/src/snes $(GAME)/smb1 $(GAME)/smbll .

all: hostrun

hostrun: $(OBJS)
	$(CC) $(CFLAGS) $^ -o $@ -lpng -lz -lm

$(OBJDIR)/up/%.o: %.c | $(OBJDIR)/up
	$(CC) $(CFLAGS) $(INC) -c $< -o $@
$(OBJDIR)/game/%.o: %.c | $(OBJDIR)/game
	$(CC) $(CFLAGS) $(INC) -c $< -o $@
$(OBJDIR)/hostrun.o: hostrun.c | $(OBJDIR)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(OBJDIR) $(OBJDIR)/up $(OBJDIR)/game:
	mkdir -p $@

clean:
	rm -rf $(OBJDIR) hostrun
