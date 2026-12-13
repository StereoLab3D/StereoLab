#!/usr/bin/env python3
from pathlib import Path
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include <assert.h>
#include <stdio.h>
#include "slswirl_math.h"
int main(void){SwNoiseCell cell={0};for(int y=-24;y<24;y++)for(int x=-24;x<24;x++){float a=x*.73f,b=y*.83f;assert(sw_noise(a,b)==sw_noiseCell(a,b,&cell));assert(sw_noise(a+1,b)==sw_noiseCell(a+1,b,&cell));assert(sw_noise(a+1,b-1)==sw_noiseCell(a+1,b-1,&cell));assert(sw_noise(a,b)==sw_noiseCell(a,b,&cell));}SwNoiseCell cells[9]={0};for(int d=0;d<3;d++){for(int y=0;y<30;y++)for(int x=0;x<60;x++){float a=x*.063f-1.7f,b=y*.072f-1.f;assert(sw_field(a,b,7,d)==sw_fieldCached(a,b,7,d,cells));}}float w[4]={42,18,28,12};int counts[4]={0};for(int y=0;y<120;y++)for(int x=0;x<200;x++){float p=sw_field((x/200.f-.5f)*3.4f,(y/120.f-.5f)*2.04f,7,1);assert(isfinite(p)&&p>=0&&p<=1);int c=sw_band(p,w);assert(c>=0&&c<=3);counts[c]++;}for(int i=0;i<4;i++)assert(counts[i]>0);float only[4]={0,0,0,100};assert(sw_band(0,only)==3&&sw_band(1,only)==3);for(int j=0;j<8;j++)for(int t=0;t<1000;t++){float v=sw_drift(1,t*.1f,j,.5f,2);assert(v>=.5f&&v<=2&&fabsf(v-sw_drift(1,t*.1f+.01f,j,.5f,2))<.01f);}assert(sw_smooth(-1)==0&&sw_smooth(1)==1);for(int i=0;i<=12;i++)for(int j=0;j<=8;j++){float u=i/12.f,v=j/8.f,dx,dy;sw_meshOffset(u,v,3,&dx,&dy);assert(isfinite(dx)&&isfinite(dy)&&fabsf(dx)<=8&&fabsf(dy)<=6);if(i==0||i==12||j==0||j==8)assert(dx==0&&dy==0);float dx2,dy2;sw_meshOffset(u,v,3.01f,&dx2,&dy2);assert(fabsf(dx2-dx)<.2f&&fabsf(dy2-dy)<.2f);}puts("PASS: bounded procedural field, flat palette bands, smooth parameter drift and transitions");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
