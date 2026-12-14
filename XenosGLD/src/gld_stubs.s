; gld_stubs.s
; XenosGLD: one entry per export of gld_exports.def, in the same order (the test checks the indices).
; Each entry saves r3 to r11 and f1 to f13 (no AltiVec: Tiger on the Xbox has none), lets xenos_gld_enter log the call and return
; the function to run, restores the registers and jumps there. The caller's stack pointer and return
; address are unchanged, so arguments on the stack and results pass through.

.set FRAME, 208

.macro GLD_STUB                         ; $0 symbol, $1 index
.globl $0
.align 2
$0:
    li r12,$1
    b L_enter
.endmacro

.text
.align 2
L_enter:
    mflr r0
    stw r0,8(r1)                        ; our own slot in the caller's linkage area
    stwu r1,-FRAME(r1)
    stw r3,64(r1)
    stw r4,68(r1)
    stw r5,72(r1)
    stw r6,76(r1)
    stw r7,80(r1)
    stw r8,84(r1)
    stw r9,88(r1)
    stw r10,92(r1)
    stw r11,96(r1)
    stfd f1,104(r1)
    stfd f2,112(r1)
    stfd f3,120(r1)
    stfd f4,128(r1)
    stfd f5,136(r1)
    stfd f6,144(r1)
    stfd f7,152(r1)
    stfd f8,160(r1)
    stfd f9,168(r1)
    stfd f10,176(r1)
    stfd f11,184(r1)
    stfd f12,192(r1)
    stfd f13,200(r1)
    mr r3,r12
    addi r4,r1,64
    mr r5,r0
    bl _xenos_gld_enter
    mr r12,r3
    mtctr r12
    lfd f1,104(r1)
    lfd f2,112(r1)
    lfd f3,120(r1)
    lfd f4,128(r1)
    lfd f5,136(r1)
    lfd f6,144(r1)
    lfd f7,152(r1)
    lfd f8,160(r1)
    lfd f9,168(r1)
    lfd f10,176(r1)
    lfd f11,184(r1)
    lfd f12,192(r1)
    lfd f13,200(r1)
    lwz r3,64(r1)
    lwz r4,68(r1)
    lwz r5,72(r1)
    lwz r6,76(r1)
    lwz r7,80(r1)
    lwz r8,84(r1)
    lwz r9,88(r1)
    lwz r10,92(r1)
    lwz r11,96(r1)
    addi r1,r1,FRAME
    lwz r0,8(r1)
    mtlr r0
    bctr

    GLD_STUB _gldGetVersion,0
    GLD_STUB _gldChoosePixelFormat,1
    GLD_STUB _gldDestroyPixelFormat,2
    GLD_STUB _gldGetRendererInfo,3
    GLD_STUB _gldCreateShared,4
    GLD_STUB _gldDestroyShared,5
    GLD_STUB _gldCreateContext,6
    GLD_STUB _gldDestroyContext,7
    GLD_STUB _gldReclaimContext,8
    GLD_STUB _gldAttachDrawable,9
    GLD_STUB _gldGetInteger,10
    GLD_STUB _gldSetInteger,11
    GLD_STUB _gldInitDispatch,12
    GLD_STUB _gldUpdateDispatch,13
    GLD_STUB _gldCreateTexture,14
    GLD_STUB _gldCreateTextureLevel,15
    GLD_STUB _gldModifyTexture,16
    GLD_STUB _gldModifyTextureLevel,17
    GLD_STUB _gldGetTextureLevelInfo,18
    GLD_STUB _gldGetTextureLevel,19
    GLD_STUB _gldDeleteTextureLevel,20
    GLD_STUB _gldDeleteTexture,21
    GLD_STUB _gldIsTextureResident,22
    GLD_STUB _gldReclaimTexture,23
    GLD_STUB _gldFlush,24
    GLD_STUB _gldFinish,25
    GLD_STUB _gldGetString,26
    GLD_STUB _gldGetError,27
    GLD_STUB _gldAllocVertexBuffer,28
    GLD_STUB _gldCompleteVertexBuffer,29
    GLD_STUB _gldFreeVertexBuffer,30
    GLD_STUB _gldCreatePipelineProgram,31
    GLD_STUB _gldModifyPipelineProgram,32
    GLD_STUB _gldRelatePipelineProgram,33
    GLD_STUB _gldGetPipelineProgramInfo,34
    GLD_STUB _gldDestroyPipelineProgram,35
    GLD_STUB _gldCreateVertexArray,36
    GLD_STUB _gldModifyVertexArray,37
    GLD_STUB _gldFlushVertexArray,38
    GLD_STUB _gldDestroyVertexArray,39
    GLD_STUB _gldReclaimVertexArray,40
    GLD_STUB _gldCreateFence,41
    GLD_STUB _gldDestroyFence,42
    GLD_STUB _gldTestObject,43
    GLD_STUB _gldFinishObject,44
    GLD_STUB _gldCreateQuery,45
    GLD_STUB _gldDestroyQuery,46
    GLD_STUB _gldGetQueryInfo,47
    GLD_STUB _gldCreateBuffer,48
    GLD_STUB _gldDestroyBuffer,49
    GLD_STUB _gldFlushBuffer,50
    GLD_STUB _gldReclaimBuffer,51
    GLD_STUB _gldPageoffBuffer,52
    GLD_STUB _gldGetMemoryPluginData,53
    GLD_STUB _gldSetMemoryPluginData,54
    GLD_STUB _gldFinishMemoryPluginData,55
    GLD_STUB _gldTestMemoryPluginData,56
    GLD_STUB _gldDestroyMemoryPluginData,57
    GLD_STUB _gldCreateFramebuffer,58
    GLD_STUB _gldReclaimFramebuffer,59
    GLD_STUB _gldDestroyFramebuffer,60
    GLD_STUB _gldInitializeLibrary,61
    GLD_STUB _gldTerminateLibrary,62
