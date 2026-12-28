#!/usr/bin/env python3
"""List every function start in an ARM64 library (symbols plus unwind tables).

    collect_functions.py libMyGame.so heads.txt [--bias 0x80000000]
"""
import argparse

from elftools.dwarf.callframe import FDE
from elftools.elf.elffile import ELFFile

ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
ap.add_argument('lib')
ap.add_argument('out')
ap.add_argument('--bias', type=lambda s: int(s, 0), default=0x80000000)
a = ap.parse_args()
with open(a.lib, 'rb') as stream:
    elf = ELFFile(stream)
    # Every code section except the import stubs (libc++ keeps operator new in its own).
    code = [(s['sh_addr'], s['sh_addr'] + s['sh_size']) for s in elf.iter_sections()
            if s['sh_flags'] & 4 and s.name != '.plt']
    inside = lambda v: any(lo <= v < hi for lo, hi in code)
    heads = {s['st_value'] for s in elf.get_section_by_name('.dynsym').iter_symbols()
             if s['st_info']['type'] == 'STT_FUNC' and inside(s['st_value'])}
    heads |= {e['initial_location'] for e in elf.get_dwarf_info().EH_CFI_entries()
              if isinstance(e, FDE) and inside(e['initial_location'])}
with open(a.out, 'w') as out:
    out.writelines(f'{v + a.bias:x}\n' for v in sorted(heads))
print(len(heads), 'functions')
