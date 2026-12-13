#pragma once
/* Raw LZ4 block, bounded decoder; no new devkitPro dependency. The generated
   asset's exact output size is known from its dimensions. */
static bool slasset_decode(const unsigned char *src,size_t n,unsigned char *dst,size_t cap){
 size_t i=0,o=0;
 while(i<n){unsigned token=src[i++];size_t lit=token>>4,match=token&15;
  if(lit==15){unsigned x;do{if(i>=n)return false;x=src[i++];if(lit>cap||x>cap-lit)return false;lit+=x;}while(x==255);}
  if(lit>n-i||lit>cap-o)return false;
  memcpy(dst+o,src+i,lit);i+=lit;o+=lit;
  if(i==n)return o==cap;
  if(n-i<2)return false;
  unsigned offset=src[i]|((unsigned)src[i+1]<<8);i+=2;
  if(!offset||offset>o)return false;
  if(match==15){unsigned x;do{if(i>=n)return false;x=src[i++];if(match>cap||x>cap-match)return false;match+=x;}while(x==255);}
  match+=4;if(match>cap-o)return false;
  for(size_t k=0;k<match;k++){dst[o]=dst[o-offset];o++;}
 }
 return false;
}
static bool slasset_read(const char *path,void *dst,size_t cap){
 FILE*f=fopen(path,"rb");if(!f)return false;
 if(fseek(f,0,SEEK_END)!=0){fclose(f);return false;}long n=ftell(f);
 if(n<=0||(size_t)n>cap+cap/255+32||fseek(f,0,SEEK_SET)!=0){fclose(f);return false;}
 unsigned char *raw=malloc((size_t)n);if(!raw){fclose(f);return false;}
 bool ok=fread(raw,1,(size_t)n,f)==(size_t)n;fclose(f);
 if(ok)ok=slasset_decode(raw,(size_t)n,dst,cap);
 free(raw);return ok;
}
