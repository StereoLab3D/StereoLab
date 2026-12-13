#!/usr/bin/env python3
"""Local release-owner helper. Nothing is automatically uploaded."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import zipfile
from updater_release import configure, image_info, publish, public_key, verify, VERSION
from pages_release import bundle, publish_content, MAX_ASSET

ROOT = Path(__file__).resolve().parents[1]
OWNER = Path.home() / 'StereoLab-release-owner'

def bootstrap(output):
    """Only public placeholder files, for creating the Pages project."""
    output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr('index.html', '<!doctype html><meta charset="utf-8"><title>StereoLab releases</title><h1>StereoLab releases</h1><p>Release host ready. No software published yet.</p>')
        z.writestr('404.html', '<!doctype html><title>Not found</title>Not found')
    return output

def source_version():
    match = re.search(r'^#define SL_VERSION "(' + VERSION + r')"$', (ROOT/'source/main.c').read_text(encoding='utf-8'), re.M)
    if not match:
        raise ValueError('Cannot find the source version in main.c')
    return match[1]

def paths(owner):
    return owner/'release-private.pem', owner/'release-public.pem', owner/'site', owner/'StereoLab-Pages-Deploy.zip', owner/'owner.json'

def settings(owner):
    private, public, site, output, cfg = paths(owner)
    if not (cfg.is_file() and private.is_file() and public.is_file()):
        raise ValueError('Run setup first, or restore your existing key and owner.json backup.')
    data = json.loads(cfg.read_text(encoding='utf-8'))
    return private, public, site, output, data['origin'], data['channel']

def setup(owner):
    owner.mkdir(parents=True, exist_ok=True)
    private, public, _, _, cfg = paths(owner)
    if cfg.exists():
        _, public, _, _, origin, channel = settings(owner)
        configure(public, origin, channel, ROOT/'source/slupdate_trust.h')
        print('Existing trust restored. No new key generated.');return
    origin = input('Production Pages URL (https://...pages.dev/): ').strip()
    channel = input('Channel [beta]: ').strip() or 'beta'
    # Validate the origin before generating a key. Never replace an existing key.
    if not re.fullmatch(r'https://[A-Za-z0-9.-]+(?::[0-9]+)?(?:/[A-Za-z0-9_-]+)*/?', origin) or channel not in ('beta','stable'):
        raise ValueError('Use the production HTTPS URL and beta or stable.')
    if public.exists() and not private.exists():
        raise ValueError('Private key missing; restore it from backup. Refusing key replacement.')
    if not private.exists() and '#define SLU_TRUST_PEM \"\"' not in (ROOT/'source/slupdate_trust.h').read_text(encoding='ascii'):
        raise ValueError('This source already has a trusted key. Restore the matching private/public keys into the owner folder instead of generating a replacement.')
    if not private.exists():
        print('Choose a strong PEM passphrase. OpenSSL prompts twice. Back up the key and passphrase separately.')
        with tempfile.TemporaryDirectory(dir=owner) as d:
            pending = Path(d)/'key.pem'
            subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:3072','-aes-256-cbc','-out',str(pending)],check=True)
            # Exclusive creation: never overwrite a key even on interrupted setup.
            with private.open('xb') as f:
                if os.name != 'nt': os.chmod(private,0o600)
                f.write(pending.read_bytes())
    # Derive public key again from the existing private key, with prompt.
    with tempfile.TemporaryDirectory(dir=owner) as d:
        pending = Path(d)/'pub.pem'
        subprocess.run(['openssl','pkey','-in',str(private),'-pubout','-out',str(pending)],check=True)
        if public.exists() and public.read_bytes()!=pending.read_bytes():
            raise ValueError('Stored public and private keys disagree; restore matching backups.')
        if not public.exists(): public.write_bytes(pending.read_bytes())
    configure(public,origin,channel,ROOT/'source/slupdate_trust.h')
    cfg.write_text(json.dumps({'origin':origin.rstrip('/')+'/', 'channel':channel},indent=2)+'\n',encoding='utf-8')
    print('Configured:',ROOT/'source/slupdate_trust.h')
    print('Back up this entire private owner folder; only upload the deployment ZIP:',owner)

def check_build(owner, image):
    """Check public trust and compiled markers before signing, with actionable errors."""
    _, public, _, _, origin, channel = settings(owner)
    origin = origin.rstrip('/') + '/'
    pem = public_key(public)
    header = (ROOT/'source/slupdate_trust.h').read_text(encoding='ascii')
    expected = {'SLU_ORIGIN': origin, 'SLU_CHANNEL': channel, 'SLU_TRUST_PEM': pem}
    for name, value in expected.items():
        match = re.search(r'^#define '+name+r' (.*)$', header, re.M)
        try:
            actual = json.loads(match[1]) if match else None
        except ValueError:
            actual = None
        if actual != value:
            raise ValueError(f'Source {name} does not match the release owner. Run setup to restore the existing trust, then rebuild.')
    version = source_version()
    size, _ = image_info(image)
    if size > MAX_ASSET:
        raise ValueError('Binary exceeds the 25 MiB Pages file limit.')
    binary = image.read_bytes()
    # These markers are a stale-build guard, not a substitute for verification.
    missing = [label for label, value in [('version '+version, version), ('release origin '+origin, origin), ('trusted public key', pem)] if value.encode('ascii')+b'\0' not in binary]
    if missing:
        raise ValueError('Compiled binary is missing: '+', '.join(missing)+'. Source trust matches the owner; run make clean && make -j$(nproc) WARNINGS_AS_ERRORS=1 and check the output path.')
    return version, size

def retention(owner, apply=False):
    _,_,site,_,_,_=settings(owner)
    archive=owner/'archive'; obsolete=[]
    active=[f for f in site.rglob('*') if f.is_file()]
    print(f'Staging: {len(active)} files, {sum(f.stat().st_size for f in active):,} bytes before ZIP compression.')
    for folder in (site/'updates').glob('*'):
        latest=folder/'latest.slu'
        if not latest.is_file(): continue
        match=re.search(rb'\nversion=('+VERSION.encode()+rb')\n',latest.read_bytes())
        if not match: raise ValueError('Invalid release manifest '+str(latest))
        version=match[1].decode()
        for f in folder.iterdir():
            if f.is_symlink(): raise ValueError('Symlink in staging')
            if (f.suffix=='.3dsx' and re.fullmatch(VERSION,f.stem) and f.stem!=version) or (f.suffix in ('.slp','.sli') and re.fullmatch(VERSION+'--'+VERSION,f.stem) and f.stem.split('--')[1]!=version): obsolete.append(f)
    print(f'{len(obsolete)} obsolete software assets, {sum(f.stat().st_size for f in obsolete):,} bytes')
    for f in obsolete:
        dest=archive/f.relative_to(site);print(('Archive ' if apply else 'Would archive ')+str(f.relative_to(site)))
        if apply:
            dest.parent.mkdir(parents=True,exist_ok=True)
            if dest.exists():
                if dest.read_bytes()!=f.read_bytes(): raise ValueError('Archive conflict: '+str(dest))
                f.unlink()
            else: f.rename(dest)
    return obsolete

def software(owner, image, required, beta=False):
    private,public,site,output,_,channel=settings(owner)
    version, size = check_build(owner, image)
    print(f'Build verified: {version}, {size:,} bytes; release origin and public key match.')
    if required is None:
        default = 'r' if version == '1.6.0.0.0.0' else 'o'
        choice=input(f'Release type: optional [O], required [R], beta [B]? [{default.upper()}] ').strip().lower() or default
        if choice not in ('o','optional','r','required','b','beta'): raise ValueError('Choose O, R or B.')
        beta=choice in ('b','beta')
        required=choice in ('r','required')
    if beta:
        public_latest=site/'updates'/channel/'latest.slu'
        if not public_latest.is_file(): raise ValueError('Publish a public release first; older clients need the public manifest.')
        current=re.search(rb'\nversion=('+VERSION.encode()+rb')\n',public_latest.read_bytes())
        if not current or tuple(map(int,version.split('.')))<=tuple(map(int,current[1].decode().split('.'))): raise ValueError('Beta version must be newer than the public release.')
        channel='test'
    if input(f'Publish {version} ({"beta" if beta else "required" if required else "optional"}) to local {channel} staging? [y/N] ').strip().lower()!='y':
        print('Cancelled; no files published.');return
    publish(version,image,private,public,site,channel,required)
    retention(owner,True)
    print('Upload ONLY this ZIP:',bundle(site,output))

def promote(owner, required):
    private,public,site,output,_,channel=settings(owner)
    manifest=site/'updates/test/latest.slu'
    match=re.search(rb'\nversion=('+VERSION.encode()+rb')\n',manifest.read_bytes())
    if not match: raise ValueError('No valid beta release to promote')
    version=match[1].decode();image=manifest.parent/(version+'.3dsx')
    verify(manifest,image,public)
    if input(f'Promote signed beta {version} to public {channel}? [y/N] ').strip().lower()!='y': return
    publish(version,image,private,public,site,channel,required)
    retention(owner,True)
    print('Upload ONLY this ZIP:',bundle(site,output))

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--owner',type=Path,default=OWNER)
    sub=p.add_subparsers(dest='cmd',required=True)
    sub.add_parser('bootstrap');sub.add_parser('setup');sub.add_parser('bundle');sub.add_parser('inventory');pr=sub.add_parser('prune');pr.add_argument('--apply',action='store_true');pm=sub.add_parser('promote');pm.add_argument('--required',action='store_true')
    d=sub.add_parser('doctor',help='Check source and compiled release configuration without publishing');d.add_argument('--image',type=Path,default=ROOT/'StereoLab.3dsx')
    s=sub.add_parser('publish');s.add_argument('--image',type=Path,default=ROOT/'StereoLab.3dsx');g=s.add_mutually_exclusive_group();g.add_argument('--required',dest='required',action='store_true');g.add_argument('--optional',dest='required',action='store_false');g.add_argument('--beta',action='store_true');s.set_defaults(required=None)
    c=sub.add_parser('content');c.add_argument('--package',type=Path,required=True);c.add_argument('--kind',choices=['wallpaper','expansion','dlc'],required=True);c.add_argument('--id',required=True);c.add_argument('--version',required=True)
    a=p.parse_args()
    try:
        if a.cmd=='bootstrap': print(bootstrap(a.owner/'StereoLab-Pages-Bootstrap.zip'))
        elif a.cmd=='setup':setup(a.owner)
        elif a.cmd=='publish':software(a.owner,a.image,False if a.beta else a.required,a.beta)
        elif a.cmd=='promote':promote(a.owner,a.required)
        elif a.cmd in ('inventory','prune'):
            retention(a.owner,a.cmd=='prune' and a.apply)
            if a.cmd=='prune' and a.apply:
                _,_,site,output,_,_=settings(a.owner);print('Upload ONLY this ZIP:',bundle(site,output))
        elif a.cmd=='doctor':
            version,size=check_build(a.owner,a.image);print(f'Build markers OK: {version}, {size:,} bytes; release origin and public key match.')
        else:
            private,public,site,output,_,_=settings(a.owner)
            if a.cmd=='content':publish_content(site,a.kind,a.id,a.version,a.package,private,public)
            print('Upload ONLY this ZIP:',bundle(site,output))
    except (OSError,ValueError,KeyError,subprocess.CalledProcessError,zipfile.BadZipFile) as e:p.exit(1,f'{e}\n')
if __name__=='__main__':main()
