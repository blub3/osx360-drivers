#
# XenonSMPProbe kernel extension - diagnostic for parked secondary hardware threads.
# Not part of the default package. Load it by hand with kextload.
#
KEXT_NAME		:= XenonSMPProbe
SOURCES			:= src

include ../common/kext.mk

# 0.0.6d1: a second SPR set (TSCR, TTR, CTRL, TSRL, TSRR) behind the key XenonSMPProbeSPRSet = 2.
# 0.0.6d2: the SPR probe also by XenonPlatform's mailbox loop at 0x60 (code at 0xD80, enter "b 0xD80", back to 0x64).
KEXT_VERSION := 0.0.6d2
$(KMOD_CFILE) $(KEXT_PLIST): Makefile
