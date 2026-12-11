import pathlib
import subprocess
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
source = (root / 'src/NativeDragHud.h').read_text()
loading = (root / 'src/RaceLoading.h').read_text()


def block_after(marker, text=source):
    start = text.index('{', text.index(marker))
    depth = 1
    end = start + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


release = block_after('void ReleaseFinishedHud()')
queue = block_after('if (engineFailure.Update(step,IsVisible()))')
process = block_after('bool ProcessPendingResults(void* object)')
post_hook = block_after('void __cdecl PostRaceHook()')
camera_hook = block_after('void __cdecl RaceOverCameraHook()')
status_prefix = block_after('void __fastcall StatusUpdateHook(', loading).split('    if (!musicFallbackPending')[0]
harness = r'''
#include <array>
#include <cassert>
#include <cstdint>
#include <vector>
#define __thiscall
#define __cdecl
using LONG=int;
std::vector<int> events;
bool retiring{},pushed=true,hasRacer=true,paused{},finished{};
bool pendingResults{},dispatchingResults{},failureCameraApplied{};
unsigned hudUpdateDepth{};
int pendingResultsLaunch=-1,pendingResultsGeneration=-1;
int confirmedLaunch=1,finishedLaunch=-1,finishedGeneration=-1,gLatchCount=7,attemptedRace=1;
namespace loading {
int launchSerial=1;
bool IsAuthoredDrag(void* parameters) { return parameters==reinterpret_cast<void*>(55); }
}
int Load(int value) { return value; }
std::vector<std::uint8_t> memory(0x700000),raceStatus(0x7000);
std::uintptr_t gBase=reinterpret_cast<std::uintptr_t>(memory.data());
constexpr std::uintptr_t FengRva=0x100,RaceStatusRva=0x698284,RaceParametersOffset=0x6A1C;
void* fengValue=reinterpret_cast<void*>(123);
template<class T>T& Field(void* object,std::size_t offset) { return *reinterpret_cast<T*>(static_cast<std::uint8_t*>(object)+offset); }
namespace result_watch {
enum class Phase { SmokeCleanup,RacerFailure,StopTimer,StopRacing,HudRelease,Camera,Results,Returned };
bool armed{};
void Arm() { armed=true; }
void Disarm() { armed=false; }
void Mark(Phase) {}
}
namespace result_input { unsigned armed{};void ArmRecovery() { ++armed; }void ServiceRaceUpdate() {} }
namespace engine_smoke {
void BeginResults() { assert(!hudUpdateDepth);if (!retiring) events.push_back(1);retiring=true; }
}
struct Failure {
    bool complete{};
    bool Update(float,bool) { return complete; }
    bool Completed() { return complete; }
} engineFailure;
bool IsVisible() { return true; }
bool RaceFinished() { return finished; }
bool HoldEngineFailure() { return false; }
bool ProcessPendingResults(void*);
void PostRaceHook();void RaceOverCameraHook();
void ResetPackage(void* feng) { assert(retiring && feng==fengValue);events.push_back(6);pushed=false; }
void* LocalPlayerSimable() { return reinterpret_cast<void*>(10); }
void* Racer(void*,void*) { return hasRacer ? reinterpret_cast<void*>(11) : nullptr; }
void Blow(void*) { assert(retiring && dispatchingResults);events.push_back(2);PostRaceHook();RaceOverCameraHook(); }
void Stop(void*) { assert(retiring);events.push_back(3); }
void Racing(void*,bool value) { assert(retiring && !value);events.push_back(4); }
bool Paused() { return paused; }
template<class T>T Native(std::uintptr_t address) {
    if (address==0x629670) return reinterpret_cast<T>(&Racer);
    if (address==0x643F80) return reinterpret_cast<T>(&Blow);
    if (address==0x624F30) return reinterpret_cast<T>(&Stop);
    if (address==0x4A62E0) return reinterpret_cast<T>(&Paused);
    assert(address==0x64A6C0);return reinterpret_cast<T>(&Racing);
}
void originalRaceOverCamera() { assert(retiring && !pushed && dispatchingResults);events.push_back(5); }
void originalPostRace() {
    assert(retiring && failureCameraApplied && dispatchingResults);
    events.push_back(7);assert(!ProcessPendingResults(raceStatus.data()));
}
void ReleaseFinishedHud()
''' + release + '\nvoid PostRaceHook()\n' + post_hook + '\nvoid RaceOverCameraHook()\n' + camera_hook + r'''
void HudTick() {
    float step=0.02f;
    const auto launch=loading::launchSerial,generation=gLatchCount;
    if (engineFailure.Update(step,IsVisible()))
''' + queue + '\n}\nbool ProcessPendingResults(void* object)\n' + process + r'''
namespace native_drag_hud { bool ProcessPendingResults(void* object) { return ::ProcessPendingResults(object); } }
void originalStatusUpdate(void*,float) { events.push_back(0); }
void StatusTick(void* object,float elapsed)
''' + status_prefix + r'''
}
void Reset() {
    events.clear();retiring=false;pushed=true;hasRacer=true;paused=finished=false;
    pendingResults=dispatchingResults=failureCameraApplied=false;hudUpdateDepth=0;
    confirmedLaunch=loading::launchSerial;engineFailure.complete=true;
    Field<void*>(memory.data(),FengRva)=fengValue;
    Field<void*>(memory.data(),RaceStatusRva)=raceStatus.data();
    Field<int>(memory.data(),0x699BBC)=6;
    Field<void*>(raceStatus.data(),RaceParametersOffset)=reinterpret_cast<void*>(55);
}
int main() {
    Reset();engineFailure.complete=false;HudTick();assert(events.empty() && !pendingResults);
    engineFailure.complete=true;hudUpdateDepth=1;HudTick();
    assert(events.empty() && pendingResults && result_watch::armed);
    PostRaceHook();RaceOverCameraHook();assert(events.empty());
    StatusTick(raceStatus.data(),0.02f);assert((events==std::vector<int>{0}) && pendingResults);
    events.clear();hudUpdateDepth=0;StatusTick(raceStatus.data(),0.02f);
    assert((events==std::vector<int>{0,1,2,3,4,6,5,7}));
    assert(!pendingResults && !dispatchingResults && finishedLaunch==1 && finishedGeneration==7 && result_input::armed==1);
    events.clear();StatusTick(raceStatus.data(),0.02f);assert((events==std::vector<int>{0}));
    Reset();HudTick();++loading::launchSerial;StatusTick(raceStatus.data(),0.02f);
    assert(!pendingResults && !retiring && !result_watch::armed && (events==std::vector<int>{0}));
    Reset();HudTick();++gLatchCount;StatusTick(raceStatus.data(),0.02f);
    assert(!pendingResults && !retiring && !result_watch::armed && (events==std::vector<int>{0}));
    Reset();HudTick();paused=true;StatusTick(raceStatus.data(),0.02f);
    assert(pendingResults && !retiring && (events==std::vector<int>{0}));
    paused=false;events.clear();StatusTick(raceStatus.data(),0.02f);
    assert((events==std::vector<int>{0,1,2,3,4,6,5,7}));
    Reset();HudTick();hasRacer=false;StatusTick(raceStatus.data(),0.02f);
    assert(!pendingResults && !retiring && !engineFailure.complete && !result_watch::armed);
    Reset();HudTick();StatusTick(reinterpret_cast<void*>(1),0.02f);assert(pendingResults && !retiring);
    events.clear();finished=true;StatusTick(raceStatus.data(),0.02f);
    assert(!pendingResults && !retiring && !result_watch::armed && (events==std::vector<int>{0}));
}
'''
with tempfile.TemporaryDirectory() as directory:
    cpp = pathlib.Path(directory) / 'smoke_results.cpp'
    executable = pathlib.Path(directory) / 'smoke_results'
    cpp.write_text(harness)
    subprocess.run(['g++', '-std=c++17', '-O2', str(cpp), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
print('Deferred HUD results, race-update dispatch, hook reentry, pause and stale-launch cancellation PASS')
