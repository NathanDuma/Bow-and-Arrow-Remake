"""Annotated disassembly. Usage: disasm.py PROGRAM.EXE SEGMENT:START-END ..."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ne_load import NE
from capstone import Cs, CS_ARCH_X86, CS_MODE_16
ne = NE(sys.argv[1])
md = Cs(CS_ARCH_X86, CS_MODE_16)
for arg in sys.argv[2:]:
    seg, r = arg.split(':'); a, b = (int(x, 16) for x in r.split('-')); s = int(seg) - 1
    at = {o: t for _, _, chain, t in ne.relocs[s] for o in chain}
    print('---', arg)
    for i in md.disasm(bytes(ne.segs[s][a:b]), a):
        note = [str(at[o]) for o in range(i.address, i.address + i.size) if o in at]
        print(f'{i.address:04x} {i.mnemonic} {i.op_str} {" ".join(note)}')
