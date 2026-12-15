#pragma once
#include <algorithm>
#include <cmath>

namespace drag {
struct TurboGauge {
    bool visible{};
    float psi{},angle{-235.0f};
    static TurboGauge Read(bool bound,int inductionType,bool blown,float pressure) {
        if (!bound || (inductionType!=1 && inductionType!=2)) return {};
        const float psi=blown || !std::isfinite(pressure) ? 0.0f :
            std::clamp(pressure,-20.0f,30.0f);
        return {true,psi,-200.0f-(psi+20.0f)*(70.0f/40.0f)};
    }
};
}
