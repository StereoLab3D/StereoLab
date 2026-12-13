#!/usr/bin/env python3
"""Offline signing/publishing tool. Requires OpenSSL; private key stays off the SD card/server."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
from urllib.parse import urlsplit

MAX_IMAGE = 32 * 1024 * 1024
VERSION = r'(?:0|[1-9][0-9]{0,5})(?:\.(?:0|[1-9][0-9]{0,5})){5}'

def openssl(*args, data=None):
    return subprocess.run(['openssl', *map(str, args)], input=data, stdout=subprocess.PIPE, check=True).stdout

def sign(private, body):
    # Leave stdin connected to the owner's terminal for encrypted PEM prompts.
    # The temporary file contains only the public manifest, never a passphrase.
    with tempfile.TemporaryDirectory() as tmp:
        payload = Path(tmp) / 'manifest'
        payload.write_bytes(body)
        return openssl('dgst', '-sha256', '-sign', private, payload)

def public_key(path):
    pem = openssl('pkey', '-pubin', '-in', path, '-pubout').decode('ascii')
    details = openssl('pkey', '-pubin', '-in', path, '-text', '-noout').decode('ascii')
    if not re.search(r'Public-Key: \((2048|3072|4096) bit\)', details) or 'Modulus:' not in details:
        raise ValueError('Use a 2048, 3072 or 4096-bit RSA public key')
    return pem

def configure(public, origin, channel, output):
    url = urlsplit(origin)
    if (url.scheme != 'https' or not url.hostname or url.username or url.password or url.query or url.fragment
            or not re.fullmatch(r'https://[A-Za-z0-9.-]+(?::[0-9]+)?(?:/[A-Za-z0-9_-]+)*/?', origin)):
        raise ValueError('Use an HTTPS origin with optional simple path, no credentials/query/fragment')
    if channel not in ('beta', 'stable'):
        raise ValueError('Invalid release channel')
    origin = origin.rstrip('/') + '/'
    if len(origin) > 120:
        raise ValueError('Origin too long')
    pem = public_key(public)
    output.write_text('#ifndef SLUPDATE_TRUST_H\n#define SLUPDATE_TRUST_H\n/* Public key only. */\n'
                      f'#define SLU_ORIGIN {json.dumps(origin)}\n#define SLU_CHANNEL {json.dumps(channel)}\n'
                      f'#define SLU_TRUST_PEM {json.dumps(pem)}\n#endif\n', encoding='ascii')

def image_info(path):
    size = path.stat().st_size
    if not 32 <= size <= MAX_IMAGE:
        raise ValueError('Image size outside supported range')
    data = path.read_bytes()
    if len(data) != size or data[:4] != b'3DSX':
        raise ValueError('Expected a 3DSX executable')
    return size, hashlib.sha256(data).hexdigest()

def body_for(version, image, channel, required=False):
    if channel not in ('beta','stable','test'):
        raise ValueError('Invalid channel')
    if not re.fullmatch(VERSION, version):
        raise ValueError('Expected six numeric version components')
    size, digest = image_info(image)
    return (f'SLUPDATE1\nchannel={channel}\nversion={version}\nsize={size}\nsha256={digest}\n'+('required=1\n' if required else '')).encode('ascii')

def verify(manifest, image, public):
    data = manifest.read_bytes()
    if len(data) > 2048:
        raise ValueError('Manifest too large')
    match = re.fullmatch(rb'SLUPDATE1\nchannel=(beta|stable|test)\nversion=('+VERSION.encode()+rb')\nsize=(0|[1-9][0-9]*)\nsha256=([0-9a-f]{64})\n(required=[01]\n)?signature=([0-9a-f]+)\n', data)
    if not match:
        raise ValueError('Malformed manifest')
    version = match[2].decode('ascii')
    body = body_for(version, image, match[1].decode('ascii')) + (match[5] or b'')
    sig = bytes.fromhex(match[6].decode('ascii'))
    if len(sig) not in (256, 384, 512) or data != body+b'signature='+sig.hex().encode()+b'\n':
        raise ValueError('Image length, hash or manifest mismatch')
    public_key(public)
    with tempfile.TemporaryDirectory() as tmp:
        f = Path(tmp)/'signature'; f.write_bytes(sig)
        openssl('dgst', '-sha256', '-verify', public, '-signature', f, data=body)
    return version

def publish(version, image, private, public, output, channel, required=False):
    if channel not in ('beta','stable','test'):
        raise ValueError('Invalid channel')
    body = body_for(version, image, channel, required)
    sig = sign(private, body)
    if len(sig) not in (256, 384, 512):
        raise ValueError('Unexpected RSA signature length')
    folder = output/'updates'/channel; folder.mkdir(parents=True, exist_ok=True)
    target = folder/(version+'.3dsx')
    if target.exists():
        raise ValueError('Versioned binary already exists; use a new version')
    latest = folder/'latest.slu'
    if latest.exists():
        old = re.match(rb'SLUPDATE1\nchannel='+channel.encode()+rb'\nversion=('+VERSION.encode()+rb')\n', latest.read_bytes())
        if not old or tuple(map(int,version.split('.'))) <= tuple(map(int,old[1].decode().split('.'))):
            raise ValueError('Refusing to publish an older/equal version')
    archive=output.parent/'archive'/'updates'/channel
    if latest.exists():
        archive.mkdir(parents=True,exist_ok=True)
        history=archive/(old[1].decode()+'.slu')
        if history.exists() and history.read_bytes()!=latest.read_bytes():
            raise ValueError('Conflicting archived manifest: '+str(history))
        if not history.exists(): shutil.copyfile(latest,history)
    if (archive/(version+'.3dsx')).exists():
        raise ValueError('Archived binary version already exists; use a new version')
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        tmp = Path(tmp); staged = tmp/'image'; shutil.copyfile(image,staged)
        manifest = tmp/'manifest'; manifest.write_bytes(body+b'signature='+sig.hex().encode()+b'\n')
        verify(manifest,staged,public)
        staged.rename(target)
        manifest.replace(latest)
    from binary_patch import publish_delta
    publish_delta(folder,version, output.parent/'archive'/'updates'/channel)
    return latest

def main():
    ap=argparse.ArgumentParser(description=__doc__); sub=ap.add_subparsers(dest='command',required=True)
    c=sub.add_parser('configure'); c.add_argument('--public-key',type=Path,required=True);c.add_argument('--origin',required=True);c.add_argument('--channel',choices=['beta','stable'],default='beta');c.add_argument('--output',type=Path,default=Path('source/slupdate_trust.h'))
    p=sub.add_parser('publish');p.add_argument('--version',required=True);p.add_argument('--image',type=Path,required=True);p.add_argument('--private-key',type=Path,required=True);p.add_argument('--public-key',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--channel',choices=['beta','stable'],default='beta')
    p.add_argument('--required',action='store_true',help='Mark this release as required (requires .35.93+ client)')
    v=sub.add_parser('verify');v.add_argument('--manifest',type=Path,required=True);v.add_argument('--image',type=Path,required=True);v.add_argument('--public-key',type=Path,required=True)
    args=ap.parse_args()
    try:
        if args.command=='configure': configure(args.public_key,args.origin,args.channel,args.output); print(args.output)
        elif args.command=='publish': print(publish(args.version,args.image,args.private_key,args.public_key,args.output,args.channel,args.required))
        else: print('Verified',verify(args.manifest,args.image,args.public_key))
    except (OSError, ValueError, subprocess.CalledProcessError) as e: ap.exit(1,f'{e}\n')
if __name__=='__main__':main()
