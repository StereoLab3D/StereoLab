#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile,json,hashlib,sys
from PIL import Image
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 p=Path(d);(p/'test.c').write_text(r'''
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include "slfeed_manifest.h"
#include "slfeed_cache.h"
int main(void){SLFFeed f;char b[65536];size_t n=fread(b,1,sizeof(b),stdin);if(!slf_parse(b,n,&f)||!f.hasAtlas)return 1;assert(f.atlas.width==512);SLFPost v=f.posts[0];for(int i=0;i<120;i++){snprintf(v.id,sizeof(v.id),"p%d",i);snprintf(v.sha256,sizeof(v.sha256),"%064x",i);v.bytes=10000;slfc_record(&v,true);}for(int mode=0;mode<3;mode++){slfc_policy=mode;int keep=0;for(int i=0;i<slfc_count;i++)keep+=slfc_keep(i);assert(keep==slfc_limits[mode]);}slfc_mark(&v,true);assert(slfc_favorite(v.id));slfc_policy=3;int count,target;unsigned long long bytes,est;slfc_stats(&count,&bytes,&target,&est,&f);assert(count==120&&bytes==1200000&&target==1&&est==10000);assert(slfc_keep(119)&&!slfc_keep(118));slfc_mark(&v,false);assert(!slfc_keep(119));slfc_record(&v,true);assert(slfc_count==120);return 0;}
''');exe=p/'test';subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p/'test.c'),'-o',str(exe)],check=True);f=json.loads((root/'tools/fixtures/hosted_feed_atlas.json').read_text());assert subprocess.run([str(exe)],input=json.dumps(f).encode()).returncode==0
 for k,v in [('width',256),('sha256','bad'),('image','images/../bad.jpg')]:
  bad=json.loads(json.dumps(f));bad['atlas'][k]=v;assert subprocess.run([str(exe)],input=json.dumps(bad).encode()).returncode!=0
 # Generate twenty actual JPEGs, test each cell center and padding, no original changes.
 sys.path.insert(0,str(root/'tools'));from publish_social_atlas import publish
 src=p/'src';(src/'images').mkdir(parents=True);posts=[]
 for i in range(20):
  path=src/'images'/f'{i}.jpg';color=(i*11,255-i*10,40+i*4);Image.new('RGB',(160,120),color).save(path,quality=95);b=path.read_bytes();posts.append(dict(id=f'p{i}',title='Photo',nickname='Test',image=f'images/{i}.jpg',width=160,height=120,format='jpeg',bytes=len(b),sha256=hashlib.sha256(b).hexdigest(),likes=i))
 (src/'feed.json').write_text(json.dumps(dict(schema_version=1,revision=1,posts=posts)));out=p/'out';feed=publish(src,out);a=out/feed['atlas']['image'];assert hashlib.sha256(a.read_bytes()).hexdigest()==feed['atlas']['sha256'];im=Image.open(a);assert im.size==(512,512)
 for i in range(20):
  x,y=(i%4)*128,(i//4)*96;actual=im.getpixel((x+64,y+48));expected=(i*11,255-i*10,40+i*4);assert max(abs(a-b) for a,b in zip(actual,expected))<5;assert max(abs(a-b) for a,b in zip(im.getpixel((x,y)),actual))<5;assert (src/posts[i]['image']).read_bytes()==(out/posts[i]['image']).read_bytes()
print('PASS: atlas parsing, bad descriptors, cache limits, favorite retention, storage estimate, 20-cell generation and padding')
