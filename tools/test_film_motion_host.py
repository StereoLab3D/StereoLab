#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp)/'test.c';p.write_text(r'''
#include <math.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include "slfilm_state.h"
int main(void){SLFMotion m={.zoom=1,.view=-1};
 for(int i=0;i<100;i++)slfm_motion(&m,true,0,20,false,false,3.2f,.016f);
 assert(m.detail&&m.zoom==1&&m.morph==0&&fabsf(slfm_near(m.dial,0,20)-m.dial)<.003f);
 assert(!slfm_zoomReady(&m,0,20));
 int frames=0;while(!slfm_zoomReady(&m,0,20)&&frames++<120)slfm_motion(&m,true,0,20,true,false,3.2f,.016f);
 assert(frames>10&&frames<120&&m.morph==0&&m.zoom>=1.95f);
 for(int i=0;i<100;i++)slfm_motion(&m,true,0,20,true,false,3.2f,.016f);
 assert(m.zoom==2&&m.morph==0); /* still loading */
 for(int i=0;i<100;i++)slfm_motion(&m,true,0,20,true,true,3.2f,.016f);
 assert(m.morph==1&&m.view==0);float old=m.dial;
 slfm_motion(&m,true,1,20,false,false,0,.016f);assert(m.morph<1&&m.morph>0&&m.view==0&&m.dial==old);
 for(int i=0;i<180;i++)slfm_motion(&m,true,1,20,false,false,0,.016f);
 assert(m.morph==0&&m.zoom==1&&m.view==1&&fabsf(slfm_near(m.dial,1,20)-m.dial)<.003f);
 for(int i=0;i<100;i++)slfm_motion(&m,true,1,20,true,true,0,.016f);assert(m.morph==1);
 for(int i=0;i<100;i++)slfm_motion(&m,false,0,20,false,false,5,.016f);assert(!m.detail&&m.zoom==1&&m.morph==0);
 for(int i=0;i<100;i++)slfm_motion(&m,true,0,1,true,true,0,.016f);assert(m.morph==1&&m.view==0);
 assert(slfm_wrap(-2,20)==18);assert(slfm_near(19,0,20)==20);puts("PASS: dial centers newest item, zoom, full-image expansion, reverse before advancing, one-photo loop");}
'''); exe=Path(tmp)/'test';subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
