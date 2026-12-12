#
# XenonSMPProbe kernel extension - diagnostic for parked secondary hardware threads.
# Not part of the default package. Load it by hand with kextload.
#
KEXT_NAME		:= XenonSMPProbe
SOURCES			:= src

include ../common/kext.mk

# 0.0.6d1: a second SPR set (TSCR, TTR, CTRL, TSRL, TSRR) behind the key XenonSMPProbeSPRSet = 2.
KEXT_VERSION := 0.0.6d1
$(KMOD_CFILE) $(KEXT_PLIST): Makefile
