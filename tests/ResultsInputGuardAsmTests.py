import pathlib
import struct
import subprocess
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
source = (root / 'src/ResultsInputGuard.h').read_text()
body = source.split('__asm {', 1)[1].split('}', 1)[0]
assembly = '.intel_syntax noprefix\n.text\n.globl Hook\nHook:\n' + body + '''
NFSCDragInputReady: ret
.data
NFSCDragInputOriginalTail: .long 0x900000
NFSCDragInputTailExit: .long 0x900100
'''
with tempfile.TemporaryDirectory() as directory:
    directory = pathlib.Path(directory)
    asm, obj, elf = (directory / name for name in ('guard.s', 'guard.o', 'guard.elf'))
    asm.write_text(assembly)
    subprocess.run(['as', '--32', str(asm), '-o', str(obj)], check=True)
    subprocess.run(['ld', '-m', 'elf_i386', '-Ttext=0x401000', '-e', 'Hook', str(obj), '-o', str(elf)], check=True)
    data = elf.read_bytes()
    section_offset = struct.unpack_from('<I', data, 32)[0]
    section_size, section_count = struct.unpack_from('<HH', data, 46)
    image = {}
    for index in range(section_count):
        section = struct.unpack_from('<10I', data, section_offset + index * section_size)
        _, kind, flags, address, offset, size, *_ = section
        if flags & 2 and kind != 8:
            image.update({address + i: byte for i, byte in enumerate(data[offset:offset + size])})
    symbols = {}
    for line in subprocess.check_output(['nm', str(elf)], text=True).splitlines():
        address, _, name = line.split()
        symbols[name] = int(address, 16)

    for ready in (False, True):
        for seed in range(16):
            registers = [(0x12340000 + seed * 31 + i * 0x101) & 0xFFFFFFFF for i in range(8)]
            registers[4] = 0x800000
            original = registers[:]
            flags = original_flags = 0x202 | seed
            memory = image.copy()
            ip = symbols['Hook']

            def read(address, size):
                return bytes(memory[address + i] for i in range(size))

            def word(address):
                return struct.unpack('<I', read(address, 4))[0]

            def push(value):
                registers[4] -= 4
                memory.update({registers[4] + i: byte for i, byte in enumerate(struct.pack('<I', value))})

            def pop():
                value = word(registers[4])
                registers[4] += 4
                return value

            for _ in range(40):
                if ip in (0x900000, 0x900100):
                    break
                opcode = memory[ip]
                if opcode == 0x9C:
                    push(flags)
                    ip += 1
                elif opcode == 0x60:
                    saved = registers[:]
                    for value in saved:
                        push(value)
                    ip += 1
                elif opcode == 0x61:
                    for index in (7, 6, 5, 4, 3, 2, 1, 0):
                        value = pop()
                        if index != 4:
                            registers[index] = value
                    ip += 1
                elif opcode == 0x9D:
                    flags = pop()
                    ip += 1
                elif opcode == 0xE8:
                    next_ip = ip + 5
                    assert next_ip + struct.unpack('<i', read(ip + 1, 4))[0] == symbols['NFSCDragInputReady']
                    push(next_ip)
                    registers[0] = int(ready)
                    registers[1] = 0xDEADBEEF
                    registers[2] = 0x12345678
                    flags = 0
                    ip = pop()
                elif read(ip, 2) == b'\x84\xc0':
                    flags = (flags & ~0x40) | (0x40 if registers[0] & 0xFF == 0 else 0)
                    ip += 2
                elif opcode == 0x74:
                    displacement = struct.unpack('<b', read(ip + 1, 1))[0]
                    ip += 2 + (displacement if flags & 0x40 else 0)
                elif read(ip, 2) == b'\xff\x25':
                    ip = word(word(ip + 2))
                else:
                    raise AssertionError(f'Unsupported instruction at {ip:08x}: {opcode:02x}')
            assert ip == (0x900000 if ready else 0x900100)
            assert registers == original and flags == original_flags
print('Assembled x86 input-tail guard: both branches preserve registers, flags and stack PASS')
