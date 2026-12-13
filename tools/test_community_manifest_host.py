#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
source=r'''
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include "slfeed_manifest.h"
int main(void){SLFIndex f;const char*s="{\"schema_version\":2,\"revision\":1,\"libraries\":[{\"id\":\"one\",\"name\":\"First\",\"count\":21,\"pages\":2},{\"id\":\"two\",\"name\":\"Second\",\"count\":1,\"pages\":1}]}";assert(slf_parseIndex(s,strlen(s),&f));assert(f.count==2&&f.libs[0].pages==2&&f.libs[0].count==21);const char*bad="{\"schema_version\":2,\"revision\":1,\"libraries\":[{\"id\":\"../x\",\"name\":\"First\",\"count\":21,\"pages\":2}]}";assert(!slf_parseIndex(bad,strlen(bad),&f));char data[200],id[9],token[65];snprintf(data,sizeof(data),"{\"id\":\"12345678\",\"token\":\"%064d\"}",0);assert(slf_parseAuth(data,strlen(data),id,token)&&strlen(token)==64);unsigned likes,liked;const char*like="{\"id\":\"post\",\"likes\":3,\"liked\":1}";assert(slf_parseLike(like,strlen(like),"post",&likes,&liked)&&likes==3&&liked==1);assert(!slf_parseLike(like,strlen(like),"other",&likes,&liked));return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(source);e=Path(d)/'test';subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p),'-o',str(e)],check=True);subprocess.run([str(e)],check=True)
print('PASS: compact index parser, identity token parser, reaction response validation')
