#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile,zipfile
from updater_release import publish
from pages_release import publish_content,bundle
with tempfile.TemporaryDirectory() as d:
    t=Path(d);key=t/'private.pem';pub=t/'public.pem';site=t/'site'
    subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(key)],check=True,stderr=subprocess.DEVNULL)
    subprocess.run(['openssl','pkey','-in',str(key),'-pubout','-out',str(pub)],check=True)
    img=t/'new.3dsx';img.write_bytes(b'3DSX'+b'X'*1024)
    publish('1.5.9.3.35.93',img,key,pub,site,'beta')
    package=t/'exp.zip'
    with zipfile.ZipFile(package,'w') as z:z.writestr('art/heart.png',b'fixture')
    publish_content(site,'expansion','hearts','1.0.0.0.0.0',package,key,pub)
    result=bundle(site,t/'deploy.zip')
    with zipfile.ZipFile(result) as z:
        assert z.testzip() is None
        assert set(z.namelist())=={'updates/beta/latest.slu','updates/beta/1.5.9.3.35.93.3dsx','content/expansion/hearts/latest.slc','content/expansion/hearts/1.0.0.0.0.0.zip','index.html','404.html','_headers'}
        assert z.read('updates/beta/1.5.9.3.35.93.3dsx')==img.read_bytes()
    img.write_bytes(b'3DSX'+b'X'*512+b'Y'+b'X'*511)
    publish('1.5.9.3.35.94',img,key,pub,site,'beta')
    with zipfile.ZipFile(bundle(site,t/'deploy.zip')) as z:
        assert 'updates/beta/1.5.9.3.35.93--1.5.9.3.35.94.slp' in z.namelist()
        assert 'updates/beta/1.5.9.3.35.94.3dsx' in z.namelist()
    with zipfile.ZipFile(package,'w') as z:z.writestr('../unsafe.png',b'fixture')
    try:publish_content(site,'dlc','unsafe','1.0.0.0.0.0',package,key,pub)
    except ValueError:pass
    else:raise AssertionError('unsafe package accepted')
    secret=site/'private.pem';secret.write_text('not for publishing')
    try:bundle(site,t/'bad.zip')
    except ValueError:pass
    else:raise AssertionError('unexpected file leaked')
print('PASS: full deployment snapshot, signed content staging, traversal and accidental file rejection')
