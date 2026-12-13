#!/usr/bin/env python3
"""Check exact C decoder output against generated ROMFS assets and bad inputs."""
from pathlib import Path
import tempfile,subprocess,ctypes,lz4.block,re
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'t.c';p.write_text('#include <stdbool.h>\n#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n#include "slasset_unpack.h"\nbool decode(const unsigned char*s,size_t n,unsigned char*d,size_t cap){return slasset_decode(s,n,d,cap);}\n')
 so=Path(d)/'t.so';subprocess.run(['cc','-shared','-fPIC','-O2','-I',str(root/'source'),str(p),'-o',str(so)],check=True)
 fn=ctypes.CDLL(str(so)).decode;fn.argtypes=[ctypes.c_void_p,ctypes.c_size_t,ctypes.c_void_p,ctypes.c_size_t];fn.restype=ctypes.c_bool
 for file,n in [('romfs/social/mini.bin',128*64*4),('romfs/social/detail-live.bin',1024*256*4),('romfs/social/atlas.bin',1024*512*4),('romfs/social/font.bin',1024*512),('romfs/social/community-popup.bin',128*64*4),('romfs/social/scene-art.bin',128*128*4),('romfs/splash_bottom/theme.bin',256*128*4*10),('romfs/splash_bottom/atlas.bin',512*1024*4)]:
  b=(root/file).read_bytes();expected=lz4.block.decompress(b,uncompressed_size=n);out=ctypes.create_string_buffer(n)
  assert fn(b,len(b),out,n) and out.raw==expected
  assert not fn(b,len(b)-1,out,n)
  assert not fn(b,len(b),out,n-1)
  print('PASS:',file,len(b),'compressed ->',n,'exact bytes; truncated/undersized rejected')
 for b in (b'\x00\x00\x00',b'\xff',b'\x01\x01\x00'):
  assert not fn(b,len(b),ctypes.create_string_buffer(16),16)
