#!/usr/bin/env python3
"""Correct case-only mismatches and Windows separators in Linux checkout.
No guesses for missing or ambiguous files; preserve original line endings."""
from pathlib import Path
import os, re, sys
root = Path(__file__).resolve().parents[2]
os.chdir(root)
# Same order as upstream's build_skeleton.sh (-iquote first for quotes).
q = [Path(p) for p in ('NOLF/Shared','NOLF/ObjectDLL','NOLF/ClientShellDLL')]
i = [Path(p) for p in ('engine/compat','engine/compat/include-shims','LT2/sdk/inc','LT2/lithshared/incs','LT2/lithshared/butemgr','LT2/lithshared/stdlith','LT2/lithshared/ltguimgr','LT2/lithshared/lithfontmgr','LT2/lithshared/lith','LT2/lithshared/cryptmgr','LT2/lithshared/mfcstub','LT2/lithshared/gamespy/gamespyclientmgr','engine/server','engine/shared','engine/skeleton','engine/generated','engine/kernel/io','engine/kernel/record','engine/kernel/res','engine/kernel/tex','engine/kernel/time','engine/render','engine/platform','engine/sound','engine/model','engine/kernel/console','engine/kernel/math','engine/world')]
def resolve(base, name):
    current = base
    parts = name.split('/')
    fixed = []
    for part in parts:
        if part in ('.','..'):
            current = current / part
            fixed.append(part)
            continue
        direct = current / part
        if direct.exists():
            current = direct
            fixed.append(part)
            continue
        try:
            matches = [p for p in current.iterdir() if p.name.casefold() == part.casefold()]
        except OSError:
            return None
        if len(matches) != 1:
            return None
        current = matches[0]
        fixed.append(current.name)
    return '/'.join(fixed) if current.is_file() else None
for p in Path('engine/compat/include-shims').iterdir():
    if p.is_symlink() and not p.exists():
        target = os.readlink(p)
        corrected = resolve(p.parent, target)
        if corrected:
            p.unlink()
            p.symlink_to(corrected)
            print('repaired shim:', p)
# Leave shipped shims in place. Correct only include spellings a Linux compiler
# cannot resolve. Quoted includes have source directory priority.
pattern = re.compile(rb'(^[ \t]*#[ \t]*include[ \t]*)(["<])([^">\r\n]+)([">])',re.M)
count = 0
for directory in ('NOLF','LT2','engine'):
    for path in Path(directory).rglob('*'):
        if path.is_symlink() or path.suffix.lower() not in ('.c','.cpp','.h','.hpp','.inl','.mm') or not path.is_file():
            continue
        data = path.read_bytes()
        def fix(m):
            name = m[3].decode('utf-8',errors='surrogateescape')
            dirs = ([path.parent]+q if m[2] == b'"' else [])+i
            if any((d/name).is_file() for d in dirs):
                return m[0]
            for d in dirs:
                correction = resolve(d,name.replace('\\','/'))
                if correction:
                    return m[1]+m[2]+correction.encode('utf-8',errors='surrogateescape')+m[4]
            return m[0]
        new = pattern.sub(fix,data)
        if new != data:
            path.write_bytes(new)
            count += 1
print(f'Updated include spelling in {count} files')
