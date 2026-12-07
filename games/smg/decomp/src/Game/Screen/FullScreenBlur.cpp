#include "Game/Screen/FullScreenBlur.hpp"
#include "Game/Screen/ImageEffectLocalUtil.hpp"
#include "Game/Util/CameraUtil.hpp"
#include "Game/Util/Color.hpp"
#include "Game/Util/DirectDraw.hpp"
#include "Game/Util/DrawUtil.hpp"
#include "Game/Util/PlayerUtil.hpp"
#include "Game/Util/ScreenUtil.hpp"
#include <JSystem/JUtility/JUTTexture.hpp>

#if defined(TARGET_WIIU) && defined(PORT_GAME_SMG)
// The corner the Wii U blur stages its mini screen in (MarioActorDraw.cpp makes it with the blur texture).
extern JUTTexture* gSmsWiiUFullScreenBlurCorner;
#endif

namespace MR {
    void drawFullScreenBlur(f32 param1) {
        drawFullScreenBlur(param1, param1, param1 / 30.0f, (param1 / 30.0f) / 2.0f);
    }

    void drawFullScreenBlur(f32 param1, f32 param2, u8 param3, u8 param4) {
        f32 screenWidth = MR::getScreenWidth();

        TDDraw::setup(1, 1, 2);

        JUTTexture texture = JUTTexture(MR::getScreenResTIMG(), 0);

#if defined(TARGET_WIIU) && defined(PORT_GAME_SMG)
        // The Wii stages a 128x64 copy of the screen below the visible EFB (scissor offset, rows 464-528)
        // and copies it back as next frame's blur layer. The port's TV target ends at the visible
        // 456 lines, so that copy found nothing and the blur showed a stale 128x64 picture stretched
        // over the screen (the "pixelated blur", GitHub #11 and GBAtemp). Stage it in the top-left
        // corner instead, after the full-screen layers, and put the corner back.
        JUTTexture* pCorner = gSmsWiiUFullScreenBlurCorner;
        if (pCorner == nullptr) {
            GXSetScissorBoxOffset(0, 1584);
            TDDraw::drawTexture(TVec2f(0.0f, 0.0f), &texture, TVec2f((screenWidth / 640.0f) * 128.0f, 64.0f));
            GXSetScissorBoxOffset(0, 0);
        }
#else
        GXSetScissorBoxOffset(0, 1584);
        TDDraw::drawTexture(TVec2f(0.0f, 0.0f), &texture, TVec2f((screenWidth / 640.0f) * 128.0f, 64.0f));
        GXSetScissorBoxOffset(0, 0);
#endif
        GXSetTevAlphaIn(GX_TEVSTAGE0, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_A0);
        GXSetTevAlphaOp(GX_TEVSTAGE0, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);

        GXColorS10 color1 = {0, 0, 0, param3};
        GXSetTevColorS10(GX_TEVREG0, color1);

        TDDraw::drawTexture(TVec2f(-param1, -param1), &texture, TVec2f(screenWidth + param1 * 2.0f, 456.0f + param1 * 2.0f));

        GXColorS10 color2 = {0, 0, 0, param4};
        GXSetTevColorS10(GX_TEVREG0, color2);
        TDDraw::drawTexture(TVec2f(-param2, -param2), MR::getFullScreenBlurTexture(), TVec2f(screenWidth + param2 * 2.0f, 456.0f + param2 * 2.0f));
        ImageEffectLocalUtil::CaptureOwnerScope ownerScope(ImageEffectLocalUtil::CaptureOwner_FullScreenBlur);
#if defined(TARGET_WIIU) && defined(PORT_GAME_SMG)
        if (pCorner != nullptr) {
            const TVec2f cornerSize((screenWidth / 640.0f) * 128.0f, 64.0f);
            // Save the finished corner, draw the mini screen there, take it as the blur
            // texture, then draw the saved corner back without blending.
            MR::nonFilteredCapture(pCorner, 0, 0);
            TDDraw::setup(1, 1, 2);
            TDDraw::drawTexture(TVec2f(0.0f, 0.0f), &texture, cornerSize);
            MR::nonFilteredCapture(MR::getFullScreenBlurTexture(), 0, 0);
            TDDraw::setup(1, 0, 2);
            TDDraw::drawTexture(TVec2f(0.0f, 0.0f), pCorner, cornerSize);
            GXSetBlendMode(GX_BM_BLEND, GX_BL_SRCALPHA, GX_BL_INVSRCALPHA, GX_LO_CLEAR);
        } else {
            MR::nonFilteredCapture(MR::getFullScreenBlurTexture(), 0, 464);
        }
#else
        MR::nonFilteredCapture(MR::getFullScreenBlurTexture(), 0, 464);
#endif
        MR::loadProjectionMtx();
        MR::loadViewMtx();
    }
};  // namespace MR
