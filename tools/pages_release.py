#!/usr/bin/env python3
"""Produce a signed, complete static site ZIP for Cloudflare Pages Direct Upload.
Content packages are publisher-side only until the console content client exists.
"""
import argparse
import hashlib
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile
import zipfile
from updater_release import VERSION, openssl, public_key, publish, sign

MAX_ASSET = 25 * 1024 * 1024
ID = r'[a-z0-9][a-z0-9_-]{0,47}'
ALLOWED = {'.png', '.webp', '.jpg', '.jpeg', '.bin', '.cfg', '.txt', '.json', '.wav', '.ogg'}

def content_info(package):
    if not 1 <= package.stat().st_size <= MAX_ASSET:
        raise ValueError('Content ZIP exceeds Pages 25 MiB asset limit')
    with zipfile.ZipFile(package) as z:
        seen = set(); total = 0
        for f in z.infolist():
            name = f.filename
            if (not re.fullmatch(r'[A-Za-z0-9_./-]+',name) or name.startswith('/') or
                    any(v in ('','.','..') for v in name.rstrip('/').split('/')) or
                    len(name)>180 or stat.S_ISLNK(f.external_attr >> 16) or f.flag_bits & 1):
                raise ValueError('Unsafe or encrypted ZIP entry: '+name)
            if f.is_dir(): continue
            if Path(name).suffix.lower() not in ALLOWED or name.lower() in seen:
                raise ValueError('Unsupported or duplicate content file: '+name)
            seen.add(name.lower()); total += f.file_size
            if len(seen)>512 or total>64*1024*1024: raise ValueError('Unpacked content exceeds bounds')
        if not seen or z.testzip() is not None: raise ValueError('Empty or damaged content ZIP')
    data=package.read_bytes(); return len(data),hashlib.sha256(data).hexdigest()

def publish_content(site, kind, ident, version, package, private, public):
    if kind not in ('wallpaper','expansion','dlc') or not re.fullmatch(ID,ident) or not re.fullmatch(VERSION,version):
        raise ValueError('Invalid content kind, ID or six-part version')
    size,digest=content_info(package)
    body=(f'SLCONTENT1\nkind={kind}\nid={ident}\nversion={version}\nsize={size}\nsha256={digest}\n').encode('ascii')
    public_key(public); sig=sign(private,body)
    if len(sig) not in (256,384,512): raise ValueError('Expected RSA signature')
    with tempfile.TemporaryDirectory() as td:
        sigfile=Path(td)/'signature';sigfile.write_bytes(sig)
        openssl('dgst','-sha256','-verify',public,'-signature',sigfile,data=body)
    folder=site/'content'/kind/ident; folder.mkdir(parents=True,exist_ok=True)
    dest=folder/(version+'.zip'); manifest=folder/'latest.slc'
    if dest.exists(): raise ValueError('Content version already exists')
    if manifest.exists():
        old=re.search(rb'\nversion=('+VERSION.encode()+rb')\n',manifest.read_bytes())
        if not old or tuple(map(int,version.split('.'))) <= tuple(map(int,old[1].decode().split('.'))): raise ValueError('Content version must increase')
    with tempfile.TemporaryDirectory(dir=folder) as td:
        image=Path(td)/'package';shutil.copyfile(package,image)
        if content_info(image)!=(size,digest): raise ValueError('Content changed during copy')
        m=Path(td)/'manifest';m.write_bytes(body+b'signature='+sig.hex().encode()+b'\n')
        image.rename(dest);m.replace(manifest)
    return manifest

def bundle(site, output):
    if not site.is_dir(): raise ValueError('Public staging site is missing')
    allowed=re.compile(r'(?:updates/(?:beta|stable|test)/(?:latest\.slu|'+VERSION+r'\.3dsx|'+VERSION+r'--'+VERSION+r'\.(?:slp|sli))|content/(?:wallpaper|expansion|dlc)/'+ID+r'/(?:latest\.slc|'+VERSION+r'\.zip))')
    files=[]
    for p in sorted(site.rglob('*')):
        if p.is_symlink(): raise ValueError('Symlinks are not permitted in public staging')
        if p.is_dir(): continue
        rel=p.relative_to(site).as_posix()
        if not allowed.fullmatch(rel): raise ValueError('Unexpected staging file (refusing to expose it): '+rel)
        if p.stat().st_size>MAX_ASSET: raise ValueError('Pages asset exceeds 25 MiB: '+rel)
        files.append((p,rel))
    if not files or len(files)+3>1000: raise ValueError('Empty site or Pages 1,000-file limit exceeded')
    for p,rel in files:
        if p.name not in ('latest.slu','latest.slc'): continue
        match=re.search(rb'\nversion=('+VERSION.encode()+rb')\nsize=([0-9]+)\nsha256=([0-9a-f]{64})\n',p.read_bytes())
        if not match: raise ValueError('Malformed latest manifest: '+rel)
        asset=p.parent/(match[1].decode()+('.3dsx' if p.suffix=='.slu' else '.zip'))
        if not asset.is_file() or asset.stat().st_size!=int(match[2]) or hashlib.sha256(asset.read_bytes()).hexdigest()!=match[3].decode():
            raise ValueError('Latest manifest does not match its asset: '+rel)
    if output.resolve().is_relative_to(site.resolve()): raise ValueError('Place deployment ZIP outside the staging site')
    output.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as td:
        temp=Path(td)/'site.zip'
        with zipfile.ZipFile(temp,'w',zipfile.ZIP_DEFLATED) as z:
            for p,rel in files:z.write(p,rel)
            z.writestr('index.html','<!doctype html><meta charset="utf-8"><title>StereoLab releases</title><h1>StereoLab release files</h1>')
            z.writestr('404.html','<!doctype html><title>Not found</title>Not found')
            z.writestr('_headers','/updates/*\n  Cache-Control: no-cache\n  X-Content-Type-Options: nosniff\n/content/*\n  Cache-Control: no-cache\n')
        temp.replace(output)
    return output

def main():
    parser=argparse.ArgumentParser(description=__doc__);sub=parser.add_subparsers(dest='command',required=True)
    for cmd in ('software','content','bundle'):
        p=sub.add_parser(cmd);p.add_argument('--site',type=Path,required=True);p.add_argument('--zip',type=Path,required=True)
        if cmd!='bundle':
            p.add_argument('--version',required=True);p.add_argument('--private-key',type=Path,required=True);p.add_argument('--public-key',type=Path,required=True)
        if cmd=='software':p.add_argument('--image',type=Path,required=True);p.add_argument('--channel',choices=['beta','stable'],default='beta')
        if cmd=='software':p.add_argument('--required',action='store_true',help='Mark this release as required')
        if cmd=='content':p.add_argument('--kind',choices=['wallpaper','expansion','dlc'],required=True);p.add_argument('--id',required=True);p.add_argument('--package',type=Path,required=True)
    a=parser.parse_args()
    try:
        if a.command=='software':
            if a.image.stat().st_size>MAX_ASSET: raise ValueError('3DSX exceeds Pages 25 MiB asset limit')
            publish(a.version,a.image,a.private_key,a.public_key,a.site,a.channel,a.required)
        elif a.command=='content': publish_content(a.site,a.kind,a.id,a.version,a.package,a.private_key,a.public_key)
        print(bundle(a.site,a.zip))
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as e: parser.exit(1,f'{e}\n')
if __name__=='__main__':main()
