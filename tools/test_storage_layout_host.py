#!/usr/bin/env python3
"""Test current storage setup against a synthetic SD tree; no automatic migration."""
from pathlib import Path
import tempfile, subprocess
root=Path(__file__).resolve().parents[1]
code=r'''
#include <assert.h>
#include <unistd.h>
#include "slstorage_layout.h"
static void put(const char *p, const char *v){FILE*f=fopen(p,"wb");assert(f);assert(fputs(v,f)>=0);assert(fclose(f)==0);}
static void check(const char *p,const char*v){char b[128]={0};FILE*f=fopen(p,"rb");assert(f);assert(fread(b,1,sizeof(b)-1,f)==strlen(v));fclose(f);assert(!strcmp(b,v));}
int main(void){
 char path[8]="old";assert(slstorage_copyPath(path,sizeof path,"1234567")&&!strcmp(path,"1234567"));assert(!slstorage_copyPath(path,sizeof path,"12345678")&&!strcmp(path,"1234567"));assert(slstorage_joinSuffix(path,sizeof path,"ab",".jpg")&&!strcmp(path,"ab.jpg"));assert(!slstorage_joinSuffix(path,sizeof path,"abcd",".jpg")&&!strcmp(path,"ab.jpg"));
 assert(mkdir("sdmc:",0777)==0);assert(mkdir("sdmc:/3ds",0777)==0);assert(mkdir(SL_STORAGE_ROOT,0777)==0);
 assert(mkdir(SL_STORAGE_ROOT "/edits",0777)==0);assert(mkdir(SL_STORAGE_ROOT "/thumb_cache",0777)==0);assert(mkdir(SL_STORAGE_ROOT "/social_cache",0777)==0);
 put(SL_STORAGE_ROOT "/timeformat.cfg","prefs");put(SL_STORAGE_ROOT "/hidden_v1.bin.bak","hidden-backup");put(SL_STORAGE_ROOT "/edits/a.view","view");put(SL_STORAGE_ROOT "/thumb_cache/a.tmb","thumbnail");put(SL_STORAGE_ROOT "/social_cache/community_auth.txt","synthetic account");put(SL_STORAGE_ROOT "/unknown.txt","leave alone");
 assert(slstorage_prepare());assert(slstorage_prepare());
 check(SL_STORAGE_ROOT "/timeformat.cfg","prefs");check(SL_STORAGE_ROOT "/hidden_v1.bin.bak","hidden-backup");check(SL_STORAGE_ROOT "/edits/a.view","view");check(SL_STORAGE_ROOT "/thumb_cache/a.tmb","thumbnail");check(SL_STORAGE_ROOT "/social_cache/community_auth.txt","synthetic account");check(SL_STORAGE_ROOT "/unknown.txt","leave alone");assert(access(SL_STORAGE_ROOT "/data/settings/timeformat.cfg",F_OK)!=0);assert(access(SL_STORAGE_ROOT "/data/settings",F_OK)==0);assert(access(SL_STORAGE_ROOT "/cache/thumbnails",F_OK)==0);
 put(SL_STORAGE_ROOT "/data/settings/timeformat.cfg","new");assert(slstorage_prepare());check(SL_STORAGE_ROOT "/timeformat.cfg","prefs");check(SL_STORAGE_ROOT "/data/settings/timeformat.cfg","new");
 assert(mkdir("romfs:",0777)==0);assert(mkdir("romfs:/ui",0777)==0);assert(mkdir(SL_STORAGE_ROOT "/ui",0777)==0);put("romfs:/ui/a.rgba","bundled");put(SL_STORAGE_ROOT "/ui/a.rgba","legacy");FILE*f=slstorage_openUi(SL_STORAGE_ROOT "/ui/a.rgba");assert(f&&fgetc(f)=='b');fclose(f);assert(remove("romfs:/ui/a.rgba")==0);f=slstorage_openUi(SL_STORAGE_ROOT "/ui/a.rgba");assert(f&&fgetc(f)=='l');fclose(f);
 puts("PASS: directory creation, retained old files, repeated startup, ROMFS and SD fallback");return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-I',str(root/'source'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
