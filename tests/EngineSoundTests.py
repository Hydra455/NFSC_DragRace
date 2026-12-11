from pathlib import Path
import hashlib
import json
import re
import subprocess
import tempfile
import wave
import xml.etree.ElementTree as ET

root=Path(__file__).resolve().parents[1]
resource=root/'assets/EngineBlown.wav'
assert hashlib.sha256(resource.read_bytes()).hexdigest()=='c865e40004b4392ac53f53bd18ba24cd52d024839d78c90bb7529c174b611474'
with wave.open(str(resource),'rb') as wav:
    assert (wav.getnchannels(),wav.getframerate(),wav.getsampwidth(),wav.getnframes())==(2,44100,2,153876)
ns={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}
project=ET.parse(root/'NFSC_DragRace.vcxproj')
assert any(n.get('Include')=='NFSC_DragRace.rc' for n in project.findall('.//m:ResourceCompile',ns))
assert 'winmm.lib' in project.find('.//m:AdditionalDependencies',ns).text
rc=(root/'NFSC_DragRace.rc').read_text()
assert 'IDR_DRAG_ENGINE_BLOW WAVE "assets\\\\EngineBlown.wav"' in rc
source=(root/'src/NativeDragHud.h').read_text()
start=source.index('    if (blown) {',source.index('bool HoldEngineFailure()'))
end=source.index('\n    return engineFailure.Active();',start)
transition=source[start:end]
assert 'engine_sound::Play(gModule)' in transition
with tempfile.TemporaryDirectory() as temp:
    temp=Path(temp)
    (temp/'mmsystem.h').write_text('')
    harness=r'''
#include <cassert>
#include <cstdint>
using HMODULE=void*;
constexpr unsigned SND_ASYNC=1,SND_NODEFAULT=2,SND_NOSTOP=16,SND_RESOURCE=0x40004;
constexpr int FALSE=0;
#define MAKEINTRESOURCEW(id) reinterpret_cast<const wchar_t*>(static_cast<std::uintptr_t>(id))
int calls{};bool result=true;unsigned seenFlags{};const wchar_t* seenResource{};HMODULE seenModule{};
int PlaySoundW(const wchar_t* resource,HMODULE module,unsigned flags) {
    ++calls;seenFlags=flags;seenResource=resource;seenModule=module;return result;
}
#include "EngineSound.h"
#include "RaceFailure.h"
HMODULE gModule=reinterpret_cast<HMODULE>(1);
drag::RaceFailure engineFailure;
void service(bool blown) { TRANSITION }
int main() {
    service(false);assert(calls==0 && !engineFailure.Active());
    for(int i=0;i<120;++i)service(true);
    assert(calls==1 && engineFailure.Active());
    assert(seenModule==gModule && reinterpret_cast<std::uintptr_t>(seenResource)==201);
    assert(seenFlags==(SND_RESOURCE|SND_ASYNC|SND_NODEFAULT|SND_NOSTOP));
    for(int i=0;i<12;++i){engineFailure.Rendered();engineFailure.Update(0.25f,true);}
    assert(engineFailure.Completed());
    for(int i=0;i<120;++i)service(true);
    assert(calls==1);
    engineFailure={};service(true);assert(calls==2 && engineFailure.Active());
    engineFailure={};result=false;
    for(int i=0;i<120;++i)service(true);
    assert(calls==3 && engineFailure.Active());
    engineFailure={};gModule=nullptr;service(true);
    assert(calls==3 && engineFailure.Active());
}
'''.replace('TRANSITION',transition)
    cpp=temp/'sound.cpp';exe=temp/'sound-test';cpp.write_text(harness)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(temp),'-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: selected variant integrity; resource/link setup; compiled once-per-failure and replay tests; completed-failure suppression; failed playback and missing-module handling')
