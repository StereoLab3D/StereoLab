#!/usr/bin/env python3
"""Prepare a schema-1-compatible feed, from an approved feed folder. No upload.
Usage: python tools/publish_social_atlas.py APPROVED_DIR OUTPUT_DIR
Requires Pillow. Source files unchanged. Output is a fresh directory.
"""
import argparse, hashlib, json, re, shutil
from pathlib import Path
from PIL import Image, ImageOps

def digest(data): return hashlib.sha256(data).hexdigest()
def publish(src, out):
    src, out = Path(src).resolve(), Path(out).resolve()
    if out.exists() or src in out.parents: raise ValueError('Output must be a new folder outside input')
    feed=json.loads((src/'feed.json').read_text(encoding='utf-8'))
    posts=feed['posts']
    if feed['schema_version']!=1 or not 1<=len(posts)<=20: raise ValueError('Expected schema 1, 1–20 approved posts')
    atlas=Image.new('RGB',(512,512)); files={}; ids=set()
    for i,p in enumerate(posts):
        rel=p['image']; pid=p['id']
        if not re.fullmatch(r'images/[A-Za-z0-9_./-]+',rel) or '..' in rel or not re.fullmatch(r'[A-Za-z0-9_-]{1,64}',pid) or pid in ids or len(rel)>128: raise ValueError('Invalid path or ID')
        ids.add(pid); path=(src/rel).resolve()
        if src not in path.parents: raise ValueError('Path escaped input')
        b=path.read_bytes()
        if len(b)!=p['bytes'] or digest(b)!=p['sha256'] or not 0<len(b)<=2*1024*1024: raise ValueError(f'Hash/size mismatch: {rel}')
        with Image.open(path) as im:
            if im.format!='JPEG' or im.size!=(p['width'],p['height']) or max(im.size)>2048 or p['format']!='jpeg': raise ValueError(f'Wrong JPEG metadata: {rel}')
            tile=ImageOps.fit(im.convert('RGB'),(124,92),Image.Resampling.LANCZOS)
            # Extend edge pixels into the two-pixel guard band.
            slot=Image.new('RGB',(128,96));slot.paste(tile,(2,2));slot.paste(tile.crop((0,0,1,92)).resize((2,92)),(0,2));slot.paste(tile.crop((123,0,124,92)).resize((2,92)),(126,2));slot.paste(slot.crop((0,2,128,3)).resize((128,2)),(0,0));slot.paste(slot.crop((0,93,128,94)).resize((128,2)),(0,94));atlas.paste(slot,((i%4)*128,(i//4)*96))
        p['likes']=int(p.get('likes',0));assert 0<=p['likes']<=4294967295
        for k,n in [('title',80),('nickname',40)]:
            if not isinstance(p[k],str) or not 0<len(p[k].encode())<=n: raise ValueError(f'Invalid {k}')
        files[rel]=b
    out.mkdir(parents=True)
    for rel,b in files.items():
        path=out/rel;path.parent.mkdir(parents=True,exist_ok=True);path.write_bytes(b)
    import io
    stream=io.BytesIO();atlas.save(stream,format='JPEG',quality=88,subsampling=0,optimize=True);b=stream.getvalue();sha=digest(b);rel=f'images/atlas-{sha[:16]}.jpg';(out/rel).write_bytes(b)
    feed['atlas']={'id':'library-atlas','title':'Library atlas','nickname':'StereoLab','image':rel,'width':512,'height':512,'format':'jpeg','bytes':len(b),'sha256':sha}
    feed['revision']=int(feed.get('revision',0))+1
    (out/'feed.json').write_text(json.dumps(feed,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    for name in ('index.html','_headers'):
        if (src/name).is_file(): shutil.copyfile(src/name,out/name)
    print(f'{len(posts)} posts; atlas {len(b):,} bytes; revision {feed["revision"]}')
    return feed
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('approved_dir');p.add_argument('output_dir');a=p.parse_args();publish(a.approved_dir,a.output_dir)
