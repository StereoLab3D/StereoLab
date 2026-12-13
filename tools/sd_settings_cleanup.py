#!/usr/bin/env python3
"""Read-only by default; optionally archive known redundant files after a verified upgrade.
Run against a copy or the mounted /3ds/StereoLab directory, never the SD root.
"""
import argparse, shutil, datetime
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__);p.add_argument('root',type=Path);p.add_argument('--archive',action='store_true',help='move only eligible files to a timestamped backup folder');a=p.parse_args()
r=a.root;settings=r/'data/settings'
if not settings.is_dir():p.error('expected StereoLab directory containing data/settings')
legacy=['biomes_settings.txt']+[f'biomes_v{v}_settings.txt' for v in (30,31,32,34,343,345,346,347,348,349,351)]
items=[]
pack=settings/'biomes.cfg'
if pack.is_file():
 lines=pack.read_text(encoding='ascii',errors='replace').splitlines()
 if lines and lines[0]=='SLBIOMEPACK1' and lines[-1]=='@SLEND' and all(lines.count('@SLSECTION '+name)==1 for name in legacy):items.extend(settings/name for name in legacy)
 else:print('Biome bundle incomplete; retaining legacy biome files.')
else:print('No biome bundle yet; retaining legacy biome files.')
scene=settings/'social_scene.cfg'
try:
 tag,*vals=scene.read_text().split();vals=list(map(int,vals));bounds=[(0,32),(0,100),(1,4),(1,4),(0,100),(0,1)]
 if tag=='SLSCENE1' and len(vals)==6 and all(lo<=v<=hi for v,(lo,hi) in zip(vals,bounds)):items.extend(settings/n for n in ('social_scene.txt','social_autoload.txt'))
except (OSError,ValueError):pass
items.extend([settings/'gallery_priority_v1.cfg',r/'data/gallery/date_accent_v1.tsv'])
items=[f for f in items if f.is_file()]
print('Archive candidates (only after confirming current settings on hardware):')
for f in items:print(f'  {f.relative_to(r)} ({f.stat().st_size} bytes)')
print(f'{len(items)} files, {sum(f.stat().st_size for f in items)} bytes. No caches, presets, account records or exports touched.')
if not a.archive:print('Dry run; nothing changed.');raise SystemExit(0)
if not items:raise SystemExit(0)
backup=r/'settings-backups'/datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f');backup.mkdir(parents=True)
for f in items:
 dest=backup/f.relative_to(r);dest.parent.mkdir(parents=True,exist_ok=True);shutil.move(str(f),str(dest))
print('Archived to',backup,'; restore original relative paths before using older builds.')
