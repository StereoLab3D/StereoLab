"""Bounded copy/literal delta. No code execution; target SHA-256 is signed separately."""
import hashlib
import json
import struct
import re
MAGIC=b'SLP1'
BLOCK=128
MAX=25*1024*1024

def create(base, target):
    if not (32<=len(base)<=MAX and 32<=len(target)<=MAX):
        raise ValueError('Invalid binary size')
    index={}
    for i in range(0,len(base)-BLOCK+1,BLOCK):
        index.setdefault(base[i:i+BLOCK],i)
    out=bytearray(MAGIC+struct.pack('<II',len(base),len(target))+hashlib.sha256(base).digest()+hashlib.sha256(target).digest())
    literal=0;i=0
    while i+BLOCK<=len(target):
        off=index.get(target[i:i+BLOCK])
        if off is None:
            i+=1;continue
        if i>literal:out.extend(b'\x01'+struct.pack('<I',i-literal)+target[literal:i])
        n=BLOCK;limit=min(len(base)-off,len(target)-i)
        while n+4096<=limit and base[off+n:off+n+4096]==target[i+n:i+n+4096]:n+=4096
        while n<limit and base[off+n]==target[i+n]:n+=1
        out.extend(b'\x00'+struct.pack('<II',off,n));i+=n;literal=i
    if literal<len(target):out.extend(b'\x01'+struct.pack('<I',len(target)-literal)+target[literal:])
    out.append(255)
    return bytes(out)

def publish_delta(folder, version, archive=None):
    target=folder/(version+'.3dsx');data=target.read_bytes()
    if len(data)>MAX:return
    # Public bases have an independent quota: frequent tester builds cannot evict them.
    cfg={'public_bases':5,'beta_bases':5,'max_patch_mib':64,'max_ratio':.85}
    config=folder.parents[2]/'patch-retention.json'
    if config.is_file():
        overrides=json.loads(config.read_text())
        if not isinstance(overrides,dict) or set(overrides)-set(cfg):raise ValueError('Invalid patch retention options')
        cfg.update(overrides)
    for key in ('public_bases','beta_bases','max_patch_mib'):
        if type(cfg[key]) is not int or not 0<=cfg[key]<=512:raise ValueError('Invalid '+key)
    if not isinstance(cfg['max_ratio'],(int,float)) or not 0<cfg['max_ratio']<=.95:raise ValueError('Invalid max_ratio')
    public={};beta={}
    for channel in ('beta','stable','test'):
        dest=beta if channel=='test' else public
        for loc in (folder.parent/channel, archive.parent/channel if archive else folder.parent/channel):
            dest.update({p.name:p for p in loc.glob('*.3dsx') if p!=target})
    def older(bases):
        return sorted((p for p in bases.values() if re.fullmatch(r"[0-9]+(?:\.[0-9]+){5}",p.stem) and tuple(map(int,p.stem.split('.')))<tuple(map(int,version.split('.')))),key=lambda p:tuple(map(int,p.stem.split('.'))),reverse=True)
    budget=cfg['max_patch_mib']*1024*1024
    candidates=older(public)[:cfg['public_bases']]+older({k:v for k,v in beta.items() if k not in public})[:cfg['beta_bases']]
    for base in candidates:
        if not 32<=base.stat().st_size<=MAX:continue
        patch=create(base.read_bytes(),data)
        if len(patch)<len(data)*cfg['max_ratio'] and len(patch)+80<=budget:
            dest=folder/(base.stem+'--'+version+'.slp');temp=dest.with_suffix('.tmp');temp.write_bytes(patch);temp.replace(dest)
            dest.with_suffix('.sli').write_bytes(patch[:76]+struct.pack('<I',len(patch)))
            budget-=len(patch)+80
