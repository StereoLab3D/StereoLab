#!/usr/bin/env python3
"""Exercise native three-page settings routing using the existing social host stubs."""
from pathlib import Path
import ast, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
module=ast.parse((root/'tools/test_social_host.py').read_text())
pre=next(ast.literal_eval(n.value) for n in module.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='pre' for t in n.targets))
s=(root/'source/slsocial.h').read_text().replace('#include "slfeed_net.h"', '#include "slfeed_net.h"\n#define SL_SOCIAL_CACHE_UI 1\n#define C2D_DrawCircleSolid(...) ((void)0)\nstatic u32 blue=1,dark=2;\nstatic int slf_prefMode=1,slf_prefCount=10,slf_prefDone=2,slf_prefTotal=2,slf_prefRun=0,slf_thread=0,slf_job=0;\nstatic unsigned long long slf_prefBytes=0;\nstatic void slf_prefLoad(void){}\nstatic void slf_prefApply(int m,int n){slf_prefMode=m;slf_prefCount=n;}\nstatic void slf_prefTick(void){}\n')
post=r'''
static void tick(u32 d,u32 h,u32 u){clockms+=16;sls_input(d,h,u);}
static void tap(int x,int y){pos=(touchPosition){x,y};tick(KEY_TOUCH,KEY_TOUCH,0);tick(0,0,KEY_TOUCH);}
int main(void){
 mkdir("sdmc:",0777);mkdir("sdmc:/3ds",0777);mkdir("sdmc:/3ds/StereoLab",0777);mkdir("sdmc:/3ds/StereoLab/data",0777);mkdir("sdmc:/3ds/StereoLab/data/settings",0777);
 sls_ready=true;assert(sls_begin());for(int i=0;i<80;i++)tick(0,0,0);
 ss84_openSettings();assert(ss99_page==0);sls_bottom();
 tap(30,111);assert(ss99_page==1);sls_bottom();
 int old=ss99_mode;tap(153,65);assert(ss99_mode==(old+1)%3);assert(slf_prefMode==old);
 tap(50,106);assert(ss99_count==5);tap(153,147);assert(sls_statDraft==sls_cacheDraft);
 tap(80,170);tick(0,0,0);assert(slf_prefMode==ss99_mode&&slf_prefCount==ss99_count&&slfc_policy==sls_cacheDraft);
 tap(30,132);assert(ss99_page==2&&sls_sceneSettings);sls_bottom();
 tick(KEY_B,KEY_B,0);assert(ss99_page==0&&sls_settings&&!sls_sceneSettings);
 tick(KEY_L,KEY_L,0);assert(ss99_page==2);tick(KEY_R,KEY_R,0);assert(ss99_page==0);
 tick(KEY_B,KEY_B,0);assert(!sls_settings);
 puts("PASS: settings page dots, shoulder cycling, cache draft/apply, scene navigation and rendering calls");return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(pre+s+post);exe=Path(d)/'test';subprocess.run(['cc','-std=c11','-O2','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True);subprocess.run([str(exe)],cwd=d,check=True)
