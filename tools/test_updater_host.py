#!/usr/bin/env python3
"""Compile production C parser and test offline RSA release tooling with temporary keys."""
from pathlib import Path
import subprocess
import tempfile
from updater_release import configure, publish, verify
ROOT=Path(__file__).resolve().parents[1]

def run(*args, **kw):
    return subprocess.run(list(map(str,args)),check=True,**kw)

with tempfile.TemporaryDirectory() as tmp:
    t=Path(tmp); key=t/'private.pem'; pub=t/'public.pem'; other=t/'other.pem'; otherpub=t/'otherpub.pem'
    for k,p in [(key,pub),(other,otherpub)]:
        run('openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',k,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        run('openssl','pkey','-in',k,'-pubout','-out',p)
    image=t/'test.3dsx';image.write_bytes(b'3DSX'+bytes(range(256))*4)
    header=t/'trust.h';configure(pub,'https://example.com/releases','beta',header)
    assert 'PRIVATE KEY' not in header.read_text() and 'PUBLIC KEY' in header.read_text()
    manifest=publish('1.5.9.3.35.92',image,key,pub,t,'beta'); assert verify(manifest,image,pub)=='1.5.9.3.35.92'
    source=t/'parse.c';source.write_text(r'''
#include <stdio.h>
#include "slupdate_manifest.h"
int main(int argc,char **argv){
    if(argc!=2)return 2;
    FILE*f=fopen(argv[1],"rb");if(!f)return 2;
    char b[2049];size_t n=fread(b,1,sizeof b,f);fclose(f);SLUManifest m;
    if(!slu_parse(b,n,&m))return 1;
    if(strcmp(m.channel,"beta"))return 1;
    if(slu_newer(&m,"1.5.9.3.35.91")!=1||slu_newer(&m,"1.5.9.3.35.92")!=0||slu_newer(&m,"1.5.9.3.35.100")!=0||slu_newer(&m,"bad")!=-1)return 3;
    return 0;
}
''')
    exe=t/'parse';run('cc','-std=c99','-Wall','-Wextra','-Werror','-I',ROOT/'source',source,'-o',exe);run(exe,manifest)
    orig=manifest.read_bytes();bad=t/'bad';
    for data in [orig+b'x',orig[:-1],orig.replace(b'35.92',b'35.092'),orig.replace(b'size=1028',b'size=42949672960'),orig.replace(b'version=',b'url='),orig.replace(b'channel=beta',b'channel=invalid'),orig.replace(b'sha256=',b'sha256=zz'),orig.replace(b'35.92',b'35/92')]:
        bad.write_bytes(data);assert subprocess.run([exe,bad]).returncode==1
    # A valid-looking changed signature, wrong key, wrong image must all fail cryptographic verification.
    bad.write_bytes(orig[:-3]+(b'00' if orig[-3:-1]!=b'00' else b'01')+b'\n')
    wrong=t/'wrong.3dsx';wrong.write_bytes(image.read_bytes()[:-1]+b'x')
    cross=t/'cross';cross.write_bytes(orig.replace(b'channel=beta',b'channel=stable'))
    for m,i,p in [(bad,image,pub),(manifest,image,otherpub),(manifest,wrong,pub),(cross,image,pub)]:
        try: verify(m,i,p)
        except (ValueError,subprocess.CalledProcessError):pass
        else: raise AssertionError('Accepted invalid release')
    try: publish('1.5.9.3.35.91',image,key,pub,t,'beta')
    except ValueError: pass
    else: raise AssertionError('Accepted downgrade')
print('Updater parser, signing, verification, tamper rejection and downgrade tests passed')
