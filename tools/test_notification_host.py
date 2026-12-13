#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(r'''
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include "slnotification_state.h"
int main(){assert(slr_canBrowse(100));slr_noteBrowse(100);assert(!slr_canBrowse(20099));assert(slr_canBrowse(20100));slr_post("Fetching libraries...",true);for(int t=100;t<1000;t+=20)slr_tick(t);assert(slr_front.active&&slr_front.shown==1);slr_post("Library ready",false);slr_tick(1000);assert(!strcmp(slr_back.text,"Fetching libraries...")&&slr_back.shown==1);for(int t=1020;t<=1200;t+=20){slr_tick(t);if(slr_front.shown<1)assert(slr_back.shown==1); }assert(slr_front.shown==1&&!slr_front.active);for(int t=1220;t<=1600;t+=20)slr_tick(t);assert(slr_front.shown==1);for(int t=1620;t<=2000;t+=20)slr_tick(t);assert(slr_front.shown==0);slr_post("Sending comment...",true);slr_tick(2020);slr_post("Comment pending approval",false);slr_tick(2040);assert(!strcmp(slr_front.text,"Comment pending approval"));slr_post("Loading photo...",true);for(int t=2060;t<=2300;t+=20)slr_tick(t);assert(slr_front.active);slr_dismiss("Loading photo...");for(int t=2320;t<=2600;t+=20)slr_tick(t);assert(!slr_front.active&&slr_front.shown==0);slr_post("Loading photo...",true);slr_dismiss("Loading photo...");slr_tick(2620);assert(!slr_front.active);slr_post("JPEG decode failed",false);slr_tick(2640);
 slr_post("Library ready",false);for(int t=2660;t<=2840;t+=20)slr_tick(t);
 assert(slr_front.error&&slr_front.shown==1&&!slr_front.active);unsigned long long end=slr_front.until;assert(end>=5800);
 slr_dismiss("JPEG decode failed");for(unsigned long long t=2860;t<end;t+=20){slr_tick(t);assert(!strcmp(slr_front.text,"JPEG decode failed")&&slr_front.shown==1);}
 slr_tick(end);assert(!strcmp(slr_front.text,"Library ready"));
 slr_post("SOC INIT FAILED 123",true);slr_tick(end+20);assert(slr_front.error&&!slr_front.active);slr_tick(end+5000);assert(slr_front.error&&slr_front.until>=end+8000);
 for(unsigned long long t=end+5020;t<end+9000;t+=20)slr_tick(t);assert(!slr_front.error&&slr_front.shown==0);
 slr_postError("HTTP 503");slr_tick(end+9000);assert(slr_front.error);assert(slr_isError("Atlas download unavailable"));assert(slr_isError("OUT OF MEMORY"));assert(!slr_isError("Online libraries ready"));
 puts("PASS: notification overlay, normal hold, error hold after entrance, queue protection, long frame and dismissal");}
''');exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
