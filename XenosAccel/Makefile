#
# XenosAccel kernel extension - the accelerator nub for the GPU driver plan, step 4.1b.
# Not part of the default package. Load it by hand with kextload.
#
KEXT_NAME		:= XenosAccel
SOURCES			:= src

include ../common/kext.mk

# 0.0.5d1: the surface log (decision 54), off unless XenosAccelSurfaceLog is set; the default boot's build is 0.0.5.
KEXT_VERSION := 0.0.5d1
$(KMOD_CFILE) $(KEXT_PLIST): Makefile
