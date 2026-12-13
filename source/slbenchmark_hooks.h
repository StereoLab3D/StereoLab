#pragma once
/* Included by the real application before the engines. Host fixtures use
 * the no-op fallback in engine headers and don't need Nintendo timing APIs. */
#include "slbenchmark_metrics.h"
static bool slbench_active=false;
static inline u64 slbench_begin(void){return slbench_active?svcGetSystemTick():0;}
static inline void slbench_end(SlBenchStage stage,u64 start){if(start)slbench_record(stage,svcGetSystemTick()-start);}
#define SLBENCH_CALL(stage,expr) do {u64 slb_start=slbench_begin();expr;slbench_end(SLB_##stage,slb_start);} while(0)

#define SLBENCH_RESULT(stage,dest,expr) SLBENCH_CALL(stage,(dest)=(expr))
