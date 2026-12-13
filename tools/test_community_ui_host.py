#!/usr/bin/env python3
"""Actual community UI branch using host GPU and no-network stubs."""
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
pre=(root/'tools/test_social_host.py').read_text().split("pre=r'''",1)[1].split("'''",1)[0]
pre += "\nstatic void uploadPickerEnter(void){}\n"
pre=pre.replace('#define C3D_TexInit(...) true','static int texFailures=0;\n#define C3D_TexInit(...) (texFailures>0?(--texFailures,false):true)')
pre=pre.replace('static bool slasset_read(const char*p,void*d,size_t n){return true;}','static bool artFailure=false;static bool slasset_read(const char*p,void*d,size_t n){return !artFailure;}')
s=(root/'source/slsocial.h').read_text().replace('#include "slfeed_net.h"','#include "slfeed_net.h"\n#undef SLF_HOST_TEST')
post=r'''
int main(void){char a[81],b[81];assert(sls_titleWrap("A small photo",a,b)==1&&!b[0]);assert(sls_titleWrap("This is a reasonably long title",a,b)==2&&b[0]);sls_ready=true;sls_age=1.05f;slf_online=true;slf_index.count=2;slf_index.libs[0].pages=2;slf_index.libs[0].count=25;slf_index.libs[1].pages=1;slf_index.libs[1].count=1;strcpy(slf_index.libs[0].name,"One");strcpy(slf_index.libs[1].name,"Two");slf_current=0;slf_feed.count=20;assert(sld_enter());assert(sld_count==20);sld_react(2);assert(sld_liveReactions[0]==0);slf_feed.posts[0].liked=1;slf_feed.posts[0].likes=4;sld_input(0,0,0,.016f,100);assert(sld_liveReactions[0]&4);slf_page=1;slf_generation++;slf_feed.count=5;sld_input(0,0,0,.016f,100);assert(sld_count==5&&sld_confirmed==-2);sld_bottom();sld_leave();sls_choose(1);assert(sls_selected==1);sls_bottom();sls_top(false);assert(!sld_enter());slf_current=1;slf_page=0;slf_feed.count=1;assert(sld_enter()&&sld_count==1);
 assert(SLD_W==1024&&SLD_H==256);sld_leave();
 texFailures=3;assert(!sls_requestOpen()&&sls_openWanted==-1&&sld_entryError&&strstr(sld_entryError,"memory"));
 artFailure=true;assert(!sls_requestOpen()&&sls_openWanted==-1&&strstr(sld_entryError,"art"));artFailure=false;
 texFailures=1;assert(sls_requestOpen()&&sld_open&&!sld_entryError);sld_leave();
 slf_current=-1;assert(!sls_requestOpen()&&sls_openWanted==1);slf_current=1;slf_page=0;slf_feed.count=1;
 sls_input(0,0,0);assert(sld_open&&sls_openWanted==-1&&!sls_detailFailed);sld_leave();return 0;}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+s+post);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
print('PASS: actual community UI: page replacement, selection separation, confirmed like state, two libraries, bounds, compact art, allocation failure/retry, queued library entry')
