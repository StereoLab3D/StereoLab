#pragma once
/* Public Biomes controls. The existing scene files remain authoritative;
 * geometry, mesh placement, emit volumes and debug parameters are untouched. */
static int wpu_biome=0;
static uint32_t wpu_biomeDirty=0;
static const char *const wpu_biomeNames[SLBM_COUNT]={"Desert","Volcano","Savannah","Autumn","Mountain","Jungle","Forest","Snow","Underwater","City 1","City 2"};
enum { WBB_NONE, WBB_FLOAT, WBB_INT, WBB_BOOL, WBB_WEATHER, WBB_SELECT, WBB_PREVIEW };
enum { WBF_NUM, WBF_PERCENT, WBF_SECONDS, WBF_SWITCH, WBF_PATH, WBF_RAIN, WBF_SUN, WBF_STYLE, WBF_BIOME };
typedef struct {const char *label,*help;void *ptr;double lo,hi,step;int type,format;} WpuBiomeRow;
static int wpu_biomeWeather(int b,int slot){
 switch(b){
 case SLBM_AUTUMN:return slot==0?SLBM_FALL_LEAF:-1;
 case SLBM_MOUNTAIN:case SLBM_JUNGLE:case SLBM_FOREST:return slot==0?SLBM_FALL_LEAF:SLBM_FALL_FLOWER;
 case SLBM_SNOW:return slot==0?SLBM_SNOW_NEAR:SLBM_SNOW_FAR;
 case SLBM_UNDERWATER:return slot==0?SLBM_BUBBLE:-1;
 case SLBM_CITY:case SLBM_CITY2:return slot==0?SLBM_FALL_LEAF:-1;
 default:return -1;
 }
}
static WpuBiomeRow wpu_biomeRow(int i){
 int b=wpu_biome;SLBiomePreset *p=&slbm_preset[b];bool city=b==SLBM_CITY||b==SLBM_CITY2,water=b==SLBM_UNDERWATER;
 #define BR(label,help,field,lo,hi,step,type,fmt) return (WpuBiomeRow){label,help,&(field),lo,hi,step,type,fmt}
 #define BF(label,help,field,lo,hi,step,fmt) BR(label,help,field,lo,hi,step,WBB_FLOAT,fmt)
 #define BI(label,help,field,lo,hi,step,fmt) BR(label,help,field,lo,hi,step,WBB_INT,fmt)
 #define BB(label,help,field) BR(label,help,field,0,1,1,WBB_BOOL,WBF_SWITCH)
 switch(i){
 case 0:BR("Edit Biome","Choose which landscape to edit. This does not load it or change automatic cycling.",wpu_biome,0,SLBM_COUNT-1,1,WBB_SELECT,WBF_BIOME);
 case 1:return (WpuBiomeRow){"Preview Biome","Show the selected landscape now. Automatic cycling retains its current setting.",NULL,0,0,1,WBB_PREVIEW,WBF_NUM};
 case 2:BB("Auto Cycle","Automatically travel between different biomes. Off keeps the current landscape.",slbm_auto);
 case 3:BF("Cycle Time","Seconds per biome before traveling to the next one.",slbm_cycleSeconds,10,300,5,WBF_SECONDS);
 case 4:BB("Transitions","Blend scenery and colors between biomes rather than changing abruptly.",slbm_transitions);
 case 5:BF("Blend Time","Requested transition duration. The renderer limits it to part of the cycle.",slbm_transitionSeconds,1,120,1,WBF_SECONDS);
 case 6:BB("Color Variation","Allow alternate palettes while traveling between biomes.",slbm_altColors);
 case 7:BF("Color Chance","Probability of choosing an alternate palette at the next biome change.",slbm_altChance,0,1,.05,WBF_PERCENT);
 case 8:BF("Low Terrain","Minimum terrain height for this biome.",p->minHeight,0,.9,.025,WBF_NUM);
 case 9:BF("High Terrain","Maximum terrain height for this biome.",p->maxHeight,0,.9,.025,WBF_NUM);
 case 10:BF("Roughness","Higher values create more irregular terrain.",p->roughness,0,1,.05,WBF_PERCENT);
 case 11:if(city){BF("Buildings","Controls the density of the city skyline.",slbm_cityDensity[b],0,2,.05,WBF_PERCENT);}else{BF("Scenery Density","Multiplier for scenery spawning in this biome. Higher values may increase rendering cost.",slbm_biomeDensity[b],0,10,.1,WBF_PERCENT);}
 case 12:if(!water){BF("Path Chance","Probability of a central path on the next biome entry.",p->roadChance,0,1,.05,WBF_PERCENT);}break;
 case 13:if(!water){BF("Path Width","Width of the central road, river or ice strip.",p->centerWidth,0,2,.05,WBF_NUM);}break;
 case 14:if(!water){BI("Path Type","Choose a road, river or ice strip for this landscape.",p->centerType,0,2,1,WBF_PATH);}break;
 case 15:if(!water){BB("Backdrop","Show the distant background scenery for this biome.",slbm_bgEnabled[b]);}break;
 case 16:if(!water){BB("Clouds","Show clouds in this biome.",slbm_cloudEnabled[b]);}break;
 case 17:if(!water){BI("Cloud Count","Number of distant clouds. More clouds can increase rendering cost.",slbm_cloudCount[b],0,10,1,WBF_NUM);}break;
 case 18:if(!water){BI("Sun / Moon","Off, Sun, Moon or Clock: use the console time to choose the celestial object.",slbm_celestialChoice[b],0,3,1,WBF_SUN);}break;
 case 19:if(!water){BI("Rain","Auto uses Rain Chance and the existing rain emitter; On forces rain; Off disables it.",slbm_rainMode[b],0,2,1,WBF_RAIN);}break;
 case 20:if(!water){BF("Rain Chance","Chance of rain on the next entry when Rain is set to Auto.",p->rainChance,0,1,.05,WBF_PERCENT);}break;
 case 21:BF("Wind","Direction and strength of wind for weather particles across biomes.",slbm_wind,-1,1,.05,WBF_NUM);
 case 22:BF("Turbulence","Random movement of weather particles across biomes.",slbm_turbulence,0,1,.05,WBF_PERCENT);
 case 23:case 24:case 25:case 26:{
  if(water&&i==25){BF("Jellyfish Size","Scale of jellyfish in the underwater biome.",slbm_jellyBiomeScale[b],.01,100,.1,WBF_NUM);}
  int k=wpu_biomeWeather(b,(i-23)/2);if(k<0)break;
  static const char *const labels[]={"Rain","Near Snow","Far Snow","Leaves","Petals","Bubbles"};
  static const char *const rates[]={"Rain Interval","Near Interval","Far Interval","Leaf Interval","Petal Interval","Bubble Interval"};
  if(i==23||i==25){BR(labels[k],"Enable this biome's weather effect.",p->weather[k],0,4,1,WBB_WEATHER,WBF_SWITCH);}
  BF(rates[k],"Seconds between emission bursts. Lower values spawn particles more often.",slbm_spawnEvery[b][k],.02,30,.02,WBF_SECONDS);
 }
 case 27:if(!city){BB("Edge Scenery","Show the scenery along the sides of the landscape.",slbm_edgeEnabled[b]);}break;
 case 28:if(b==SLBM_DESERT){BF("Tumbleweeds","Chance of a tumbleweed at each rare-event opportunity.",slbm_tumbleChance[b],0,1,.05,WBF_PERCENT);}if(water){BF("Fish Density","Multiplier for fish spawning in the underwater biome.",slbm_fishBiomeDensity[b],0,12,.1,WBF_PERCENT);}if(city){BF("Crossings","Chance of a crossing in the city skyline.",slbm_cityCrossChance[b],0,1,.05,WBF_PERCENT);}break;
 case 29:if(city){BF("Street Scenery","Multiplier for trees and other street props, separate from skyline buildings.",slbm_biomeDensity[b],0,10,.1,WBF_PERCENT);}if(b==SLBM_DESERT){BI("Road Style","Choose paved road or dirt road.",slbm_roadStyle[b],0,1,1,WBF_STYLE);}if(water){BF("Fish Size","Scale of fish in the underwater biome.",slbm_fishBiomeScale[b],.01,100,.1,WBF_NUM);}break;
 case 30:BI("Geometry Budget","Maximum scenery vertices per frame across all biomes. Lower values may improve FPS.",slbm_vertexLimit,4000,28000,500,WBF_NUM);
 case 31:BI("Particle Limit","Maximum live weather particles across all biomes. Lower values may improve FPS.",slbm_maxParticles,4,150,1,WBF_NUM);
 }
 #undef BR
 #undef BF
 #undef BI
 #undef BB
 return (WpuBiomeRow){0};
}
static WpuValue wpu_biomeValue(int i){WpuBiomeRow r=wpu_biomeRow(i);double v=0;switch(r.type){case WBB_FLOAT:case WBB_WEATHER:v=*(float*)r.ptr;break;case WBB_INT:case WBB_SELECT:v=*(int*)r.ptr;break;case WBB_BOOL:v=*(bool*)r.ptr;break;default:break;}return (WpuValue){v,r.lo,r.hi,r.step,r.type==WBB_NONE||r.type==WBB_PREVIEW};}
static void wpu_biomeLine(int i,char line[80]){WpuBiomeRow r=wpu_biomeRow(i);WpuValue a=wpu_biomeValue(i);char val[32];if(!r.label){*line=0;return;}if(r.type==WBB_PREVIEW){snprintf(line,80,"%s",r.label);return;}switch(r.format){case WBF_SWITCH:snprintf(val,sizeof val,"%s",a.value>.001?"ON":"OFF");break;case WBF_PERCENT:snprintf(val,sizeof val,"%.0f%%",a.value*100);break;case WBF_SECONDS:snprintf(val,sizeof val,r.step<1?"%.2fs":"%.0fs",a.value);break;case WBF_PATH:snprintf(val,sizeof val,"%s",(const char*[]){"Road","River","Ice"}[(int)a.value]);break;case WBF_RAIN:snprintf(val,sizeof val,"%s",(const char*[]){"Auto","On","Off"}[(int)a.value]);break;case WBF_SUN:snprintf(val,sizeof val,"%s",(const char*[]){"Off","Sun","Moon","Clock"}[(int)a.value]);break;case WBF_STYLE:snprintf(val,sizeof val,"%s",a.value?"Dirt":"Paved");break;case WBF_BIOME:snprintf(val,sizeof val,"%s",wpu_biomeNames[wpu_biome]);break;default:snprintf(val,sizeof val,r.type==WBB_INT?"%.0f":"%.2f",a.value);break;}snprintf(line,80,"%s: %s",r.label,val);}
static bool wpu_biomeSet(int i,double v){WpuBiomeRow r=wpu_biomeRow(i);if(!r.ptr||r.type==WBB_SELECT||!isfinite(v)||v<r.lo-.00001||v>r.hi+.00001)return false;v=fmax(r.lo,fmin(r.hi,v));SLBiomePreset*p=&slbm_preset[wpu_biome];if(i==8)v=fmin(v,p->maxHeight);if(i==9)v=fmax(v,p->minHeight);if(fabs(wpu_biomeValue(i).value-v)<.000001)return true;if(r.type==WBB_FLOAT||r.type==WBB_WEATHER)*(float*)r.ptr=(float)v;else if(r.type==WBB_INT)*(int*)r.ptr=(int)round(v);else if(r.type==WBB_BOOL)*(bool*)r.ptr=v!=0;else return false;if(i>=8&&i<=10&&wpu_biome==slbm_current)slterrainInvalidate();if(i==2&&!slbm_auto)slbm_future=-1;switch(i){
 case 11:wpu_biomeDirty|=(wpu_biome==SLBM_CITY||wpu_biome==SLBM_CITY2)?16u:1u;break;
 case 15:case 16:wpu_biomeDirty|=16u;break;
 case 17:wpu_biomeDirty|=64u;break;
 case 18:wpu_biomeDirty|=32u;break;
 case 19:wpu_biomeDirty|=1u;break;
 case 24:case 26:wpu_biomeDirty|=2u;break;
 case 25:if(wpu_biome==SLBM_UNDERWATER)wpu_biomeDirty|=8u;break;
 case 27:wpu_biomeDirty|=4u;break;
 case 28:wpu_biomeDirty|=(wpu_biome==SLBM_CITY||wpu_biome==SLBM_CITY2)?16u:8u;break;
 case 29:wpu_biomeDirty|=(wpu_biome==SLBM_CITY||wpu_biome==SLBM_CITY2)?1u:8u;break;
 }return true;}
static void wpu_biomeSave(void){
 slbm_save();wpu_biomeDirty=0;
}
