#
# XenonPlatform kernel extension - Xbox 360 platform support
#
KEXT_NAME		:= XenonPlatform
SOURCES			:= src/Interrupts src/PE src/PE/AltiVec

include ../common/kext.mk

KEXT_VERSION := 0.0.5d10
$(KMOD_CFILE) $(KEXT_PLIST): Makefile

#
# The AltiVec emulator is the altivec thread's (altivec/emu at 4714e00), copied byte for byte.
# The build stops if the copy differs; it is compiled as altivec compiles its kernel object (-O2).
#
AV_EMU_C_MD5	:= fb6642fa4fa281675359a74bed3cf38d
AV_EMU_H_MD5	:= 7cadf5acfaabb3cb49d5dac491b3528b

.PHONY: av-emu-check
av-emu-check:
	@for f in c h; do \
	  want=$$(test $$f = c && echo $(AV_EMU_C_MD5) || echo $(AV_EMU_H_MD5)); \
	  have=$$( (md5 -q src/PE/AltiVec/av_emu.$$f 2>/dev/null) || md5sum src/PE/AltiVec/av_emu.$$f | cut -d' ' -f1); \
	  test "$$have" = "$$want" || { echo "av_emu.$$f is not altivec 4714e00's copy (md5 $$have)"; exit 1; }; \
	done

$(BUILD)/src/PE/AltiVec/av_emu.o: av-emu-check
$(BUILD)/src/PE/AltiVec/av_emu.o: CFLAGS += -O2
