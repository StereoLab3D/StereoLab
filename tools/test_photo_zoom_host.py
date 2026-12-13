#!/usr/bin/env python3
"""Native aspect defaults and unchanged export zoom scale."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
code=r'''
#include <assert.h>
#include <stdbool.h>
#include <math.h>
#include "slphoto_zoom.h"
static int near(float a,float b){return fabsf(a-b)<.001f;}
int main(void){
 const float ratios[]={4.f/3.f,16.f/9.f,21.f/9.f,3.f/4.f,5.f/3.f};
 for(int i=0;i<5;i++){
  float a=ratios[i],z=slphoto_default_zoom(a,false),s=slphoto_scale(a,z,false);
  assert(240*a*s<=400.001f && 240*s<=240.001f);
  assert(near(slphoto_percent(a,z,false),100));
  assert(near(slphoto_scale(a,2,false),1.08f*fmaxf(1.f,400.f/(240.f*a))));
  assert(near(slphoto_scale(a,0,false),1));
  assert(slphoto_default_zoom(a,true)==0);
 }
 assert(near(240*slphoto_scale(16.f/9,-1,false),225));
 assert(near(240*(16.f/9)*slphoto_scale(16.f/9,-1,false),400));
 assert(slphoto_percent(16.f/9,0,false)>100);
 assert(near(slphoto_percent(4.f/3,1,false),125));
 return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d); (p/'test.c').write_text(code)
 subprocess.run(['cc','-std=c11','-I',str(root/'source'),str(p/'test.c'),'-lm','-o',str(p/'test')],check=True)
 subprocess.run([str(p/'test')],check=True)
print('PASS: native full-image fit, 100% default and unchanged manual/export zoom scale')
