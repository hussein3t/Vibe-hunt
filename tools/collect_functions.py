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
    text = elf.get_section_by_name('.text')
    lo, hi = text['sh_addr'], text['sh_addr'] + text['sh_size']
    heads = {s['st_value'] for s in elf.get_section_by_name('.dynsym').iter_symbols()
             if s['st_info']['type'] == 'STT_FUNC' and lo <= s['st_value'] < hi}
    heads |= {e['initial_location'] for e in elf.get_dwarf_info().EH_CFI_entries()
              if isinstance(e, FDE) and lo <= e['initial_location'] < hi}
with open(a.out, 'w') as out:
    out.writelines(f'{v + a.bias:x}\n' for v in sorted(heads))
print(len(heads), 'functions')
