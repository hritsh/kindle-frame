# Kindle Frame - cross-compile a Kindle ARM binary.
#
# Needs a Kindle cross-toolchain on PATH (NiLuJe's koxtoolchain). Override the
# prefix if yours differs:  make CROSS_TC=arm-kindlepw2-linux-gnueabi
# macOS can't build this natively; use a Linux box or Docker container.

CROSS_TC ?= arm-kindle-linux-gnueabihf
CC       := $(CROSS_TC)-gcc

FBINK_DIR := third_party/FBInk
FBINK_LIB := $(FBINK_DIR)/Release/libfbink.a

CPPFLAGS := -Isrc -I$(FBINK_DIR) -I$(FBINK_DIR)/stb
CFLAGS   := -O2 -std=gnu11 -Wall -Wextra -ffunction-sections -fdata-sections
LDFLAGS  := -Wl,--gc-sections
LIBS     := $(FBINK_LIB) -lm

SRCS := $(wildcard src/*.c)
OBJS := $(SRCS:.c=.o)
BIN  := kindleframe

.PHONY: all clean install-tree fbink

all: $(BIN)

$(BIN): $(FBINK_LIB) $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LIBS)

# Minimal static FBInk: drawing primitives, refresh and the bitmap font.
$(FBINK_LIB): fbink

fbink:
	$(MAKE) -C $(FBINK_DIR) staticlib MINIMAL=true DRAW=true BITMAP=true \
		KINDLE=true CROSS_TC=$(CROSS_TC)

# stb (image decode/resize) is warning-heavy under -Wextra; keep it quiet.
src/img.o: src/img.c
	$(CC) $(CPPFLAGS) -O2 -std=gnu11 -w -c $< -o $@

%.o: %.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

install-tree: $(BIN)
	mkdir -p kual/kindleframe/bin
	cp $(BIN) kual/kindleframe/bin/kindleframe
	$(CROSS_TC)-strip kual/kindleframe/bin/kindleframe
	@echo "Copy kual/kindleframe/ to /mnt/us/extensions/kindleframe/ on the Kindle."

clean:
	rm -f $(OBJS) $(BIN)
