#!/usr/bin/env python3
"""Check the shared native frame against the authored mockup's pixel bounds."""
from pathlib import Path
from source_view import main_source
import subprocess,tempfile
root=Path(__file__).resolve().parents[1]
main=main_source(root);detail=(root/'source/slsdetail.h').read_text()
assert 'slmb_frame(x,y,.19f)' in main and 'slmb_frame(x,y,.3f)' in detail
assert 'C3D_SetScissor(GPU_SCISSOR_NORMAL,240-217,0,240-28,320)' in detail
assert 'y=roundf(y)+3' in main and 'py+ph-(density==2?11:10)' in main
src=r'''
#include <assert.h>
#include <stdio.h>
static int pix[35][57];
#define C2D_Color32(r,g,b,a) (r==255?2:1)
static void C2D_DrawRectSolid(float x,float y,float z,float w,float h,int c){
 (void)z;for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++){assert(i>=0&&i<57&&j>=0&&j<35);pix[j][i]=c;}
}
#include "sl_minibox_frame.h"
int main(void){
 slmb_frame(0,0,.2f);C2D_DrawRectSolid(SLMB_X,SLMB_Y,.3f,SLMB_PW,SLMB_PH,3);
 for(int y=0;y<35;y++)for(int x=0;x<57;x++){
  int expected=(x>=6&&x<=51&&y>=6&&y<=29)?3:(x>=5&&x<=52&&y>=5&&y<=30)?2:(x>=4&&x<=53&&y>=4&&y<=31)?1:0;
  assert(pix[y][x]==expected);
 }
 assert(SLMB_STEP_X-SLMB_W==3&&SLMB_STEP_Y-SLMB_H==4);
 puts("PASS: native 57x35 frame, symmetric 1px borders, 46x24 photo, 3px/4px spacing");
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(src);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p),'-o',str(exe)],check=True);subprocess.run([str(exe)],check=True)
