#
# XenosGPU kernel extension - Xenos GPU driver (GPU plan, docs/gpu-driver-plan.md).
# Loaded by hand with tools/host/gpu-dev.sh during development; not part of the default package.
#
KEXT_NAME		:= XenosGPU
SOURCES			:= src

include ../common/kext.mk

# The address check is plain C99, shared with the host tests (tools/gpu/test-command-check.c).
$(BUILD)/src/XenosCommandCheck.o: CFLAGS += -std=gnu99
# libxenon's edram.c, unchanged (decision 7): C, as it does arithmetic on void pointers.
$(BUILD)/src/XenosEdram.o: CFLAGS += -std=gnu99 -Wno-missing-braces   # its float tables fill a union (XenosEdramShim.h)
