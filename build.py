"""Generate the fixed WA2 menu data for the x86 plugin. No game files needed."""
from keystone import Ks, KS_ARCH_X86, KS_MODE_32
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent
VERSIONS = {
    "WA2.exe": "c395d93f74695d2bb7a4fb2fe30486a5d37715b4c30bf20451883569bba3990b",
    "WA2_chs.exe": "2f39343e7db7fc7e872687b1cef86d213d2e6902b22b36ef5517b7f6a115415f",
}
edits = {}
ks = Ks(KS_ARCH_X86, KS_MODE_32)
def emit(start, end, instructions):
    raw = bytes(ks.asm(instructions, addr=start)[0])
    if start + len(raw) > end:
        raise ValueError((hex(start),len(raw),end-start))
    if instructions.strip().splitlines()[-1].strip().startswith(('ret','jmp ')) or '; jmp ' in instructions:
        end=start+len(raw)
    for addr in range(start,end):
        assert addr not in edits
    edits.update(enumerate(raw.ljust(end-start, b"\x90"),start))

# The main menu initially scans timestamps with EDI and resets EBX at loop exit.
# The introductory chapter's independent scan is deliberately left alone.
emit(0x41d4f9,0x41d500,"mov ebx,1000")
emit(0x41d576,0x41d579,"cmp edi,ebx")
emit(0x41d5b7,0x41d5b8,".byte 99")
emit(0x41d5c7,0x41d5c8,".byte 99")
# 100..1000 use the existing unpadded branch. The native format is minimum width.
for addr in (0x41b0d1,0x41b369,0x41de25,0x41e098):
    emit(addr,addr+1,".byte 0x7c")

# The existing ten hit targets remain 10..19. The current page is absolute.
# Normalize the engine's synthetic refresh event to a local tab.
emit(0x41c242,0x41c24c,"call 0x41e2a0; add eax,10")
# Init allocates a native three-character numeric sprite once per tab.
# The game's usual sprite destructor owns the buffer. No new IDs or textures.
emit(0x41e232,0x41e26e,"""
    push 0x303030
    mov eax,esp
    push eax
    push 1
    push 4196
    push 348
    push esi
    call 0x4498e0
    add esp,24
    push edi
    mov edi,-1
    call 0x41c280
    pop edi
    jmp 0x41e2e7
""")
# Direct tab selection preserves the decade and the refresh flag in EAX.
emit(0x41e26e,0x41e2a0,"""
    push eax
    mov eax,[ecx*4+0xa3a450]
    mov dl,10
    div dl
    movzx esi,al
    imul esi,esi,10
    lea esi,[edi+esi-10]
    pop eax
    cmp [ecx*4+0xa3a450],esi
    ret
""")
emit(0x41e2a0,0x41e2b4,"""
    mov eax,[edx*4+0xa3a450]
    mov dl,10
    div dl
    movzx eax,ah
    ret
""")
emit(0x41c767,0x41c771,"call 0x41e26e")
# Preserve direction, stack cleanup and animation path for the two arrows.
# EAX = current page, ECX = save set. Secondary set still wraps at 10.
emit(0x41c69a,0x41c6c2,"""
    add eax,99
    push 1
    pop edx
    add esp,20
    mov [0x4c0070],edx
    mov dl,100
    test ecx,ecx
    jz wrap
    mov dl,10
wrap:
    div dl
    movzx esi,ah
    jmp 0x41c750
""")
emit(0x41c741,0x41c750,"inc eax; or edx,-1; jmp 0x41c6a0")
emit(0x41c750,0x41c763,"""
    mov eax,esi
    mov dl,10
    div dl
    movzx edi,ah
    add edi,10
    mov [esp+0x38],edi
    jmp 0x41c77e
""")

# Reuse the two original tab drawing blocks. ESI = sprite, EDI = hover.
# Write up to three digits plus NUL into the initial four-byte allocation.
# Preserve nonvolatile registers, x87 depth and all existing hit rectangles.
emit(0x41c271,0x41c280,"call 0x41c280; jmp 0x41c35a")
emit(0x41c280,0x41c35a,"""
    push ebx
    push ebp
    mov edx,[0xa3a4b0]
    mov eax,[edx*4+0xa3a450]
    cmp eax,99
    ja done
    lea ebx,[esi-1248]
    mov dl,10
    div dl
    movzx ebp,ah
    movzx eax,al
    imul eax,eax,10
    lea eax,[eax+ebx+1]
    mov edx,esi
    shl edx,8
    cmp byte ptr [edx+0xab3fcc],7
    jne done
    mov edx,[edx+0xab3fc8]
    test edx,edx
    jz done
    push eax
    push 0x4a2ed4
    push edx
    call dword ptr [0x4a1290]
    add esp,12
    imul ecx,ebx,64
    add ecx,644
    cmp eax,3
    jne aligned
    sub ecx,6
aligned:
    mov edx,0x42a40000
    mov eax,180
    cmp ebx,ebp
    je active
    lea ebp,[edi-10]
    cmp ebx,ebp
    jne draw
    mov edx,0x429e0000
    mov eax,232
    jmp draw
active:
    mov edx,0x42960000
    mov eax,255
draw:
    push eax
    push esi
    push 0x41800000
    push 0x41400000
    push 0
    push 0
    push edx
    push ecx
    fild dword ptr [esp]
    fstp dword ptr [esp]
    push esi
    call 0x4499c0
    add esp,28
    call 0x449d80
    add esp,8
done:
    pop ebp
    pop ebx
    ret
""")

# Keep four digits clear of the last thumbnail. All other positions are original.
for addr in (0x41b159,0x41b406,0x41deaf,0x41e113):
    emit(addr,addr+5,"call 0x41e2b4")
emit(0x41e2b4,0x41e2e7,"""
    cmp dword ptr [esp+4],1237
    jne position
    cmp dword ptr [0xa3a4b0],0
    jne position
    cmp dword ptr [0xa3a450],99
    jne position
    mov dword ptr [esp+8],0x4421c000
position:
    jmp 0x449a00
""")

def header():
    blocks = {}
    for va, value in sorted(edits.items()):
        assert 0x41b000 <= va < 0x41f000
        if va-1 not in edits:
            block=blocks[va]=bytearray()
        block.append(value)
    def array(b):
        return '{'+','.join('0x%02x'%x for x in b)+'}'
    lines=['// Auto-generated by build.py. Only new WA2 menu instructions.']
    for name,digest in VERSIONS.items():
        lines.append('static const BYTE '+name[:-4]+'_sha[] = '+array(bytes.fromhex(digest))+';')
    for a,b in blocks.items():
        lines.append('static const BYTE tab_%x[] = %s;'%(a,array(b)))
    lines.append('static const MenuPart changes[] = {')
    for a,b in blocks.items():
        lines.append('    {0x%x, tab_%x, sizeof(tab_%x)},'%(a-0x41b000,a,a))
    return '\n'.join(lines+['};',''])

if __name__ == '__main__':
    (ROOT/'menu.inc').write_bytes(header().encode('ascii'))
