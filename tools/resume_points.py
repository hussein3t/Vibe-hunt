#!/usr/bin/env python3
"""List where execution resumes after an instruction the lifter cannot translate.

Translated code then calls __remill_error with the next instruction's address,
and the runtime emulates the instruction and continues there, so that address
needs its own entry. Scans the objects for those calls. An extra address only
becomes an extra entry.

    resume_points.py OBJECT_DIR heads.txt out.txt
"""
import collections
import re
import subprocess
import sys
from pathlib import Path

objects, heads, out = sys.argv[1:]
known = {int(x, 16) for x in Path(heads).read_text().split()}
found, unread = set(), 0
for path in sorted(Path(objects).glob('shard-*.o')):
    text = subprocess.run(['llvm-objdump-18', '-dr', '--no-show-raw-insn', str(path)],
                          capture_output=True, text=True, check=True).stdout
    window = collections.deque(maxlen=60)
    function = 0
    for line in text.splitlines():
        start = re.match(r'[0-9a-f]+ <sub_([0-9a-f]+)>:', line)
        if start:
            function = int(start[1], 16)
            window.clear()
        if '__remill_error' in line and 'R_X86_64' in line:
            # The address is the function's entry plus a constant, stored to State::pc (+0x420).
            register = offset = None
            for earlier in reversed(window):
                if register is None:
                    store = re.search(r'movq\s+(%\w+), 0x420\(', earlier)
                    register = store and store[1]
                    continue
                add = re.search(r'(?:addq\s+\$0x([0-9a-f]+), |leaq\s+0x([0-9a-f]+)\(%\w+\), )' + register + r'$', earlier.split('#')[0].strip())
                if add:
                    offset = int(add[1] or add[2], 16)
                    break
            if offset is None:
                unread += 1
            else:
                found.add(function + offset)
        window.append(line)
new = sorted(found - known)
Path(out).write_text(''.join(f'{x:x}\n' for x in new))
print(len(new), 'resume points,', unread, 'calls not understood')
