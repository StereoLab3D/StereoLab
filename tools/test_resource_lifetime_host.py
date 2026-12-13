#!/usr/bin/env python3
"""Run the production teardown and diagnostic helpers with mock GPU ownership."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'source/slwallpaper_runtime.h').read_text()
retire=s[s.index('static void slwall_retireInactive'):s.index('static float slwall_stickBoost')]
main=(root/'source/main.c').read_text()
suspend=main[main.index('static void slgallery_suspendWork'):main.index('static void slu_consoleProgress')]
code=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <assert.h>
#define SL_CACHE_ROOT "."
#define OB_SLOTS 5
#define PAGE_SIZE 44
#define SLBENCH_CALL(stage,expr) do{expr;}while(0)
static bool sl_app_suspended=false;
static unsigned osGetTime(void){return 42;}
static unsigned linearSpaceFree(void){return 12345;}
#include "slmemory_trace.h"
static bool sw_enabled,sw_flake,sw_bubbles,sw_fireworks,sw_static,sw_staticSignal,sw_datamosh,sw_lattice,sw_observatory,bl_photo,fw_photo,sw_vector;
static bool sw_ready,fl_ready,bl_ready,bl_sensor,dm_warmed,slgpu_ready,ob_skyReady;
static void *sw_pixels,*sw_meshVerts[2],*dm_storage;
static struct {bool ready;} ob_cache[OB_SLOTS];
static int fw_last,drains,releases;
static void sl_gpu_idle(void){drains++;}
static void sw_meshClose(void){sw_meshVerts[0]=sw_meshVerts[1]=NULL;}
static void sw_close(void){assert(drains);sw_ready=false;sw_pixels=NULL;releases++;}
static void fl_close(void){assert(drains);fl_ready=false;releases++;}
static void bl_close(void){assert(drains);bl_ready=bl_sensor=false;releases++;}
static bool sls_active;
static void dm_forgetCatalog(void){}
static void dm_closeMode(bool keep){(void)keep;assert(drains);dm_storage=NULL;releases++;}
static void slgpuClose(void){assert(drains);slgpu_ready=false;releases++;}
static void ob_close(void){assert(drains);memset(ob_cache,0,sizeof ob_cache);ob_skyReady=false;releases++;}
static void swv_close(void){}
static void fw_close(void){fw_last=0;}
static void lf_close(void){}
static struct{bool active;int eye;} previewJob;
static struct{bool active;int slot;} thumbJob;
static bool previewRightAttempted,previewAttempted,thumbFailed[PAGE_SIZE],ga_dirty;
static int thumbCell[PAGE_SIZE],thumbCacheBuildPhoto=-1,thumbCacheBackgroundIndex,inventoryDepth,ga_writePage;
static void *inventoryStage,*ga_write;
static void cancelPreviewJob(void){previewJob.active=false;}
static void cancelThumbJob(void){thumbJob.active=false;}
static void inventoryCancel(void){inventoryStage=NULL;inventoryDepth=0;}
'''+retire+suspend+r'''
int main(void){
 mkdir("diagnostics",0777);slmem_beginSession();slmem_event("startup");assert(slmem_rows==1);
 sw_static=sw_staticSignal=dm_warmed=true;dm_storage=(void*)1;slwall_retireInactive(true);assert(dm_storage&&drains==0);
 sw_static=false;sw_bubbles=bl_photo=true;slwall_retireInactive(true);assert(dm_storage&&drains==0);
 sw_bubbles=false;sw_enabled=true;sw_ready=true;slwall_retireInactive(true);assert(!dm_storage&&!dm_warmed&&sw_ready&&drains==1);
 sw_vector=true;slwall_retireInactive(true);assert(!sw_ready&&drains==2);slwall_retireInactive(true);assert(drains==2);
 sw_enabled=false;slgpu_ready=true;slwall_retireInactive(true);assert(slgpu_ready&&drains==2);
 ob_cache[4].ready=true;slwall_releaseForGallery();assert(!slgpu_ready&&!ob_cache[4].ready&&drains==3);slwall_releaseForGallery();assert(drains==3);
 previewJob.active=true;previewJob.eye=1;previewRightAttempted=previewAttempted=true;
 thumbJob.active=true;thumbJob.slot=3;thumbCacheBuildPhoto=7;thumbCacheBackgroundIndex=8;thumbCell[3]=-2;thumbFailed[3]=true;
 inventoryStage=(void*)1;inventoryDepth=1;ga_write=malloc(8);assert(ga_write);ga_writePage=2;
 slgallery_suspendWork();assert(!previewJob.active&&!previewRightAttempted&&previewAttempted&&!thumbJob.active&&thumbCell[3]==-1&&!thumbFailed[3]&&thumbCacheBuildPhoto==-1&&thumbCacheBackgroundIndex==7&&!inventoryStage&&!ga_write&&ga_writePage==-1);
 ga_dirty=true;ga_write=malloc(8);assert(ga_write);slgallery_suspendWork();assert(ga_write);free(ga_write);
 sl_app_suspended=true;unsigned n=slmem_rows;slmem_event("not_written");assert(slmem_rows==n);sl_app_suspended=false;
 slmem_beginSession();assert(access(SLMEM_PREVIOUS,F_OK)==0);slmem_event("second_session");
 for(int i=0;i<600;i++){slmem_event("bounded");}
 assert(slmem_rows==SLMEM_MAX_ROWS);
 puts("PASS: shared photo ownership, inactive/partial engine retirement, idempotent drain, gallery work cancellation and bounded rotating diagnostics");
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    d=Path(d);p=d/'test.c';p.write_text(code)
    subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-o',str(d/'test')],check=True)
    subprocess.run([str(d/'test')],cwd=d,check=True)
    assert '12345' in (d/'diagnostics/memory-session.csv').read_text()
    assert 'startup' in (d/'diagnostics/memory-session.previous.csv').read_text()
