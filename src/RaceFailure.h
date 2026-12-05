#pragma once
#include <algorithm>
#include <cmath>

namespace drag {
struct FailureVisual {
    float opacity{},scale{1.0f},offsetY{};
};

class RaceFailure {
    float displayedSeconds{};
    bool active{}, completed{}, rendered{};
public:
    void Start() { if (!completed) active=true; }
    bool Active() const { return active && !completed; }
    bool Completed() const { return completed; }
    FailureVisual Visual() const {
        if (!Active()) return {};
        const auto smooth=[](float value) {
            value=std::clamp(value,0.0f,1.0f);
            return value*value*(3.0f-2.0f*value);
        };
        const float entrance=smooth(displayedSeconds/0.3f);
        const float exit=smooth((displayedSeconds-2.55f)/0.45f);
        return {entrance*(1.0f-exit),1.0f+0.12f*(1.0f-entrance),
            8.0f*(1.0f-entrance)};
    }
    void Rendered() { if (Active()) rendered=true; }
    bool Update(float step,bool visible) {
        if (!Active()) return false;
        if (rendered && visible && std::isfinite(step) && step>0.0f)
            displayedSeconds+=std::min(step,0.25f);
        rendered=false;
        if (displayedSeconds<3.0f) return false;
        completed=true;
        active=false;
        return true;
    }
};
}
