/* Galaxy-only GD (display-list builder) register writers.
 *
 * The SMS decomp's GD library (decomp/libs/dolphin/src/gd) lacks these five,
 * which Galaxy's code calls; until 4.4 they were empty link stubs, so every
 * display list built with them silently lost its register writes (Mario's
 * rainbow trail colours, J3DModelX's highlight/add/subtract/tint lists, the
 * shadow and fog/ambient setup). Written for this port from the BP/XF
 * register layout that platform/gx/src/gx_api.cpp encodes; checked against
 * the GX API by tools/tests/test_smg_wiiu_gd_registers.py.
 */
#include <dolphin/gd/GDBase.h>
#include <dolphin/gd/GDGeometry.h>
#include <dolphin/gd/GDLight.h>
#include <dolphin/gd/GDPixel.h>
#include <dolphin/gd/GDTev.h>

void GDSetGenMode(u8 nTexGens, u8 nChans, u8 nTevs)
{
	GDWriteBPCmd(0xfe07fc3f);
	GDWriteBPCmd(BP_GEN_MODE(nTexGens, nChans, nTevs ? nTevs - 1 : 0, 0, 0));

	GDWriteXFCmd(XF_REG_NUMCOLORS_ID, nChans);
	GDWriteXFCmd(XF_REG_NUMTEX_ID, nTexGens);
}

void GDSetTexCoordGen(GXTexCoordID dst_coord, GXTexGenType func,
                      GXTexGenSrc src_param, u8 normalize, u32 postmtx)
{
	u32 form       = 0;
	u32 tgType     = 0;
	u32 proj       = 0;
	u32 row        = 5;
	u32 embossRow  = 0;
	u32 embossLit  = 0;

	switch (src_param) {
	case GX_TG_POS:
		row = 0;
		form = 1;
		break;
	case GX_TG_NRM:
		row = 1;
		form = 1;
		break;
	case GX_TG_BINRM:
		row = 3;
		form = 1;
		break;
	case GX_TG_TANGENT:
		row = 4;
		form = 1;
		break;
	case GX_TG_COLOR0:
	case GX_TG_COLOR1:
		row = 2;
		break;
	default:
		if (src_param >= GX_TG_TEX0 && src_param <= GX_TG_TEX7) {
			row = 5 + (src_param - GX_TG_TEX0);
		} else if (src_param >= GX_TG_TEXCOORD0 && src_param <= GX_TG_TEXCOORD6) {
			row = 5 + (src_param - GX_TG_TEXCOORD0);
		}
		break;
	}

	switch (func) {
	case GX_TG_MTX2x4:
		break;
	case GX_TG_MTX3x4:
		proj = 1;
		break;
	case GX_TG_BUMP0:
	case GX_TG_BUMP1:
	case GX_TG_BUMP2:
	case GX_TG_BUMP3:
	case GX_TG_BUMP4:
	case GX_TG_BUMP5:
	case GX_TG_BUMP6:
	case GX_TG_BUMP7:
		tgType = 1;
		embossLit = func - GX_TG_BUMP0;
		embossRow = src_param >= GX_TG_TEXCOORD0 ? src_param - GX_TG_TEXCOORD0 : 0;
		break;
	case GX_TG_SRTG:
		tgType = src_param == GX_TG_COLOR1 ? 3 : 2;
		break;
	default:
		break;
	}

	GDWriteXFCmd(dst_coord + XF_REG_TEX0_ID,
	             XF_REG_TEX(proj, form, tgType, row, embossRow, embossLit));
	GDWriteXFCmd(dst_coord + XF_REG_DUALTEX0_ID,
	             XF_REG_DUALTEX((postmtx - GX_PTTEXMTX0) & 0x3F, normalize));
}

void GDSetChanAmbColor(GXChannelID chan, GXColor color)
{
	GDWriteXFCmd((chan & 1) + XF_REG_AMBIENT0_ID,
	             (u32)color.r << 24 | (u32)color.g << 16 |
	                 (u32)color.b << 8 | color.a);
}
static u32 GDGetFloatBits(float value)
{
	union {
		float f;
		u32 u;
	} bits;

	bits.f = value;
	return bits.u;
}

static u32 GDConvertFloatToUnsigned(double value)
{
	if (!(value >= 0.0)) {
		return 0;
	}
	if (value >= 4294967296.0) {
		return 0xFFFFFFFF;
	}
	return (u32)value;
}

void GDSetFog(GXFogType type, float startz, float endz, float nearz,
              float farz, GXColor color)
{
	float A;
	float B;
	float C;
	float bm;
	float a;
	s32 be = 0;
	u32 bmant;
	u32 bshift;
	u32 ah;
	u32 ch;

	if (farz == nearz || endz == startz) {
		A = 0.0f;
		B = 0.5f;
		C = 0.0f;
	} else {
		A = (farz * nearz) / ((farz - nearz) * (endz - startz));
		B = farz / (farz - nearz);
		C = startz / (endz - startz);
	}

	bm = B;
	while (bm > 1.0f) {
		bm *= 0.5f;
		be++;
	}
	while (bm > 0.0f && bm < 0.5f) {
		bm *= 2.0f;
		be--;
	}

	a = A / (float)(1 << (be + 1 > 0 ? be + 1 : 0));
	if (be + 1 < 0) {
		a = A * (float)(1 << -(be + 1));
	}

	/* This is GX's unsigned conversion for the fog mantissa. All fog inputs
	 * used by the game are in range, where the C conversion is identical. */
	bmant = GDConvertFloatToUnsigned(8388638.0f * bm);
	bshift = (u32)(be + 1);
	ah = GDGetFloatBits(a);
	ch = GDGetFloatBits(C);

	GDWriteBPCmd(BP_FOG_UNK0(((ah >> 12) & 0x7FF) | ((ah >> 23) << 11) |
	                              ((ah >> 31) << 19), 0xEE));
	GDWriteBPCmd(BP_FOG_UNK1(bmant & 0xFFFFFF, 0xEF));
	GDWriteBPCmd(BP_FOG_UNK2(bshift & 31, 0xF0));
	GDWriteBPCmd(BP_FOG_UNK3(((ch >> 12) & 0x7FF) | ((ch >> 23) << 11) |
	                             ((ch >> 31) << 19), 0, type, 0xF1));
	GDWriteBPCmd(BP_FOG_COLOR(color.r, color.g, color.b, 0xF2));
}


void GDSetTevColor(GXTevRegID reg, GXColor color)
{
	GDWriteBPCmd(BP_TEV_COLOR_REG_RA(color.r, color.a, 0, 0xE0 + 2 * reg));
	GDWriteBPCmd(BP_TEV_COLOR_REG_BG(color.b, color.g, 0, 0xE1 + 2 * reg));
}
