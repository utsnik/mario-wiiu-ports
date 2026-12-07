#include "gx_internal.h"
#include "platform/wiiu/gx2_producer_worker.h"
#include "games/smg/include/wiiu/gphase.h"
#include "platform/wiiu/jpa_counters.h"

#include <dolphin/gd/GDBase.h>
#include <dolphin/gd/GDGeometry.h>
#include <dolphin/gd/GDLight.h>
#include <dolphin/gd/GDPixel.h>
#include <dolphin/gd/GDTev.h>
#include <dolphin/gx.h>

#include <cstdio>
#include <cstring>

extern "C" uint32_t sms_gx_host_test_parse(const uint8_t*, uint32_t);
extern "C" void sms_gx_host_test_reset();

volatile uint32_t g_smg_wprof_on = 0;
uint8_t* port_mem1_base = nullptr;
uint32_t port_mem1_size = 0;
uint8_t* sms_wiiu_mem2_base = nullptr;
uint32_t sms_wiiu_mem2_size = 0;

extern "C" void sms_port_heap_enter() {}
extern "C" void sms_port_heap_leave() {}
extern "C" int sms_wiiu_sd_marker(const char*) { return 0; }
extern "C" void port_log(const char*, ...) {}
extern "C" OSTime OSGetTime() { return 0; }

bool smg_gphase_enabled() { return false; }
uint64_t smg_gphase_begin_timer(SmgGPhaseTimer) { return 0; }
void smg_gphase_end_timer(SmgGPhaseTimer, uint64_t) {}
int smg_wprof_enter(SmgWBucket) { return -2; }
void smg_wprof_leave(int) {}
void smg_wprof_note_dlcall() {}
extern "C" void sms_wiiu_jpa_finalvx_fallback(unsigned) {}

namespace gx {
uint32_t g_traceLastVat = 0;
double g_flushSeconds = 0;
uint32_t g_displayFrames = 0;
double g_presentWaited = 0, g_presentDrain = 0;
bool g_gxStats = false;
bool g_dlPromoteFirst = false, g_dlIgnoreExternal = false, g_dlNoHash = false;

bool rendererReady() { return true; }
void rendererStateWriterDomain(uint8_t) {}
void jpaMergeNoteBpReg(uint32_t) {}
bool rendererFastStateUsesTevRegs() { return false; }
void onStateChange(bool, uint8_t) {}
void flushBatch() {}
void executeCopy(uint32_t) {}
void markXfMemDirty() {}
void textureInvalidateAll() {}
void textureStreamWritten(const void*, uint32_t) {}
void textureStreamWrittenLinear(const void*, uint32_t, uint32_t) {}
void rendererGameDlCall() {}
void rendererGpuCatMark(uint8_t, uint32_t) {}
void rendererShadowVolumeInstanced(const SmsWiiuShadowVolumeInstancedDesc*) {}
void jpaFinalVxBeginCheck(const SmsWiiuJpaFinalVxDesc*) {}
void jpaFinalVxSubmit(const SmsWiiuJpaFinalVxDesc*) {}
PrimClass primClass(uint8_t op) { return op >= 0xb8 ? PRIM_POINTS : op >= 0xa8 ? PRIM_LINES : PRIM_TRIS; }
uint8_t* primitiveBegin(uint8_t, uint32_t count, uint32_t, uint32_t) {
    static uint8_t scratch[4096];
    return count <= sizeof scratch ? scratch : nullptr;
}
void primitiveEnd(uint8_t, uint32_t) {}
uint32_t primitiveIndices(uint8_t, uint32_t, uint32_t, uint32_t*) { return 0; }
void noteDlImmediate(DlImmediateContext, uint32_t, uint32_t) {}
void appendDecoded(PrimClass, uint32_t, uint32_t, const uint8_t*, uint32_t,
                   const uint32_t*, uint32_t) {}
void noteDlHitFallback(DlPerfFallback, uint32_t, uint32_t) {}
void noteDlMiss(uint32_t, uint32_t) {}
bool arenaEnabled() { return false; }
uint32_t arenaGeneration() { return 0; }
bool arenaUpload(const uint8_t*, uint32_t, uint32_t, const uint32_t*, uint32_t, ArenaRef&) { return false; }
void appendArena(PrimClass, uint32_t, uint32_t, const ArenaRef&, uint32_t, uint32_t, const uint8_t*) {}
bool batchUsesArena() { return false; }
void traceNoteBegin() {}
void traceNoteProjection(const float*) {}
void traceNoteDl() {}
FILE* traceFile() { return nullptr; }
void pixMetricClear() {}
uint32_t pixMetricRead() { return 0; }
bool colourPeekNeedsSync() { return false; }
uint32_t peekColor(int, int) { return 0; }
uint32_t peekZ(int, int) { return 0; }
}

namespace gx2prod {
void wake() {}
void wait(uint32_t) {}
bool reserve(uint32_t, uint8_t**, uint32_t*) { return false; }
bool commit(uint32_t) { return false; }
bool append(const uint8_t*, uint32_t) { return false; }
void set_flush_hook(void (*)()) {}
void drawown_worker_push(uint32_t) {}
void drawown_worker_pop() {}
uint32_t drawown_worker_current() { return 0; }
bool enqueueService(ServiceFn, void*) { return false; }
}

struct Registers {
    uint32_t bp[256];
    uint32_t xf[0x58];
};

static void snapshot(Registers* out)
{
    memcpy(out->bp, gx::g.bp, sizeof out->bp);
    memcpy(out->xf, gx::g.xfReg, sizeof out->xf);
}

static bool compareAll(const Registers& expected, const char* name)
{
    if (memcmp(expected.bp, gx::g.bp, sizeof expected.bp) == 0 &&
        memcmp(expected.xf, gx::g.xfReg, sizeof expected.xf) == 0)
        return true;

    for (unsigned i = 0; i < 256; ++i)
        if (expected.bp[i] != gx::g.bp[i]) {
            std::printf("gd-registers: FAIL %s BP[%02x] got %08x want %08x\n", name, i,
                        gx::g.bp[i], expected.bp[i]);
            return false;
        }
    for (unsigned i = 0; i < 0x58; ++i)
        if (expected.xf[i] != gx::g.xfReg[i]) {
            std::printf("gd-registers: FAIL %s XF[%04x] got %08x want %08x\n", name,
                        i + gx::XF_REG_BASE, gx::g.xfReg[i], expected.xf[i]);
            return false;
        }
    return false;
}

static bool compareTexGen(const Registers& expected, GXTexCoordID coord,
                          const char* name)
{
    const unsigned texIndex = (0x1040 + coord) - gx::XF_REG_BASE;
    const unsigned postIndex = (0x1050 + coord) - gx::XF_REG_BASE;
    if (gx::g.xfReg[texIndex] == expected.xf[texIndex] &&
        gx::g.xfReg[postIndex] == expected.xf[postIndex])
        return true;
    std::printf("gd-registers: FAIL %s XF[%04x/%04x] got %08x/%08x want %08x/%08x\n",
                name, texIndex + gx::XF_REG_BASE, postIndex + gx::XF_REG_BASE,
                gx::g.xfReg[texIndex], gx::g.xfReg[postIndex], expected.xf[texIndex],
                expected.xf[postIndex]);
    return false;
}

static bool recordAndParse(void (*emit)(), const Registers& expected, const char* name,
                           bool texGen = false, GXTexCoordID coord = GX_TEXCOORD0)
{
    static uint8_t bytes[256] __attribute__((aligned(32)));
    GDLObj obj;
    memset(bytes, 0, sizeof bytes);
    sms_gx_host_test_reset();
    GDInitGDLObj(&obj, bytes, sizeof bytes);
    GDSetCurrent(&obj);
    emit();
    const uint32_t size = uint32_t(GDGetCurrOffset());
    GDSetCurrent(nullptr);

    sms_gx_host_test_reset();
    const uint32_t used = sms_gx_host_test_parse(bytes, size);
    if (used != size) {
        std::printf("gd-registers: FAIL %s parser consumed %u of %u bytes\n", name,
                    used, size);
        return false;
    }
    return texGen ? compareTexGen(expected, coord, name) : compareAll(expected, name);
}

static void emitGenMode() { GDSetGenMode(1, 1, 1); }
static void emitTevColor() {
    GXColor color = {255, 0, 0, 40};
    GDSetTevColor(GX_TEVREG0, color);
}
static void emitTexCoordGen() {
    GDSetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_NRM, GX_TRUE, GX_IDENTITY);
}
static void emitChanAmbColor() {
    GXColor color = {10, 20, 30, 40};
    GDSetChanAmbColor(GX_COLOR0A0, color);
}
static void emitFog() {
    GXColor color = {1, 2, 3, 4};
    GDSetFog(GX_FOG_LIN, 1.0f, 100.0f, 1.0f, 100.0f, color);
}

int main()
{
    Registers expected;
    bool ok = true;

    sms_gx_host_test_reset();
    GXSetNumTexGens(1);
    GXSetNumChans(1);
    GXSetNumTevStages(1);
    snapshot(&expected);
    ok &= recordAndParse(emitGenMode, expected, "GDSetGenMode");

    sms_gx_host_test_reset();
    GXColor tev = {255, 0, 0, 40};
    GXSetTevColor(GX_TEVREG0, tev);
    snapshot(&expected);
    ok &= recordAndParse(emitTevColor, expected, "GDSetTevColor");

    sms_gx_host_test_reset();
    GXSetTexCoordGen2(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_NRM, GX_IDENTITY, GX_TRUE,
                      GX_IDENTITY);
    snapshot(&expected);
    ok &= recordAndParse(emitTexCoordGen, expected, "GDSetTexCoordGen", true,
                         GX_TEXCOORD0);

    sms_gx_host_test_reset();
    GXColor ambient = {10, 20, 30, 40};
    GXSetChanAmbColor(GX_COLOR0A0, ambient);
    snapshot(&expected);
    ok &= recordAndParse(emitChanAmbColor, expected, "GDSetChanAmbColor");

    sms_gx_host_test_reset();
    GXColor fog = {1, 2, 3, 4};
    GXSetFog(GX_FOG_LIN, 1.0f, 100.0f, 1.0f, 100.0f, fog);
    snapshot(&expected);
    ok &= recordAndParse(emitFog, expected, "GDSetFog");

    std::printf("gd-registers: %s (5 GD functions, TEVREG0 r=255 a=40)\n",
                ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
