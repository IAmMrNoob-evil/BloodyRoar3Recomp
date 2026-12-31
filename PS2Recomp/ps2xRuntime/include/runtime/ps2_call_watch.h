#pragma once
// LOCAL: lets the modding framework notice when a hooked function returns that the scheduler had interrupted, and when
// the game has stopped. Costs one comparison per dispatch while no mod waits for anything.
#include <cstdint>

struct R5900Context;

namespace ps2_call_watch
{
    inline uint32_t waiting = 0;                       // game thread: how many interrupted calls are waited for
    inline void (*onDispatch)(R5900Context *) = nullptr; // called before each dispatch while waiting is not 0
    inline void (*onStopped)() = nullptr;              // called once the game thread has ended
    inline bool unwinding = false;                     // game thread: the running call is being interrupted
}
