#!/usr/bin/env python3
"""Check actual ribbon mesh coordinates and shared seams, not GPU rasterization."""
from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]
s=(root/'source/slhome.h').read_text()
code=r'''
#include <math.h>
#include <assert.h>
#include <stdio.h>
#define SLH_SPLASH_BTM_BACK_SHADOW 1
#define SLH_RIBBON 2
static float slh_ribbon,slh_ribbonY,slh_returnAge;
static int slh_ribbonReleased;
static float slh_clamp(float x,float a,float b){return fminf(b,fmaxf(a,x));}
static float slh_smooth(float x){x=slh_clamp(x,0,1);return x*x*(3-2*x);}
typedef struct{int id;float u,v,x,y;} Vertex;
static Vertex q[49][4];static int count;static int whole;
static Vertex slh_vertex(int id,float u,float v,float x,float y,float w,float a){(void)w;(void)a;return (Vertex){id,u,v,x,y};}
static void slh_quad(Vertex a,Vertex b,Vertex c,Vertex d){assert(count<49);q[count][0]=a;q[count][1]=b;q[count][2]=c;q[count++][3]=d;}
static void slh_sprite(int id,float x,float y,float a){assert(id==2&&x==168&&y==15&&a==1);whole++;}
'''+s[s.index('static float slh_ribbonCurve'):s.index('static void slh_draw(void)')]+r'''
static float area(Vertex a,Vertex b,Vertex c){return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
static void check(float pull,float dy){count=whole=0;slh_ribbon=pull;slh_ribbonY=dy;slh_drawRibbon();if(pull<.5f&&fabsf(dy)<.5f&&!slh_ribbonReleased){assert(whole==1&&count==0);return;}assert(count==49&&whole==0);
 for(int i=0;i<48;i++){assert(q[i][1].x==q[i+1][0].x&&q[i][1].y==q[i+1][0].y&&q[i][2].x==q[i+1][3].x&&q[i][2].y==q[i+1][3].y&&q[i][1].u==q[i+1][0].u);}
 for(int i=0;i<49;i++){assert(area(q[i][0],q[i][1],q[i][2])>0&&area(q[i][0],q[i][2],q[i][3])>0);assert(q[i][0].id==2);}
 assert(q[0][0].u==0&&q[23][1].u==118&&q[47][1].u==120&&q[48][1].u==134);assert(fabsf((q[0][0].x+q[0][3].x)*.5f-(168-pull))<.001f);assert(fabsf(q[47][1].x-288)<.001f&&fabsf(q[48][1].x-302)<.001f);assert(fabsf(q[47][1].y-15)<.001f);
}
int main(void){check(0,0);for(int p=0;p<=120;p+=2)for(int y=-65;y<=95;y+=2){if(y<-fminf(65,14+p)||y>fminf(95,14+p))continue;check(p,y);}slh_ribbonReleased=1;for(int a=1;a<=40;a++){slh_returnAge=a*.02f;for(int p=0;p<=120;p+=4)for(int y=-65;y<=95;y+=4){if(y<-fminf(65,14+p)||y>fminf(95,14+p))continue;check(p,y);}}puts("PASS: intact rest ribbon, single continuous UV strip, identical shared vertices, positive triangle areas, fixed cap");}

'''
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'test.c';p.write_text(code);subprocess.run(['gcc','-std=c11','-O2',str(p),'-lm','-o',d+'/test'],check=True);subprocess.run([d+'/test'],check=True)
