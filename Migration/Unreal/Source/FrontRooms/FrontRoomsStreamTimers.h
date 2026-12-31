#pragma once

#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "ProfilingDebugging/CsvProfiler.h"

CSV_DECLARE_CATEGORY_EXTERN(FrStream);

/** Times one step of building, refreshing or removing rooms: a column in a CSV capture and a bar in Unreal Insights. */
#define FR_STREAM_TIMER(Name) \
    TRACE_CPUPROFILER_EVENT_SCOPE_STR("FrStream/" #Name); \
    CSV_SCOPED_TIMING_STAT(FrStream, Name)

/** The same for a long function whose steps share their locals: each Next closes the step before it. Names are literals. */
class FFrontRoomsStreamSteps
{
public:
    explicit FFrontRoomsStreamSteps(const char* Name) { Begin(Name); }
    ~FFrontRoomsStreamSteps() { End(); }
    FFrontRoomsStreamSteps(const FFrontRoomsStreamSteps&) = delete;
    FFrontRoomsStreamSteps& operator=(const FFrontRoomsStreamSteps&) = delete;

    void Next(const char* Name)
    {
        End();
        Begin(Name);
    }

    /** Closes the open step and returns its name, for work that goes on with it in a later frame. */
    const char* Stop()
    {
        const char* Open = Step;
        End();
        return Open;
    }

private:
    void Begin(const char* Name)
    {
        Step = Name;
#if CPUPROFILERTRACE_ENABLED
        bTraced = bool(CpuChannel);
        if (bTraced) FCpuProfilerTrace::OutputBeginDynamicEvent(Name);
#endif
#if CSV_PROFILER_STATS
        FCsvProfiler::BeginStat(Name, CSV_CATEGORY_INDEX(FrStream));
#endif
    }

    void End()
    {
        if (!Step) return;
#if CSV_PROFILER_STATS
        FCsvProfiler::EndStat(Step, CSV_CATEGORY_INDEX(FrStream));
#endif
#if CPUPROFILERTRACE_ENABLED
        if (bTraced) FCpuProfilerTrace::OutputEndEvent();
#endif
        Step = nullptr;
    }

    const char* Step = nullptr;
    bool bTraced = false;
};
