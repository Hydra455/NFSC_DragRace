#include "../src/RaceFailure.h"
#include <cassert>
#include <limits>

int main() {
    drag::RaceFailure failure;
    assert(!failure.Update(1.0f,true));
    failure.Start();
    assert(failure.Visual().opacity==0.0f);
    assert(failure.Visual().scale>1.0f && failure.Visual().offsetY>0.0f);
    for (int i=0;i<40;++i) assert(!failure.Update(0.1f,true));
    for (int i=0;i<40;++i) {
        failure.Rendered();
        assert(!failure.Update(0.1f,false));
    }
    failure.Rendered();
    assert(!failure.Update(std::numeric_limits<float>::quiet_NaN(),true));
    failure.Rendered();
    assert(!failure.Update(-1.0f,true));
    for (int i=0;i<11;++i) {
        failure.Rendered();
        assert(!failure.Update(0.25f,true));
        const auto visual=failure.Visual();
        assert(visual.opacity>=0.0f && visual.opacity<=1.0f);
        if (i==1) assert(visual.opacity==1.0f && visual.scale==1.0f && visual.offsetY==0.0f);
        if (i==10) assert(visual.opacity<1.0f && visual.opacity>0.0f);
    }
    failure.Start();
    failure.Rendered();
    assert(failure.Update(0.25f,true));
    assert(failure.Completed() && !failure.Active());
    assert(failure.Visual().opacity==0.0f);
    failure.Start();
    failure.Rendered();
    assert(!failure.Update(0.25f,true));
    failure={};
    failure.Start();
    failure.Rendered();
    assert(!failure.Update(30.0f,true));
    assert(failure.Active() && !failure.Completed());
    failure={};
    assert(!failure.Active() && !failure.Completed());
}
