#pragma once
/* CPU-only JPEG decode; the worker owns these buffers until its done flag.
   No global gallery preview state or GPU calls are touched here. */
/* Keep only two decoded scanlines; the tiled output is the sole large buffer.
 * A failure stage distinguishes memory pressure from a malformed JPEG. */
static char slf_decodeFailure[80];
static unsigned char *slf_decodePreview(const char *path,float *aspect){
 FILE *f=fopen(path,"rb");
 if(!f){snprintf(slf_decodeFailure,sizeof(slf_decodeFailure),"JPEG file open failed");return NULL;}
 struct jpeg_decompress_struct j={0};ShareJpegError e={0};
 unsigned char *volatile gpu=NULL;volatile bool made=false,ok=false;
 const char *volatile stage="JPEG header failed";
 j.err=jpeg_std_error(&e.pub);e.pub.error_exit=shareJpegFatal;e.pub.emit_message=shareJpegMessage;
 if(setjmp(e.jump))goto finish;
 jpeg_create_decompress(&j);made=true;jpeg_stdio_src(&j,f);
 if(jpeg_read_header(&j,TRUE)!=JPEG_HEADER_OK)goto finish;
 stage="JPEG decompression failed";
 j.scale_num=1;j.scale_denom=2;j.out_color_space=JCS_RGB;
 jpeg_calc_output_dimensions(&j);
 if(!j.output_width||!j.output_height||j.output_width>4096||j.output_height>4096)goto finish;
 if(!jpeg_start_decompress(&j))goto finish;
 unsigned w=j.output_width,h=j.output_height;
 if(!w||!h||w>4096||h>4096||j.output_components!=3)goto finish;
 stage="JPEG preview allocation failed";
 gpu=linearAlloc(PREVIEW_W*PREVIEW_H*4);if(!gpu)goto finish;
 JSAMPARRAY rows=(*j.mem->alloc_sarray)((j_common_ptr)&j,JPOOL_IMAGE,w*3,2);
 stage="JPEG scanline failed";
 unsigned x0m[PREVIEW_W],x1m[PREVIEW_W],xm[PREVIEW_W];float txm[PREVIEW_W];
 for(unsigned x=0;x<PREVIEW_W;x++){float fx=fmaxf(0,((float)x+.5f)*w/PREVIEW_W-.5f);unsigned a=(unsigned)fx;x0m[x]=a*3;x1m[x]=(a+1<w?a+1:a)*3;txm[x]=fx-a;xm[x]=((x&1)|((x&2)<<1)|((x&4)<<2))+(x/8)*64;}
 for(unsigned y=0;y<PREVIEW_H;y++){
  float fy=fmaxf(0,((float)y+.5f)*h/PREVIEW_H-.5f);unsigned y0=(unsigned)fy,y1=y0+1<h?y0+1:y0;float ty=fy-y0;
  while(j.output_scanline<=y1){JSAMPROW row=rows[j.output_scanline&1];if(jpeg_read_scanlines(&j,&row,1)!=1)goto finish;}
  const unsigned char *a=rows[y0&1],*b=rows[y1&1];unsigned ym=((y&1)<<1)|((y&2)<<2)|((y&4)<<3);unsigned row=((y/8)*(PREVIEW_W/8)*64+ym)*4;
  for(unsigned x=0;x<PREVIEW_W;x++){unsigned char *dst=(unsigned char*)gpu+row+xm[x]*4;float tx=txm[x];dst[0]=255;for(int k=0;k<3;k++){float top=a[x0m[x]+k]*(1-tx)+a[x1m[x]+k]*tx,bot=b[x0m[x]+k]*(1-tx)+b[x1m[x]+k]*tx;dst[3-k]=(unsigned char)(top*(1-ty)+bot*ty+.5f);}}
 }
 while(j.output_scanline<h){JSAMPROW row=rows[j.output_scanline&1];if(jpeg_read_scanlines(&j,&row,1)!=1)goto finish;}
 stage="JPEG truncated or invalid";
 if(!jpeg_finish_decompress(&j)||e.warnings)goto finish;
 if(aspect)*aspect=(float)j.image_width/j.image_height;
 ok=true;
finish:
 if(made)jpeg_destroy_decompress(&j);
 fclose(f);
 if(!ok){if(gpu)linearFree((void*)gpu);gpu=NULL;snprintf(slf_decodeFailure,sizeof(slf_decodeFailure),"%s",stage);}
 else slf_decodeFailure[0]=0;
 return (unsigned char*)gpu;
}
static unsigned char *slf_decodeLeft=NULL,*slf_decodeRight=NULL;static float slf_decodeAspect;
static void slf_releaseDecoded(void){if(slf_decodeLeft)linearFree(slf_decodeLeft);if(slf_decodeRight)linearFree(slf_decodeRight);slf_decodeLeft=slf_decodeRight=NULL;}
static bool slf_uploadDecoded(C3D_Tex *tex,unsigned char*data){if(!data||!C3D_TexInit(tex,PREVIEW_W,PREVIEW_H,GPU_RGBA8))return false;C3D_TexUpload(tex,data);C3D_TexSetFilter(tex,GPU_LINEAR,GPU_LINEAR);return true;}
