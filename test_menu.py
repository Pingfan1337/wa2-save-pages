"""Exercise the actual x86 edits in a blank address space. No game data."""
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
from unicorn.x86_const import (UC_X86_REG_EAX as A, UC_X86_REG_ECX as C,
    UC_X86_REG_EDX as D, UC_X86_REG_ESI as S, UC_X86_REG_EDI as I,
    UC_X86_REG_ESP as SP, UC_X86_REG_EIP as IP, UC_X86_REG_EFLAGS as FLAGS)
from build import edits, header, ROOT

assert (ROOT/'menu.inc').read_bytes() == header().encode('ascii')
m = Uc(UC_ARCH_X86,UC_MODE_32)
for addr,size in [(0x400000,0xd0000),(0xa3a000,4096),(0x1000000,8192)]:
    m.mem_map(addr,size)
for va,byte in edits.items():
    m.mem_write(va,bytes([byte]))
stack = 0x1001000
def put(a,n):
    m.mem_write(a,n.to_bytes(4,"little"))
def run(start,end):
    m.emu_start(start,end,count=70)
    assert m.reg_read(IP)==end

for bank,limit in enumerate([100,10]):
    for page in range(limit):
        put(0xa3a450+4*bank,page)
        for start,step in [(0x41c69a,-1),(0x41c741,1)]:
            m.reg_write(SP,stack-20)
            m.reg_write(A,page)
            m.reg_write(C,bank)
            run(start,0x41c77e)
            expected=(page+step)%limit
            assert m.reg_read(S)==expected
            assert m.reg_read(I)==10+expected%10
            assert m.reg_read(SP)==stack
        m.reg_write(D,bank)
        run(0x41c242,0x41c24c)
        assert m.reg_read(A)==10+page%10
        for tab in range(10):
            m.reg_write(A,0)
            m.reg_write(C,bank)
            m.reg_write(I,tab+10)
            run(0x41c767,0x41c771)
            assert m.reg_read(S)==page//10*10+tab
            assert bool(m.reg_read(FLAGS)&64)==(page%10==tab)
            assert m.reg_read(SP)==stack and m.reg_read(A)==0
for page in range(100):
    put(0xa3a450,page)
    put(0xa3a4b0,0)
    for i in range(10):
        put(stack+4,1228+i)
        put(stack+8,0)
        run(0x41e2b4,0x449a00)
        assert bool(any(m.mem_read(stack+8,4)))==(page==99 and i==9)
print("PASS: 220 arrows, 110 refreshes, 1100 tab targets, 1000 slot positions")
