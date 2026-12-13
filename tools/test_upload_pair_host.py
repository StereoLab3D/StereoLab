#!/usr/bin/env python3
from pathlib import Path
from source_view import main_source
import re,tempfile,subprocess
from PIL import Image,ImageDraw
root=Path(__file__).resolve().parents[1];s=main_source(root)
def fn(name):
 m=re.search(r'^static [^\n]+ '+name+r'\([^;\n]*\) *\{',s,re.M);assert m,name
 i=m.end();depth=1
 while depth:depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[m.start():i]
with tempfile.TemporaryDirectory() as d:
 p=Path(d);exif=Image.Exif();exif[271]='Nintendo';exif[272]='Nintendo 3DS'
 for eye in range(2):
  im=Image.new('RGB',(480,360),(40,90,140));ImageDraw.Draw(im).rectangle((80+eye*5,65,260+eye*5,260),fill=(180,90,40));im.save(p/f'{eye}.jpg',exif=exif,quality=90)
 c=p/'test.c';c.write_text('#include <stdio.h>\n#include <stdbool.h>\n#include <string.h>\n#include <assert.h>\n'+'\n'.join(fn(n) for n in ['shareMpoFirstJpegSize','secondJpegOffset','put16','put32','copyStream','makeStereoMpo'])+'\nint main(int argc,char**argv){assert(makeStereoMpo(argv[1],argv[2],argv[3],NULL));assert(secondJpegOffset(argv[3])>0);return 0;}')
 exe=p/'test';subprocess.run(['cc','-std=c11',str(c),'-o',str(exe)],check=True);subprocess.run([str(exe),str(p/'0.jpg'),str(p/'1.jpg'),str(p/'pair.mpo')],check=True)
 worker=(root/'cloudflare-studio/src/worker.mjs').as_uri();mpo=(root/'cloudflare-studio/src/mpo.mjs').as_uri()
 js=f'''import assert from 'node:assert/strict';import {{readFileSync}} from 'node:fs';import {{jpegSize}} from {worker!r};import {{splitMpo}} from {mpo!r};const b=readFileSync(process.argv[1]);assert.throws(()=>splitMpo(b,jpegSize));const eyes=splitMpo(b,jpegSize,true);for(const eye of eyes){{assert.deepEqual(jpegSize(eye),{{width:480,height:360}});assert.ok(!Buffer.from(eye).includes(Buffer.from('Nintendo')));}}assert.throws(()=>splitMpo(readFileSync(process.argv[2]),jpegSize,true));'''
 subprocess.run(['node','--input-type=module','-e',js,str(p/'pair.mpo'),str(p/'0.jpg')],check=True)
print('PASS: actual C stereo-pair packer and Worker parser accept cropped edited MPO; single JPEG rejected; public metadata stripped')
