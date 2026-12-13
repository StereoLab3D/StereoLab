import re
from pathlib import Path
s=Path('source/slswirl.h').read_text(); a=s[s.index('static void sw_menuInput'):s.index('static void sw_menuDraw')]; b=s[s.index('static void sw_menuDraw'):s.index('static void sw_drawFps')]
def switches(s,expr):
 out=[]
 for m in re.finditer(r'switch\('+expr+r'\)\{',s):
  start=m.end(); depth=1;i=start; quote=False; esc=False
  while depth:
   c=s[i];i+=1
   if quote:
    if esc:esc=False
    elif c=='\\':esc=True
    elif c=='"':quote=False
   elif c=='"':quote=True
   elif c=='{':depth+=1
   elif c=='}':depth-=1
  out.append(s[start:i-1])
 return out
A=switches(a,'sw_row'); B=switches(b,'i'); print(len(A),len(B)); menus=[9,8,6,7,3,4,5,2]
def cases(s):
 ms=list(re.finditer(r'case (\d+):|default:',s));d={};pending=[]
 for i,m in enumerate(ms):
  k=int(m[1]) if m[1] else 23; chunk=s[m.end():ms[i+1].start() if i+1<len(ms) else len(s)];pending.append(k)
  if chunk.strip():
   for p in pending:d[p]=chunk
   pending=[]
 return d
for menu,ac,bc in zip(menus,A,B):
 print('MENU',menu)
 for row,t in cases(ac).items():
  print(row,t[:145])
# generate actual row metadata and formatter, preserving legacy names and option text.
extra={ 'ob_seed':('1','4294967295.0','1'), 'fl_seed':('1','4294967295.0','1'), 'ob_palette':('-1','10','1'),'lf_palette':('-1','10','1'),'ob_pixelSize':('48','80','16'),'dm_blockSize':('0','16','1'),'sw_staticScroll':('-1','1','1'),'fl_spacing':('6','14','1'),'sw_staticSignal':('0','1','1')}
rows=[]; fmt=[]
for menu,ac,bc in zip(menus,A,B):
 fmt.append(f'case {menu}: switch(i){{'+bc+'}break;')
 for row,t in sorted(cases(ac).items()):
  var=re.search(r'\b((?:fw|ob|dm|lf|fl|sw|bl|slbm|slpng)_[A-Za-z0-9_]+(?:\[sw_row-2\])?)\s*=(?!=)',t).group(1).replace('sw_row-2',str(row-2))
  action=menu==4 and row==10
  v=var
  if action:lo,hi,step='0','0','0'
  elif var in extra:lo,hi,step=extra[var]
  elif '!'+var in t:lo,hi,step='0','1','1'
  elif (m:=re.search(r'sw_clamp\(.*?,\s*([.\d]+f?),\s*([.\d]+f?)\)',t)):
   lo,hi=m.groups();m2=re.search(r'(?:\bdir|\bd)\*([.\d]+f?)',t);step=m2[1] if m2 else '1'
   if var in ['dm_resolveSpread','dm_frozenSeconds']:step='.1f'
  elif (m:=re.search(r'%([A-Z_0-9]+)',t)):
   hi=m[1]+'-1';lo='0';step='1'
   if var in ['sw_capNew','sw_capOld','sw_capField','lf_fieldCap','fl_fieldCap','dm_fpsCap']:step='5';hi='30' if var=='dm_fpsCap' else '60'
  else:raise ValueError((menu,row,var,t))
  # enum/toggle slider selection; seed sliders use buttons only. special block sizes discrete.
  if var=='fl_width': step='2'
  rows.append((menu,row,var,lo,hi,step,action))
# Include explicit formatter and bounds/get/set generated from current settings.
out=['/* Wallpaper setting rows, derived from the existing adjustment menu. */','#pragma once','static int wpu_count(int m){switch(m){'+''.join(f'case {m}:return {len(cases(a))};' for m,a in zip(menus,A))+'default:return 0;}}', 'static void wpu_line(int m,int i,char line[80]){line[0]=0;switch(m){'+''.join(fmt).replace('sizeof line','80')+'}}']
out.append('typedef struct {double value,lo,hi,step;bool action;} WpuValue;')
out.append('static WpuValue wpu_value(int m,int i){switch(m){')
for m in menus:
 out.append(f'case {m}:switch(i){{')
 for menu,row,var,lo,hi,step,action in rows:
  if menu==m:out.append(f'case {row}:return (WpuValue){{{var},{lo},{hi},{step},{str(action).lower()}}};')
 out.append('}break;')
out.append('}return (WpuValue){0,0,0,0,true};}')
out.append('static bool wpu_set(int m,int i,double v){WpuValue r=wpu_value(m,i);if(r.action||!isfinite(v)||v<r.lo-.00001||v>r.hi+.00001)return false;v=fmax(r.lo,fmin(r.hi,v));switch(m){')
for m in menus:
 out.append(f'case {m}:switch(i){{')
 for menu,row,var,lo,hi,step,action in rows:
  if menu!=m or action:continue
  cond=''
  if var=='bl_hearts':cond='if(!(wp_unlockMask&4)&&v!=0)return false;'
  if var=='dm_blockSize':cond='if(v!=0&&v!=2&&v!=4&&v!=8&&v!=16)return false;'
  if var=='ob_pixelSize':cond='if(v!=48&&v!=64&&v!=80)return false;'
  if var in ('fl_width','sw_staticLayers'):cond='if((int)v%2!=1)return false;'
  out.append(f'case {row}:{cond}{var}=v;return true;')
 out.append('}break;')
out.append('}return false;}')
Path('source/slwallpaper_rows.h').write_text('\n'.join(out)+'\n')
