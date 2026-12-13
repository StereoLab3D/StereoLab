#!/usr/bin/env python3
"""Exercise actual C settings writers/readers, including old biome files."""
from pathlib import Path
import subprocess, tempfile, os, shutil
root=Path(__file__).resolve().parents[1]
ns={'__file__':str(root/'tools/test_wallpaper_ui_host.py')}
exec((root/'tools/test_wallpaper_ui_host.py').read_text().split("code=base+r'''",1)[0],ns)
code=ns['base']+r'''
int main(void){
 SLSScenePrefs s=slsettings_readScene();assert(slsettings_sceneValid(&s));
 assert(slsettings_writeScene(&s));SLSScenePrefs r=slsettings_readScene();assert(!memcmp(&s,&r,sizeof s));
 assert(slsettings_writeScene(&s));assert(rename(SL_SOCIAL_SCENE_PREF,SL_SOCIAL_SCENE_PREF ".bak")==0);
 FILE*f=fopen(SL_SOCIAL_SCENE_PREF,"w");assert(f);fputs("bad\n",f);fclose(f);r=slsettings_readScene();assert(!memcmp(&s,&r,sizeof s));
 assert(slsettings_writeScene(&s));
 slbm_load();slbm_save();
 FILE *p=fopen(SL_BIOME_PACK,"r");assert(p);char line[128];int sections=0;while(fgets(line,sizeof line,p))if(!strncmp(line,"@SLSECTION ",11))sections++;fclose(p);assert(sections==12);
 puts("PASS: scene preferences, backup fallback and twelve biome sections");return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
 d=Path(d); settings=d/'sdmc:/3ds/StereoLab/data/settings';settings.mkdir(parents=True)
 fixture=os.environ.get('SL_BIOME_TEST_DIR')
 if fixture:
  for p in Path(fixture).glob('biomes*_settings.txt'):shutil.copyfile(p,settings/p.name)
  for name in ['biomes_settings.txt','social_scene.txt','social_autoload.txt']:
   p=Path(fixture)/name
   if p.exists():shutil.copyfile(p,settings/name)
 else:
  (settings/'social_scene.txt').write_text('12 45 3 2 80\n');(settings/'social_autoload.txt').write_text('0\n')
 originals={p.name:p.read_bytes() for p in settings.iterdir()}
 p=d/'test.c';p.write_text(code);exe=d/'test';subprocess.run(['cc','-std=c11','-O1','-Werror=implicit-function-declaration','-I',str(root/'source'),str(p),'-lm','-o',str(exe)],check=True)
 subprocess.run([str(exe)],cwd=d,check=True); pack=settings/'biomes.cfg';first=pack.read_bytes()
 subprocess.run([str(exe)],cwd=d,check=True);assert pack.read_bytes()==first,'biome save/load round trip changed values'
 shutil.copyfile(pack,settings/'biomes.cfg.bak');pack.write_text('SLBIOMEPACK1\n@SLSECTION biomes_settings.txt\ncorrupt\n')
 subprocess.run([str(exe)],cwd=d,check=True);assert pack.read_bytes()==first,'biome backup recovery changed values'
 for name,data in originals.items():assert (settings/name).read_bytes()==data,name
 print('PASS: stable biome round trip, truncated-pack recovery, unchanged legacy inputs')
