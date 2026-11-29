#
# XenosGPU kernel extension - Xenos GPU driver (GPU plan, docs/gpu-driver-plan.md).
# Loaded by hand with tools/host/gpu-dev.sh during development; not part of the default package.
#
KEXT_NAME		:= XenosGPU
SOURCES			:= src

include ../common/kext.mk

# The address check is plain C99, shared with the host tests (tools/gpu/test-command-check.c).
$(BUILD)/src/XenosCommandCheck.o: CFLAGS += -std=gnu99
