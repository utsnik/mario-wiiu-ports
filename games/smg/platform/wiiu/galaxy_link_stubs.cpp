#include "Game/AreaObj/AreaForm.hpp"
#include "Game/MapObj/SimpleBreakableObj.hpp"
#include "Game/System/ErrorArchive.hpp"
#include "Game/Util/JMapInfo.hpp"
#include "JSystem/JAudio2/JASInstEffect.hpp"

#include <revolution/gd.h>

/* These bases are header-only in the decomp, but their virtual key functions
 * still need one owner when the full Galaxy archive is linked. */
void AreaForm::init(const JMapInfoIter&) {}
bool AreaForm::isInVolume(const TVec3f&) const { return false; }
void SimpleBreakableObjBase::control() {}
void JASInstEffect::effect(int, int, JASInstParam*) const {}

namespace JASystem { namespace AudioThread {
u32 getDSPSyncCount() { return 0; }
} }
