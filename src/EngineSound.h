#pragma once
#include <mmsystem.h>
#include "Resource.h"

namespace engine_sound {
inline bool Play(HMODULE module) {
    if (!module) return false;
    return PlaySoundW(MAKEINTRESOURCEW(IDR_DRAG_ENGINE_BLOW),module,
        SND_RESOURCE | SND_ASYNC | SND_NODEFAULT | SND_NOSTOP)!=FALSE;
}
}
