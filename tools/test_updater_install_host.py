#!/usr/bin/env python3
"""Exercise real installer/rollback with injected rename failure and signed files."""
from pathlib import Path
import subprocess, tempfile, shutil
from updater_release import configure,publish
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
    t=Path(d);priv=t/'private.pem';pub=t/'public.pem'
    subprocess.run(['openssl','genpkey','-algorithm','RSA','-pkeyopt','rsa_keygen_bits:2048','-out',str(priv)],check=True,stderr=subprocess.DEVNULL)
    subprocess.run(['openssl','pkey','-in',str(priv),'-pubout','-out',str(pub)],check=True)
    img=t/'new.3dsx';img.write_bytes(b'3DSX'+b'N'*8192)
    m=publish('1.5.9.3.35.93',img,priv,pub,t/'site','beta')
    configure(pub,'https://example.com/','beta',t/'slupdate_trust.h')
    for name in ('slupdate_manifest.h','slupdate_install.h'):shutil.copyfile(ROOT/'source'/name,t/name)
    src=(ROOT/'source/slupdate_client.h').read_text();verify=src[src.index('static bool slu_configured'):src.index('static bool slu_https')]
    (t/'test.c').write_text(r'''
#include <stdio.h>
#include <assert.h>
#include <sys/stat.h>
#include <unistd.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include "slupdate_manifest.h"
#include "slupdate_trust.h"
#define SL_VERSION "1.5.9.3.35.92"
#define SLU_DIR "sdmc:/3ds/StereoLab/cache/updates"
'''+verify+r'''
static int failPart;
static int faultRename(const char*a,const char*b){if(failPart&&strstr(a,"install.part")){--failPart;return -1;}return rename(a,b);}
#define rename faultRename
#include "slupdate_install.h"
#undef rename
static unsigned updates;
static void progress(const char *label,size_t done,size_t total){assert(label&&(!total||done<=total));updates++;}
static void copy(const char*a,const char*b){FILE*f=fopen(a,"rb"),*g=fopen(b,"wb");assert(f&&g);char buf[1024];size_t n;while((n=fread(buf,1,sizeof buf,f)))assert(fwrite(buf,1,n,g)==n);assert(!fclose(f)&&!fclose(g));}
static void old(void){FILE*f=fopen(SLU_TARGET,"wb");assert(f);fwrite("3DSX",1,4,f);for(int i=0;i<4096;i++)fputc('O',f);assert(!fclose(f));}
static char fifth(const char*p){FILE*f=fopen(p,"rb");assert(f);assert(!fseek(f,4,SEEK_SET));char c=(char)fgetc(f);fclose(f);return c;}
int main(int argc,char**argv){assert(argc==3);mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/cache",0777);mkdir(SLU_DIR,0777);
 assert(slu_runningPath(SLU_TARGET)&&slu_runningPath(SLU_TARGET+5)&&!slu_runningPath("sdmc:/other.3dsx"));old();copy(SLU_TARGET,SLU_LEGACY_BACKUP);assert(slu_recoveryPrepare()&&slu_exists(SLU_BACKUP)&&!slu_exists(SLU_LEGACY_BACKUP));remove(SLU_BACKUP);slu_installProgress=progress;copy(argv[1],SLU_MANIFEST);copy(argv[2],SLU_CANDIDATE);
 FILE*f=fopen(SLU_CANDIDATE,"r+b");assert(f);fseek(f,4,SEEK_SET);fputc('X',f);fclose(f);assert(slu_install(SLU_TARGET)&&fifth(SLU_TARGET)=='O'&&!slu_exists(SLU_BACKUP));copy(argv[2],SLU_CANDIDATE);
 failPart=1;assert(slu_install(SLU_TARGET)&&fifth(SLU_TARGET)=='O'&&!slu_exists(SLU_BACKUP));
 assert(!slu_install(SLU_TARGET)&&fifth(SLU_TARGET)=='N'&&fifth(SLU_BACKUP)=='O'&&!slu_exists(SLU_CANDIDATE));
 assert(slu_install(SLU_TARGET));assert(!slu_restore(SLU_TARGET,NULL)&&fifth(SLU_TARGET)=='O'&&fifth(SLU_REJECTED)=='N'&&fifth(SLU_BACKUP)=='O');
 remove(SLU_REJECTED);remove(SLU_TARGET);assert(!slu_restore(SLU_TARGET,NULL)&&fifth(SLU_TARGET)=='O');
 /* Next update rotates the previous backup without a PC. */
 copy(argv[1],SLU_MANIFEST);copy(argv[2],SLU_CANDIDATE);
 assert(!slu_install(SLU_TARGET)&&fifth(SLU_TARGET)=='N'&&fifth(SLU_BACKUP)=='O'&&fifth(SLU_PREVIOUS)=='O');
 remove(SLU_TARGET);remove(SLU_BACKUP);assert(!slu_restore(SLU_TARGET,NULL)&&fifth(SLU_TARGET)=='O');
 remove(SLU_PREVIOUS);copy(argv[1],SLU_MANIFEST);copy(argv[2],SLU_CANDIDATE);
 assert(!rename(SLU_TARGET,SLU_BACKUP));assert(!slu_exists(SLU_TARGET));assert(!slu_restore(SLU_TARGET,NULL)&&fifth(SLU_TARGET)=='O');
 assert(updates>10);return 0;
}
''')
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I',str(ROOT/'tools/fixtures/updater_crypto'),str(t/'test.c'),'-o',str(t/'test'),'-lcrypto'],check=True)
    subprocess.run([str(t/'test'),str(m),str(img)],cwd=t,check=True)
print('PASS: signed installation, corruption rejection, rename failure, backup retention and missing-target recovery')
