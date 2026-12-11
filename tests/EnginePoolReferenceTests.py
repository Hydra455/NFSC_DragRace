from pathlib import Path
import argparse
import re
import struct

parser=argparse.ArgumentParser(description='Offline check against a reference Carbon PE32 executable; never used at runtime.')
parser.add_argument('executable',type=Path)
parser.add_argument('--source-root',type=Path,default=Path(__file__).resolve().parents[1])
args=parser.parse_args()
data=args.executable.read_bytes()
u16=lambda offset:struct.unpack_from('<H',data,offset)[0]
u32=lambda offset:struct.unpack_from('<I',data,offset)[0]
assert data[:2]==b'MZ'
pe=u32(0x3C)
assert data[pe:pe+4]==b'PE\0\0' and u16(pe+4)==0x14C
optional=pe+24
assert u16(optional)==0x10B
image_base=u32(optional+28)
sections=optional+u16(pe+20)
def read(va,size):
    rva=va-image_base
    for n in range(u16(pe+6)):
        entry=sections+n*40
        raw_size=u32(entry+16)
        at=rva-u32(entry+12)
        if 0<=at and at+size<=raw_size:
            offset=u32(entry+20)+at
            result=data[offset:offset+size]
            assert len(result)==size
            return result
    raise AssertionError(f'Unmapped reference address {va:08X}')
def native_pool(va,target):
    code=read(va,10)
    assert code[0]==0xB9 and code[5]==0xE8
    assert va+10+struct.unpack_from('<i',code,6)[0]==target
    return struct.unpack_from('<I',code,1)[0]
allocation_pool=native_pool(0x7CCEF4,0x60BA70)
cleanup_pool=native_pool(0x7D3096,0x609E80)
assert read(0x7CCEF0,2)==b'\x6a\x60' and read(0x7D3093,2)==b'\x6a\x60'
assert allocation_pool==cleanup_pool
source=(args.source_root/'src/EngineSmoke.h').read_text()
match=re.search(r'constexpr std::uintptr_t PoolRva=(0x[0-9A-Fa-f]+);',source)
assert match,'Smoke pool must have a shared RVA constant'
pool_rva=int(match[1],16)
assert image_base+pool_rva==allocation_pool, 'Smoke pool differs from both native emitter call sites'
assert source.count('reinterpret_cast<void*>(gBase+PoolRva)')==2
# The native reset clears 64 DWORD heads starting at the pool base.
assert read(0x609D24,33)==bytes.fromhex('8d8620020000 b940000000 33ff 89b8e0fdffff 89b800ffffff 8938 83c004 49 75ec')
input_load=read(0x584128,6)
assert input_load[:2]==b'\x8b\x3d'
input_va=struct.unpack_from('<I',input_load,2)[0]
old_pool=allocation_pool-0x2000
assert old_pool<=input_va<old_pool+64*4
assert not allocation_pool<=input_va<allocation_pool+64*4
print(f'Native allocation/free pool {allocation_pool:08X}, RVA {pool_rva:06X} PASS')
print('Old pool reset overlaps frontend input pointer; corrected pool does not PASS')
