# XenonStats: the menu bar program of the `stats` thread (DESIGN.md).
#
# Built on the G5 (Mac OS X 10.5.8, Xcode 3.1, gcc-4.0) for Mac OS X 10.4
# and 10.5: against MacOSX10.4u.sdk, 32-bit ppc, -mcpu=750, no AltiVec.
#
#   make            the bundle, build/XenonStats.app
#   make check      file, otool, nm, plutil, and the AltiVec scan
#   make rebuild    clean, build and check: the one command from clean
#   make sample     three lines of `XenonStats --sample` (no window server needed)
#   make clean
#
# Every object depends on every header and on this file, so a changed header
# never leaves a mixed build.

NAME      := XenonStats
VERSION   := 0.0.1d1
BUILD     := build
APP       := $(BUILD)/$(NAME).app
EXE       := $(APP)/Contents/MacOS/$(NAME)
CONTROL   := $(BUILD)/control/altivec-control.o

SDK       := /Developer/SDKs/MacOSX10.4u.sdk
CC        := gcc-4.0
TARGET    := -arch ppc -isysroot $(SDK) -mmacosx-version-min=10.4
CPUFLAGS  := -mcpu=750 -mtune=750 -mno-altivec
WARNINGS  := -Wall -W -Wno-unused-parameter -Werror
CFLAGS    := $(TARGET) $(CPUFLAGS) -Os $(WARNINGS)
LDFLAGS   := $(TARGET) $(CPUFLAGS)
LIBS      := -framework Cocoa

export MACOSX_DEPLOYMENT_TARGET := 10.4

SOURCES_C := src/xs_cpu.c src/xs_mem.c src/xs_format.c
SOURCES_M := src/main.m src/XSController.m
HEADERS   := $(wildcard src/*.h)
OBJECTS   := $(patsubst src/%.c,$(BUILD)/obj/%.o,$(SOURCES_C)) \
             $(patsubst src/%.m,$(BUILD)/obj/%.o,$(SOURCES_M))

.PHONY: all check rebuild sample clean

all: $(APP)

$(BUILD)/obj/%.o: src/%.c $(HEADERS) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/obj/%.o: src/%.m $(HEADERS) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(EXE): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CC) $(LDFLAGS) -o $@ $(OBJECTS) $(LIBS)

$(APP): $(EXE) Info.plist
	@mkdir -p $(APP)/Contents/Resources
	sed -e 's/@VERSION@/$(VERSION)/g' Info.plist > $(APP)/Contents/Info.plist
	printf 'APPL????' > $(APP)/Contents/PkgInfo
	touch $(APP)

# The control file for the AltiVec scan: AltiVec on purpose, never linked.
$(CONTROL): test/altivec-control.c Makefile
	@mkdir -p $(dir $@)
	$(CC) $(TARGET) -mcpu=7400 -faltivec -Os -c $< -o $@

check: $(APP) $(CONTROL)
	file $(EXE)
	otool -hv $(EXE)
	otool -L $(EXE)
	nm -u $(EXE)
	plutil -lint $(APP)/Contents/Info.plist
	bash check-altivec.sh none $(EXE)
	bash check-altivec.sh some $(CONTROL)
	md5 $(EXE)

rebuild:
	$(MAKE) clean
	$(MAKE) all
	$(MAKE) check

sample: $(APP)
	$(EXE) --sample --interval 2 --count 3

clean:
	rm -rf $(BUILD)
