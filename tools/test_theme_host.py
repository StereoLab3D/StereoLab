#!/usr/bin/env python3
"""Run the actual palette mixer; verify no repeated alpha compositing."""
from pathlib import Path
import tempfile,subprocess
r=Path(__file__).resolve().parents[1];s=(r/'source/slhome.h').read_text();func=s[s.index('static void slh_updateTheme(void)'):s.index('static SLHVertex *slh_vertices')]
pre=r'''
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#define SLT_BYTES 4
static unsigned char raw[40],out[4];static unsigned char *slh_themePixels=raw;
static struct {void *data;} slh_themeTex={out};static float slh_colorWeights[10];static int slh_themeLast[10]={-1};
#define C3D_TexFlush(x) ((void)0)
'''
post=r'''
int main(void){for(int i=0;i<10;i++){raw[i*4]=128;raw[i*4+1]=i*10;raw[i*4+2]=30;raw[i*4+3]=60;}
slh_colorWeights[0]=1;slh_updateTheme();assert(out[0]==128&&out[1]==0);
slh_colorWeights[0]=.5;slh_colorWeights[2]=.5;slh_updateTheme();assert(out[0]==128&&out[1]==10&&out[2]==30&&out[3]==60);
for(int j=0;j<1000;j++){float sum=0;for(int i=0;i<10;i++){slh_colorWeights[i]=(float)((i*17+j*13)%101);sum+=slh_colorWeights[i];}for(int i=0;i<10;i++)slh_colorWeights[i]/=sum;slh_updateTheme();assert(out[0]==128&&out[2]==30&&out[3]==60);}
puts("PASS: palette interpolation retains alpha across single and mixed colors");}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+func+post);subprocess.run(['cc','-O2',str(p),'-lm','-o',d+'/test'],check=True);subprocess.run([d+'/test'],check=True)
