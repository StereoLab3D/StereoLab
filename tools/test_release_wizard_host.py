#!/usr/bin/env python3
"""Ensure the publish preflight diagnoses stale version, origin and trust independently."""
import json
import subprocess
import tempfile
from pathlib import Path
import release_wizard as w
from updater_release import configure, public_key

def rejects(fn, text):
    try: fn()
    except ValueError as exc: assert text in str(exc), str(exc)
    else: raise AssertionError('Unexpected success')

with tempfile.TemporaryDirectory() as td:
    root=Path(td); w.ROOT=root; (root/'source').mkdir(); owner=root/'owner';owner.mkdir()
    private,public,_,_,cfg=w.paths(owner)
    subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(private)],check=True,stderr=subprocess.DEVNULL)
    subprocess.run(['openssl','pkey','-in',str(private),'-pubout','-out',str(public)],check=True)
    origin='https://example.pages.dev/';version='1.5.9.3.35.96';pem=public_key(public)
    cfg.write_text(json.dumps({'origin':origin,'channel':'beta'})); (root/'source/main.c').write_text(f'#define SL_VERSION "{version}"\n')
    header=root/'source/slupdate_trust.h';configure(public,origin,'beta',header)
    image=root/'StereoLab.3dsx'
    def write(v=version,o=origin,k=pem): image.write_bytes(b'3DSX'+b'X'*64+b'\0'+v.encode()+b'\0'+o.encode()+b'\0'+k.encode()+b'\0')
    write(); assert w.check_build(owner,image)==(version,image.stat().st_size)
    write(v='1.5.9.3.35.95');rejects(lambda:w.check_build(owner,image),'version '+version)
    write(o='https://wrong.pages.dev/');rejects(lambda:w.check_build(owner,image),'release origin '+origin)
    write(k='wrong key');rejects(lambda:w.check_build(owner,image),'trusted public key')
    write();configure(public,'https://wrong.pages.dev/','beta',header);rejects(lambda:w.check_build(owner,image),'Source SLU_ORIGIN')
    key_before=private.read_bytes();w.setup(owner);assert private.read_bytes()==key_before;assert w.check_build(owner,image)[0]==version
print('PASS: publishing preflight and existing signing key restoration')

# Test retention and a tester release without changing the legacy public URL.
from updater_release import publish
from pages_release import bundle
import zipfile
with tempfile.TemporaryDirectory() as td:
    owner=Path(td);private,public,site,output,cfg=w.paths(owner)
    subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(private)],check=True,stderr=subprocess.DEVNULL)
    subprocess.run(['openssl','pkey','-in',str(private),'-pubout','-out',str(public)],check=True)
    cfg.write_text(json.dumps({'origin':'https://example.pages.dev/','channel':'beta'}))
    image=owner/'image.3dsx'
    for v in range(94,98):
        image.write_bytes(b'3DSX'+b'A'*8192+bytes([v])+b'B'*8192)
        publish('1.5.9.3.35.'+str(v),image,private,public,site,'beta')
        if v==95: assert w.retention(owner,False) and (site/'updates/beta/1.5.9.3.35.94.3dsx').exists()
        w.retention(owner,True)
    archive=owner/'archive/updates/beta';assert len(list(archive.glob('*.3dsx')))==3
    assert len(list(archive.glob('*.slu')))==3
    assert len(list((site/'updates/beta').glob('*.3dsx')))==1
    assert len(list((site/'updates/beta').glob('*.slp')))==3
    image.write_bytes(b'3DSX'+b'A'*8192+b'Z'+b'B'*8192)
    prior=(site/'updates/beta/latest.slu').read_bytes()
    publish('1.5.9.3.35.98',image,private,public,site,'test')
    w.retention(owner,True)
    assert (site/'updates/beta/latest.slu').read_bytes()==prior
    with zipfile.ZipFile(bundle(site,output)) as z:
        assert 'updates/test/1.5.9.3.35.97--1.5.9.3.35.98.sli' in z.namelist()
        assert 'updates/beta/1.5.9.3.35.94.3dsx' not in z.namelist()
        assert 'updates/beta/1.5.9.3.35.97.3dsx' in z.namelist()
        assert not any('private' in name or 'archive' in name for name in z.namelist())
print('PASS: automatic archival, independent public patch bases, public/test separation, safe ZIP contents')
