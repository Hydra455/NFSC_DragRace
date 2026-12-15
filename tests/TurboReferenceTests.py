from pathlib import Path
import argparse
import struct

parser=argparse.ArgumentParser(description='Offline verification of native induction layout and MW drag needle calibration; not used at runtime.')
parser.add_argument('carbon',type=Path)
parser.add_argument('most_wanted',type=Path)
a=parser.parse_args()

def reader(path):
    b=path.read_bytes();u16=lambda p:struct.unpack_from('<H',b,p)[0];u32=lambda p:struct.unpack_from('<I',b,p)[0]
    pe=u32(0x3c);assert b[:2]==b'MZ' and b[pe:pe+4]==b'PE\0\0' and u16(pe+4)==0x14c
    opt=pe+24;assert u16(opt)==0x10b
    base=u32(opt+28);start=opt+u16(pe+20)
    def read(va,n):
        rva=va-base
        for i in range(u16(pe+6)):
            h=start+i*40;off=rva-u32(h+12)
            if 0<=off and off+n<=u32(h+16):return b[u32(h+20)+off:u32(h+20)+off+n]
        raise AssertionError('Reference address not mapped')
    return read
c=reader(a.carbon);m=reader(a.most_wanted)
assert c(0x7056C3,7)==bytes.fromhex('c7465884599e00')
assert struct.unpack('<I',c(0x9E5984+4,4))[0]==0x6F1150
assert struct.unpack('<I',c(0x9E5984+12,4))[0]==0x6F1160
assert c(0x6F1160,4)==bytes.fromhex('d94134c3')
assert c(0x6F1150,6)==bytes.fromhex('81c1cc000000')
for addr,value in [(0x895084,-20),(0x8916cc,0.025),(0x89EF80,70),(0x8970CC,200)]:
    assert abs(struct.unpack('<f',m(addr,4))[0]-value)<1e-6
assert m(0x57BB6C,3)==bytes.fromhex('d9463c')
print('PASS: Carbon native drag-engine induction interface +0x58, virtual type/pressure slots, pressure getter; original MW drag needle constants')
