from pathlib import Path
import math
import re
import struct
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
source=(root/'src/NativeDragHud.h').read_text()
runtime=(root/'src/Runtime.cpp').read_text()
fng=(root/'DragHUD/HUD_Drag.fng').read_bytes()

def chunks(start,end):
    p=start
    while p+8<=end:
        tag,size=struct.unpack_from('<II',fng,p)
        assert p+8+size<=end
        if fng[p:p+4]==b'ObjD':
            q=p+8;fields={}
            while q<p+8+size:
                key=fng[q:q+2];length=struct.unpack_from('<H',fng,q+2)[0]
                assert q+4+length<=p+8+size
                fields[key]=fng[q+4:q+4+length];q+=4+length
            yield fields
        elif tag&0x80000000 or tag==0x30203:
            yield from chunks(p+8,p+8+size)
        p+=8+size

objects={struct.unpack('<I',v[b'Oh'])[0]:v for v in chunks(0,len(fng))}
required=[(0xC5D551B7,5),(0x6D5ECE44,1),(0x19C99185,1),(0x1A33CBB6,1),(0x1A33CBB5,1),(0x6D5FE871,1)]
for key,kind in required:
    assert struct.unpack('<I',objects[key][b'Ot'])[0]==kind
for key,_ in required[1:]:
    assert struct.unpack('<I',objects[key][b'PA'])[0]==0x286
assert 'visible(objects.speedbreaker,hasSpeedbreaker && unit(speedbreaker)>0.0f);' in source
assert 'visible(objects.speedbreakerIcon,hasSpeedbreaker);' in source
assert 'hasSpeedbreaker=get(dal,0x7D8,&speedbreaker,playerIndex,-1,-1);' in source
assert 'rotateMeter(objects.speedbreaker,speedbreaker,-48.0f,0.0f);' in source
capture=runtime[runtime.index('        auto induction=base+0x58;'):runtime.index('        if (!(gTickCount%4))')]
assert 'inductionTable[1]' in capture and 'inductionTable[3]' in capture
begin=source.index('    const auto turbo=drag::TurboGauge::Read(')
end=source.index('    const auto index=Field<int>(hud,0x34);',begin)
drive=source[begin:end]
harness=r'''
#include <cassert>
#include <cmath>
#include <limits>
#include <vector>
#include <cstdint>
#include <type_traits>
#include "TurboGauge.h"
#define __thiscall
using FloatFunction=float(*)(void*);
float gPlayerInductionPsi{};int gPlayerInductionType{};
void* expectedInterface{};int nativeType=2;float nativePressure=14.7f;int typeCalls{},pressureCalls{};
int GetType(void* p){assert(p==expectedInterface);++typeCalls;return nativeType;}
float GetPressure(void* p){assert(p==expectedInterface);++pressureCalls;return nativePressure;}
void Capture(std::uint8_t* base) { CAPTURE }
struct Snapshot { bool playerBound{},blown{};float inductionPsi{};int inductionType{}; };
struct Objects { void* turboGroup=reinterpret_cast<void*>(1);void* turboNeedle=reinterpret_cast<void*>(2);
    void* turboLines=reinterpret_cast<void*>(3);void* turboRedLow=reinterpret_cast<void*>(4);
    void* turboRedHigh=reinterpret_cast<void*>(5);void* turboBacking=reinterpret_cast<void*>(6); } objects;
using Color=void(*)(void*,unsigned);using Rotate=void(*)(void*,float);
std::vector<bool> states;float angle{};int rotations{};
void visible(void*,bool v){states.push_back(v);}
void SetColor(void*,unsigned){}
void SetRotation(void* object,float value){assert(object==objects.turboNeedle);angle=value;++rotations;}
template<class T>T Native(std::uintptr_t address){
    if constexpr(std::is_same_v<T,Color>){assert(address==0x570C90);return &SetColor;}
    else {static_assert(std::is_same_v<T,Rotate>);assert(address==0x5705A0);return &SetRotation;}
}
void Drive(const Snapshot& snapshot){ DRIVE }
int main(){
    alignas(void*) std::uint8_t engine[0x200]{};
    void* table[5]{};table[1]=reinterpret_cast<void*>(&GetType);table[3]=reinterpret_cast<void*>(&GetPressure);
    expectedInterface=engine+0x58;*reinterpret_cast<void***>(engine+0x58)=table;
    Capture(engine);assert(typeCalls==1 && pressureCalls==1 && gPlayerInductionType==2 && gPlayerInductionPsi==14.7f);
    Drive({true,false,gPlayerInductionPsi,gPlayerInductionType});
    assert(states.size()==6);for(bool v:states)assert(v);
    assert(rotations==1 && std::abs(angle+260.725f)<0.001f);
    states.clear();Drive({true,false,12.0f,0});for(bool v:states)assert(!v);assert(rotations==1);
    states.clear();Drive({false,false,12.0f,2});for(bool v:states)assert(!v);assert(rotations==1);
    Drive({true,true,24.0f,2});assert(angle==-235.0f);
    for(int type:{1,2}){
        auto idle=drag::TurboGauge::Read(true,type,false,0);assert(idle.visible && idle.angle==-235.0f);
        assert(drag::TurboGauge::Read(true,type,false,-99).angle==-200.0f);
        assert(drag::TurboGauge::Read(true,type,false,99).angle==-287.5f);
        assert(drag::TurboGauge::Read(true,type,false,std::numeric_limits<float>::quiet_NaN()).angle==-235.0f);
        assert(drag::TurboGauge::Read(true,type,false,std::numeric_limits<float>::infinity()).angle==-235.0f);
    }
    assert(!drag::TurboGauge::Read(true,99,false,10).visible);
    nativeType=0;nativePressure=0;Capture(engine);assert(gPlayerInductionType==0 && gPlayerInductionPsi==0);
}
'''.replace('CAPTURE',capture).replace('DRIVE',drive)
with tempfile.TemporaryDirectory() as temp:
    temp=Path(temp);cpp=temp/'turbo.cpp';exe=temp/'turbo';cpp.write_text(harness)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('PASS: six packaged turbo objects and parent links; native induction vtable sampling; compiled HUD visibility/rotation; vacuum/boost bounds; failed engine; invalid floats; no induction and stale player suppression')
