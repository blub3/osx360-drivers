; fake_stock.s
; XenosGLD test: stands in for Apple's GLDriver. Every export stores the registers it was called with
; and four words of the caller's stack arguments, and returns 0x1000 + its index (gldGetVersion 1,
; results that the GLD reads pointers from are handled by the test's arguments).

.macro FAKE
.globl $0
.align 2
$0:
    li r12,$1
    b L_record
.endmacro

.data
.globl _fake_record
.align 4
_fake_record:
    .space 512
.globl _fake_result
.align 2
_fake_result:
    .long 0x1000

.text
.align 2
L_record:
    mflr r0
    bcl 20,31,L_base
L_base:
    mflr r11
    mtlr r0
    addis r11,r11,ha16(_fake_record-L_base)
    la r11,lo16(_fake_record-L_base)(r11)
    stw r12,0(r11)
    stw r1,4(r11)
    stw r0,8(r11)
    stw r3,16(r11)
    stw r4,20(r11)
    stw r5,24(r11)
    stw r6,28(r11)
    stw r7,32(r11)
    stw r8,36(r11)
    stw r9,40(r11)
    stw r10,44(r11)
    stfd f1,48(r11)
    stfd f2,56(r11)
    stfd f3,64(r11)
    stfd f4,72(r11)
    stfd f5,80(r11)
    stfd f6,88(r11)
    stfd f7,96(r11)
    stfd f8,104(r11)
    stfd f9,112(r11)
    stfd f10,120(r11)
    stfd f11,128(r11)
    stfd f12,136(r11)
    stfd f13,144(r11)
    lwz r0,56(r1)
    stw r0,160(r11)
    lwz r0,60(r1)
    stw r0,164(r11)
    lwz r0,64(r1)
    stw r0,168(r11)
    lwz r0,68(r1)
    stw r0,172(r11)
    li r0,176
    stvx v2,r11,r0
    li r0,192
    stvx v3,r11,r0
    li r0,208
    stvx v4,r11,r0
    li r0,224
    stvx v5,r11,r0
    li r0,240
    stvx v6,r11,r0
    li r0,256
    stvx v7,r11,r0
    li r0,272
    stvx v8,r11,r0
    li r0,288
    stvx v9,r11,r0
    li r0,304
    stvx v10,r11,r0
    li r0,320
    stvx v11,r11,r0
    li r0,336
    stvx v12,r11,r0
    li r0,352
    stvx v13,r11,r0
    lwz r3,512(r11)                     ; _fake_result
    add r3,r3,r12
    li r4,0x55
    lfd f1,56(r11)                      ; f2, so the test sees the returned value
    blr

    FAKE _gldGetVersion,0
    FAKE _gldChoosePixelFormat,1
    FAKE _gldDestroyPixelFormat,2
    FAKE _gldGetRendererInfo,3
    FAKE _gldCreateShared,4
    FAKE _gldDestroyShared,5
    FAKE _gldCreateContext,6
    FAKE _gldDestroyContext,7
    FAKE _gldReclaimContext,8
    FAKE _gldAttachDrawable,9
    FAKE _gldGetInteger,10
    FAKE _gldSetInteger,11
    FAKE _gldInitDispatch,12
    FAKE _gldUpdateDispatch,13
    FAKE _gldCreateTexture,14
    FAKE _gldCreateTextureLevel,15
    FAKE _gldModifyTexture,16
    FAKE _gldModifyTextureLevel,17
    FAKE _gldGetTextureLevelInfo,18
    FAKE _gldGetTextureLevel,19
    FAKE _gldDeleteTextureLevel,20
    FAKE _gldDeleteTexture,21
    FAKE _gldIsTextureResident,22
    FAKE _gldReclaimTexture,23
    FAKE _gldFlush,24
    FAKE _gldFinish,25
    FAKE _gldGetString,26
    FAKE _gldGetError,27
    FAKE _gldAllocVertexBuffer,28
    FAKE _gldCompleteVertexBuffer,29
    FAKE _gldFreeVertexBuffer,30
    FAKE _gldCreatePipelineProgram,31
    FAKE _gldModifyPipelineProgram,32
    FAKE _gldRelatePipelineProgram,33
    FAKE _gldGetPipelineProgramInfo,34
    FAKE _gldDestroyPipelineProgram,35
    FAKE _gldCreateVertexArray,36
    FAKE _gldModifyVertexArray,37
    FAKE _gldFlushVertexArray,38
    FAKE _gldDestroyVertexArray,39
    FAKE _gldReclaimVertexArray,40
    FAKE _gldCreateFence,41
    FAKE _gldDestroyFence,42
    FAKE _gldTestObject,43
    FAKE _gldFinishObject,44
    FAKE _gldCreateQuery,45
    FAKE _gldDestroyQuery,46
    FAKE _gldGetQueryInfo,47
    FAKE _gldCreateBuffer,48
    FAKE _gldDestroyBuffer,49
    FAKE _gldFlushBuffer,50
    FAKE _gldReclaimBuffer,51
    FAKE _gldPageoffBuffer,52
    FAKE _gldGetMemoryPluginData,53
    FAKE _gldSetMemoryPluginData,54
    FAKE _gldFinishMemoryPluginData,55
    FAKE _gldTestMemoryPluginData,56
    FAKE _gldDestroyMemoryPluginData,57
    FAKE _gldCreateFramebuffer,58
    FAKE _gldReclaimFramebuffer,59
    FAKE _gldDestroyFramebuffer,60
    FAKE _gldInitializeLibrary,61
    FAKE _gldTerminateLibrary,62
