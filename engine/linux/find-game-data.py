#!/usr/bin/env python3
"""Find the user-owned GOTY data without altering it or guessing mod order."""
from pathlib import Path
import os, re, sys
if len(sys.argv)<3:
    raise SystemExit("usage: find-game-data.py PROFILE DIRECTORY [DIRECTORY ...]")
profile=Path(sys.argv[1]).resolve()
folders={}
for arg in sys.argv[2:]:
    root=Path(arg).expanduser().resolve()
    if not root.is_dir():
        raise SystemExit(f"Not a game directory: {root}")
    for base, subdirs, files in os.walk(root, followlinks=False):
        p=Path(base)
        subdirs[:]=sorted(d for d in subdirs if not d.startswith('.'))
        if len(p.relative_to(root).parts)>=4: subdirs.clear()
        names={f.casefold() for f in files}
        if 'startup.txt' in names or 'autoexec.cfg' in names or any(f.endswith('.rez') for f in names):
            folders[p]=names
if not folders:
    raise SystemExit("No GOTY data found. Supply the installed game directory or copied disc folders.")
# Never mix multiple installations, and ensure the baseline files are present.
for key in ('nolf.rez','nolf2.rez','nolfgoty.rez','startup.txt','autoexec.cfg'):
    owners=[p for p,names in folders.items() if key in names]
    if len(owners)>1:
        raise SystemExit(f"Multiple copies of {key}; select one installation: {owners}")
all_files=set().union(*folders.values())
missing=[f for f in ('nolf.rez','nolf2.rez','nolfgoty.rez','autoexec.cfg') if f not in all_files]
if missing:
    raise SystemExit("Required GOTY data missing: "+", ".join(missing))
startup=[p for p,names in folders.items() if 'startup.txt' in names]
dirs=sorted(folders,key=lambda p:(p not in startup,str(p)))
names=[]
needs_overlay=not startup
if startup:
    source=next(p for p in startup[0].iterdir() if p.name.casefold()=='startup.txt')
    # Preserve the engine's file order. Its parser expects lines beginning Rez;
    # normalise leading whitespace in a private overlay if needed.
    for line in source.read_text(encoding='latin1').splitlines():
        m=re.match(r'^\s*Rez\d+\s*=\s*"([^"]+)"',line,re.I)
        if m:
            names.append(m.group(1))
            if line[:1].isspace(): needs_overlay=True
    if names:
        essential={'nolf.rez','nolf2.rez','nolfgoty.rez'}
        missing=essential-{name.casefold() for name in names}
        if missing:
            raise SystemExit("startup.txt does not mount required GOTY archives: "+", ".join(sorted(missing)))
    else:
        needs_overlay=True
if not names:
    # Same standard GOTY archive list used by upstream's launcher.
    names=['nolf','nolf.rez','nolf2.rez','nolfdll.rez','nolfl.rez',
           'nolfu003.rez','nolfc001.rez','nolfc002.rez','nolfgoty.rez']
if needs_overlay:
    overlay=profile/'generated-startup'
    overlay.mkdir(parents=True,exist_ok=True)
    (overlay/'startup.txt').write_text('[Rez]\n'+''.join(f'Rez{i} = "{n}"\n' for i,n in enumerate(names)),encoding='latin1')
    dirs.insert(0,overlay)
if any(':' in str(p) for p in dirs):
    raise SystemExit("A game path contains a colon, which conflicts with NOLF_GAME_DIR syntax.")
value=':'.join(map(str,dirs))
if len(dirs)>16 or len(os.fsencode(value))>2047:
    raise SystemExit("Too many data directories or paths too long; specify the actual installation folders.")
print(value)
