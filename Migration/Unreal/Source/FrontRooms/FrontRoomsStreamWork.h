#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsStreamTimers.h"
#include "HAL/PlatformTime.h"

#include <coroutine>
#include <exception>
#include <utility>

/** Holds room work at one place until its next turn. The timer of the step it is in stands still meanwhile. */
struct FFrontRoomsStreamPause
{
    FFrontRoomsStreamSteps& Steps;
    bool bHolds;
    const char* Open = nullptr;

    bool await_ready() const noexcept { return !bHolds; }
    void await_suspend(std::coroutine_handle<>) { Open = Steps.Stop(); }
    void await_resume() { if (Open) Steps.Next(Open); }
};

/** How long this frame may work on rooms. Without a limit all of the work is done in one call. */
struct FFrontRoomsStreamClock
{
    double Deadline = MAX_dbl;

    bool IsOver() const { return Deadline != MAX_dbl && FPlatformTime::Seconds() >= Deadline; }

    /** co_await between two steps: goes on at once while there is time left. */
    FFrontRoomsStreamPause Pause(FFrontRoomsStreamSteps& Steps) const { return {Steps, IsOver()}; }

    /** co_await where the work always waits for its next turn. */
    static FFrontRoomsStreamPause Stop(FFrontRoomsStreamSteps& Steps) { return {Steps, true}; }
};

/**
 * Room work that can be spread over several frames: a function with this result keeps its locals between two turns.
 * Whoever holds the result decides when it goes on. Dropping the result drops the rest of the work.
 */
class FFrontRoomsStreamWork final
{
public:
    struct promise_type
    {
        FFrontRoomsStreamWork get_return_object()
        {
            return FFrontRoomsStreamWork(std::coroutine_handle<promise_type>::from_promise(*this));
        }
        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { std::terminate(); }
    };

    FFrontRoomsStreamWork() = default;
    FFrontRoomsStreamWork(FFrontRoomsStreamWork&& Other) noexcept : Handle(std::exchange(Other.Handle, nullptr)) {}
    FFrontRoomsStreamWork& operator=(FFrontRoomsStreamWork&& Other) noexcept
    {
        std::swap(Handle, Other.Handle);
        return *this;
    }
    ~FFrontRoomsStreamWork() { if (Handle) Handle.destroy(); }

    bool IsDone() const { return !Handle || Handle.done(); }

    /** Goes on until the next pause. True when nothing is left to do. */
    bool Advance()
    {
        if (!IsDone()) Handle.resume();
        return IsDone();
    }

private:
    explicit FFrontRoomsStreamWork(std::coroutine_handle<promise_type> InHandle) : Handle(InHandle) {}

    std::coroutine_handle<promise_type> Handle;
};
