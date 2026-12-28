#!/usr/bin/env python3
"""Translate what the first pass left out, until nothing is missing: the
continue-points after emulated instructions, and referenced but undefined entries.

    complete.py libMyGame.so OBJECT_DIR heads.txt TOOLCHAIN_DIR
"""
import collections
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
lib, objects, heads, toolchain = [Path(x).resolve() for x in sys.argv[1:]]


def symbols(flag):
    out = subprocess.run(['nm', flag, *map(str, sorted(objects.glob('shard-*.o')))],
                         capture_output=True, text=True, check=True).stdout
    return {int(p[-1][4:], 16) for p in map(str.split, out.splitlines())
            if len(p) >= 2 and p[-1].startswith('sub_')}


def instructions():
    """Every instruction of the library as address -> shape (mnemonic and operand kinds)."""
    out = subprocess.run(['llvm-objdump-18', '-d', '--no-show-raw-insn', str(lib)],
                         capture_output=True, text=True, check=True).stdout
    shapes = {}
    for m in re.finditer(r'^ *([0-9a-f]+):\s+(\S+)[ \t]*([^<\n/]*)', out, re.M):
        operands = re.sub(r'#-?[0-9a-fx.]+', '#', m[3].strip())
        operands = re.sub(r'\[\d+\]', '[#]', operands)  # vector lane numbers
        shapes[0x80000000 + int(m[1], 16)] = m[2] + ' ' + re.sub(r'\b([wxbhsdqv])\d+', r'\1', operands)
    return shapes


shapes = instructions()
done = [int(p.name[6:]) for p in objects.parent.glob('extra-*')]
first = max(done, default=0) + 1
for round_ in range(first, first + 40):
    work = objects.parent / f'extra-{round_}'
    resume = objects.parent / 'resume.txt'
    subprocess.run([sys.executable, root / 'tools/resume_points.py', objects, heads, resume], check=True)
    wanted = {int(x, 16) for x in resume.read_text().split()} | symbols('--undefined-only')
    # One untranslated instruction of a shape means every one of that shape needs
    # an entry after it; adding them all now saves a round for each in a chain.
    hits = collections.Counter(shapes[x - 4] for x in map(lambda v: int(v, 16), resume.read_text().split()) if x - 4 in shapes)
    # Only floating-point and SIMD instructions seen repeatedly: a stray hit on
    # an ordinary load or branch must not mark every one of them.
    untranslated = {shape for shape, n in hits.items() if (n >= 8 or re.search(r'\[#\]', shape) and shape.startswith(('ld', 'st'))) and re.match(r'(?!ldr|str|ldp|stp)\S+ (\{ )?[vsdqbh]\b', shape)}
    if round_ == first:
        untranslated_total = sum(1 for shape in shapes.values() if shape in untranslated)
        print(f'{len(untranslated)} instruction shapes, {untranslated_total} occurrences', flush=True)
    wanted |= {x + 4 for x, shape in shapes.items() if shape in untranslated and x + 4 in shapes}
    listed = {int(x, 16) for x in heads.read_text().split()}
    missing = sorted((wanted | listed) - symbols('--defined-only'))
    if not missing:
        print('complete')
        break
    print(f'round {round_}: {len(missing)} entries to add', flush=True)
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir()
    (work / 'heads.txt').write_text(''.join(f'{x:x}\n' for x in missing))
    known = {int(x, 16) for x in heads.read_text().split()}
    (work / 'bounds.txt').write_text(''.join(f'{x:#x}\n' for x in sorted(known | wanted)))
    subprocess.run([sys.executable, root / 'recompiler/lift_all.py', '--lib', lib, '--bias', '0x80000000',
                    '--heads', work / 'heads.txt', '--trace-boundaries', work / 'bounds.txt', '--entry-only',
                    '--toolchain', toolchain, '--poll', toolchain / 'poll-instrument',
                    '--target', 'x86_64-linux-gnu', '--out', work, '--jobs', str(os.cpu_count())], check=True)
    for obj in work.glob('shard-*.o'):
        shutil.copyfile(obj, objects / f'shard-extra{round_}-{obj.stem[6:]}.o')
else:
    raise SystemExit('still incomplete after 40 rounds')
