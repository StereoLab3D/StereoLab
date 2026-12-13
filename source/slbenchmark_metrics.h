#pragma once
/* CPU timings are elapsed system ticks, not GPU execution time. No I/O here. */
#include <stdint.h>
#include <string.h>
#define SLBENCH_STAGES(X) \
 X(sw_tick) X(fl_tick) X(slbm_tick) X(slbm_simulationTick) X(fw_tick) X(fw_advance) \
 X(ob_tick) X(lf_tick) X(dm_clock) X(dm_tick) X(dm_setMode) X(sw_render) X(swv_render) \
 X(fl_render) X(bl_tick) X(dm_update) X(dm_signalUpdate) X(resource_release) \
 X(top_left) X(top_right) X(bottom_draw) X(frame_begin) X(frame_end) \
 X(dm_decodeStep) X(dm_prepareGpuPhoto) X(dm_motionFieldEx) X(dm_renderMotionQuality) \
 X(dm_returnFrameEx) X(dm_uploadField) X(dm_applyTrail) X(dm_localDraw) \
 X(slterrain_update) X(slgpuFill) X(slgpuDraw) X(slstatic_refresh) X(slstatic_partition) \
 X(dm_discoverStep) X(dm_startEye) X(dm_storeShared)
#define SLBENCH_ENUM(n) SLB_##n,
typedef enum { SLBENCH_STAGES(SLBENCH_ENUM) SLB_COUNT } SlBenchStage;
#undef SLBENCH_ENUM
#define SLBENCH_NAME(n) #n,
static const char *const slbench_names[]={SLBENCH_STAGES(SLBENCH_NAME)};
#undef SLBENCH_NAME
typedef struct { uint64_t sum, peak; unsigned calls; } SlBenchMetric;
static SlBenchMetric slbench_metrics[SLB_COUNT];
static inline void slbench_record(SlBenchStage stage,uint64_t ticks){
    SlBenchMetric *m=&slbench_metrics[stage];m->sum+=ticks;if(ticks>m->peak)m->peak=ticks;++m->calls;
}
static inline void slbench_clearMetrics(void){memset(slbench_metrics,0,sizeof slbench_metrics);}
