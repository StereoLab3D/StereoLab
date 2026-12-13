#!/usr/bin/env python3
"""Exercise the production benchmark controller with simulated hardware time."""
from pathlib import Path
import subprocess, tempfile, csv
root=Path(__file__).resolve().parents[1]
code=r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
typedef uint64_t u64;
#include "slbenchmark_metrics.h"
#define SL_CACHE_ROOT "."
#define SL_VERSION "test"
#define C2D_DrawRectSolid(...) ((void)0)
#define printTextZ(...) ((void)0)
#define C2D_Color32(...) 0
static u64 clockms=100;
static u64 osGetTime(void){return clockms;}
static float osGet3DSliderState(void){return 0;}
static unsigned linearSpaceFree(void){return 123456;}
static bool slbench_active,wpu_touching,wpu_sliderDrag,wpu_dirty,sw_observatory,wpu_forceFrame;
static int engine=2,wpu_modal,wpu_battery=2,sw_menu=4,wpu_selection=2,wpu_smartKey,wpu_qualityTier,wpu_smartStereo,wpu_smartRate=40;
static int wpu_fpsLimits[]={60,60,60,60,60,60,60,60},wpu_saverLimits[]={10,10,10,10,10,10,10,10};
static u64 wpu_pauseUntil;
static bool videoHardwareNew3DS=true;
static unsigned wp_unlockMask=3;
static const char*const wpu_names[]={"Biomes","Swirls","Signal","Snowflake","Bubbles","Datamosh","Lattice","Fireworks"};
static bool wp_visible(int row){return row==5?(wp_unlockMask&1)!=0:row==7?(wp_unlockMask&2)!=0:true;}
static void sw_activateWallpaper(int row){engine=row;sw_observatory=false;}
static int wpu_active(void){return engine;}
static void wpu_enter(void){}
static void wpu_saveSettings(void){assert(0);}
static void slr_post(const char*s,bool b){(void)s;(void)b;assert(0);}
static float wpu_topFps(void){return 30;}
static int sw_signalStatus,slbm_current;static bool dm_current,dm_pending;
static float dm_age,dm_blendAge,sw_lastFieldMs,sw_lastMaskMs,sw_uploadMs;
#include "slwallpaper_benchmark.h"
int main(void){
  slbench_record(SLB_dm_tick,2);slbench_record(SLB_dm_tick,5);
  assert(slbench_metrics[SLB_dm_tick].calls==2&&slbench_metrics[SLB_dm_tick].sum==7&&slbench_metrics[SLB_dm_tick].peak==5);
  slbench_start();assert(slbench_active&&slbench_expected==24&&engine==0&&wpu_battery==0);
  for(int n=0;n<24;n++){
    assert(engine==n/3&&wpu_battery==n%3);
    for(int s=0;s<60;s++){clockms+=1000;slbench_record(SLB_dm_tick,268123);slbench_frame(true);}
  }
  assert(!slbench_active&&slbench_completed==24&&engine==2&&wpu_battery==2&&sw_menu==4&&wpu_selection==2);
  assert(slbench_metrics[SLB_dm_tick].calls==0);
  rename(SLBENCH_FILE,"complete.csv");
  wp_unlockMask=0;slbench_start();assert(slbench_expected==18);
  for(int n=0;n<18;n++){assert(engine!=5&&engine!=7);clockms+=60000;slbench_frame(false);}
  assert(!slbench_active&&slbench_completed==18);rename(SLBENCH_FILE,"locked.csv");
  slbench_start();clockms+=1000;slbench_frame(true);slbench_stop("cancelled");assert(!slbench_active&&engine==2&&wpu_battery==2);slbench_draw();
}
'''
with tempfile.TemporaryDirectory() as d:
    d=Path(d); (d/'diagnostics').mkdir(); (d/'test.c').write_text(code)
    subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(root/'source'),str(d/'test.c'),'-o',str(d/'test')],check=True)
    subprocess.run([str(d/'test')],cwd=d,check=True)
    def rows(path):
        with path.open() as f: return list(csv.DictReader(line for line in f if not line.startswith('#')))
    full=rows(d/'complete.csv');assert len(full)==1440 and len({(r['wallpaper'],r['battery']) for r in full})==24
    assert all(r['linear_free_bytes']=='123456' for r in full)
    assert all(r['dm_tick_calls']=='1' and r['dm_tick_total_ms']=='1.000' for r in full)
    assert len(rows(d/'locked.csv'))==18
    assert 'cancelled' in (d/'diagnostics/wallpaper-benchmark.csv').read_text()
print('PASS: 24 timed combinations, lock handling, CSV fields/units, cancellation and runtime restoration')
