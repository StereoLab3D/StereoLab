#!/usr/bin/env python3
"""Test the exact hosted schema and bounds using the C parser."""
from pathlib import Path
import json, tempfile, subprocess
root=Path(__file__).resolve().parents[1]
fixture=json.loads((root/'tools/fixtures/hosted_feed_v1.json').read_text())
with tempfile.TemporaryDirectory() as d:
 p=Path(d)
 (p/'test.c').write_text(r'''#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "slfeed_manifest.h"
int main(int argc,char**argv){SLFFeed f;char b[65536];size_t n=fread(b,1,sizeof(b),stdin);bool ok=slf_parse(b,n,&f);if(ok)printf("%d %s %s %u\n",f.count,f.posts[0].id,f.posts[0].image,f.posts[0].bytes);return ok?0:1;}
''')
 exe=p/'test';subprocess.run(['cc','-std=c11','-Wall','-Wextra','-I',str(root/'source'),str(p/'test.c'),'-o',str(exe)],check=True,capture_output=True)
 def run(obj,ok):
  r=subprocess.run([str(exe)],input=json.dumps(obj).encode(),capture_output=True);assert (r.returncode==0)==ok,(obj,r.stderr);return r.stdout
 assert run(fixture,True)==b'1 test-001 images/test-001.jpg 22637\n'
 for k,v in [('image','../bad.jpg'),('image','https://elsewhere.net/a.jpg'),('image','images/../bad.jpg'),('bytes',2097153),('sha256','a'*63),('width',2049),('id','../bad'),('format','mpo')]:
  f=json.loads(json.dumps(fixture));f['posts'][0][k]=v;run(f,False)
 f=json.loads(json.dumps(fixture));f['posts']*=2;run(f,False)
 f=json.loads(json.dumps(fixture));f['schema_version']=2;run(f,False)
 f=json.loads(json.dumps(fixture));f['posts']=[];run(f,False)
 f=json.loads(json.dumps(fixture));f['posts']=[dict(f['posts'][0],id=f'photo-{i}') for i in range(21)];run(f,False)
 for n in range(0,len(json.dumps(fixture)),7):
  r=subprocess.run([str(exe)],input=json.dumps(fixture).encode()[:n],capture_output=True);assert r.returncode!=0
print('PASS: actual hosted feed, traversal, oversized file/dimensions, duplicate IDs, unsupported schema, truncated JSON and post cap')
