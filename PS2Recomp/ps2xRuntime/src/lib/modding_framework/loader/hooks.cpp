// Hooks: an entry in the list of the game's functions is pointed at hookedFunction, which runs the mods' code around the
// original. Game thread only, except for adding hooks, which happens before the game runs.
#include "internal.h"
#include "runtime/ee_scheduler.h"
#include "runtime/ps2_call_watch.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace br3_mods
{
    namespace
    {
        struct Before { br3_before_fn fn; void *user; Mod *mod; };
        struct After { br3_after_fn fn; void *user; Mod *mod; };
        struct Hook
        {
            PS2Runtime::RecompiledFunction original = nullptr;
            std::vector<BeforeCall> ownBefore;
            std::vector<AfterCall> ownAfter;
            std::vector<Before> before;
            std::vector<After> after;
        };
        std::unordered_map<uint32_t, Hook> g_hooks;

        // A call that the scheduler interrupted. It ends when its thread comes to returnAddress with the same stack.
        // atStart: it was interrupted at its first instruction, so it comes through hookedFunction once more.
        struct Waiting
        {
            br3_call call;
            uint32_t returnAddress, stack;
            bool atStart;
        };
        std::vector<Waiting> g_waiting;
        constexpr size_t kMostWaiting = 256; // a thread that was deleted never comes back
        uint64_t g_lost = 0;

        uint64_t reg(const R5900Context *context, int number)
        {
            uint64_t value = 0;
            if (number > 0 && number < 32)
                std::memcpy(&value, &context->r[number], sizeof(value));
            return value;
        }

        void setReg(R5900Context *context, int number, uint64_t value)
        {
            if (number > 0 && number < 32)
                std::memcpy(&context->r[number], &value, sizeof(value)); // the upper 64 bits stay
        }

        void where(char (&text)[48], uint32_t address)
        {
            std::snprintf(text, sizeof(text), "its hook on 0x%06X", address);
        }

        void runAfter(const Hook &hook, br3_call &call)
        {
            for (const AfterCall fn : hook.ownAfter)
                fn(call);
            char place[48];
            where(place, call.address);
            for (auto it = hook.after.rbegin(); it != hook.after.rend(); ++it)
            {
                const After after = *it;
                br3_call *const pointer = &call;
                runMod(*after.mod, Side::Game, place, [after, pointer] { after.fn(pointer, after.user); });
            }
        }

        void wait(const br3_call &call, uint32_t returnAddress, uint32_t stack, bool atStart)
        {
            if (g_waiting.size() >= kMostWaiting)
            {
                g_waiting.erase(g_waiting.begin());
                ++g_lost;
            }
            g_waiting.push_back({call, returnAddress, stack, atStart});
            ps2_call_watch::waiting = static_cast<uint32_t>(g_waiting.size());
        }

        void onDispatch(R5900Context *context)
        {
            const uint32_t stack = static_cast<uint32_t>(reg(context, BR3_REG_SP));
            for (size_t i = g_waiting.size(); i-- > 0;)
            {
                if (g_waiting[i].atStart || g_waiting[i].returnAddress != context->pc || g_waiting[i].stack != stack)
                    continue;
                br3_call call = g_waiting[i].call;
                g_waiting.erase(g_waiting.begin() + static_cast<std::ptrdiff_t>(i));
                ps2_call_watch::waiting = static_cast<uint32_t>(g_waiting.size());
                call.context = context;
                if (const auto found = g_hooks.find(call.address); found != g_hooks.end())
                    runAfter(found->second, call);
                return;
            }
        }

        void hookedFunction(uint8_t *rdram, R5900Context *context, PS2Runtime *runtime)
        {
            const uint32_t address = context->pc;
            const auto found = g_hooks.find(address);
            if (found == g_hooks.end())
                return; // cannot happen: only hooked addresses lead here
            Hook &hook = found->second;
            const uint32_t stack = static_cast<uint32_t>(reg(context, BR3_REG_SP));
            uint32_t returnAddress = static_cast<uint32_t>(reg(context, BR3_REG_RA));

            br3_call call{};
            bool again = false;
            for (size_t i = g_waiting.size(); i-- > 0;)
                if (g_waiting[i].atStart && g_waiting[i].call.address == address && g_waiting[i].stack == stack)
                {
                    call = g_waiting[i].call;
                    returnAddress = g_waiting[i].returnAddress;
                    g_waiting.erase(g_waiting.begin() + static_cast<std::ptrdiff_t>(i));
                    ps2_call_watch::waiting = static_cast<uint32_t>(g_waiting.size());
                    again = true;
                    break;
                }
            call.context = context;
            if (!again)
            {
                call.address = address;
                for (int i = 0; i < 8; ++i)
                    call.args[i] = reg(context, BR3_REG_A0 + i);
                char place[48];
                where(place, address);
                for (const Before before : hook.before)
                {
                    int answer = BR3_HOOK_CONTINUE;
                    int *const to = &answer;
                    br3_call *const pointer = &call;
                    runMod(*before.mod, Side::Game, place, [before, pointer, to] { *to = before.fn(pointer, before.user); });
                    if (answer == BR3_HOOK_SKIP)
                    {
                        context->pc = returnAddress;
                        return;
                    }
                }
                for (const BeforeCall fn : hook.ownBefore)
                    if (!fn(call))
                    {
                        context->pc = returnAddress;
                        return;
                    }
            }

            const bool wantsAfter = !hook.after.empty() || !hook.ownAfter.empty();
            ps2_call_watch::unwinding = false;
            try
            {
                hook.original(rdram, context, runtime);
            }
            catch (const EeDispatcherTransfer &)
            {
                // The game waits for something inside the function.
                if (wantsAfter || context->pc == address)
                    wait(call, returnAddress, stack, context->pc == address);
                throw;
            }
            if (runtime->isStopRequested())
                return;
            if (context->pc == returnAddress || (context->pc == address && !ps2_call_watch::unwinding))
            {
                context->pc = returnAddress; // PS2Recomp's own functions may leave it at their start
                if (wantsAfter)
                    runAfter(hook, call);
                return;
            }
            if (wantsAfter || context->pc == address)
                wait(call, returnAddress, stack, context->pc == address);
        }

        // ---- For the mods ----
        Hook *hookFor(uint32_t address)
        {
            if (current().side != Side::Init || !runtime().hasFunction(address))
                return nullptr;
            return &g_hooks[address];
        }

        int hookBefore(uint32_t address, br3_before_fn fn, void *user)
        {
            Hook *hook = fn ? hookFor(address) : nullptr;
            if (hook)
                hook->before.push_back({fn, user, current().mod});
            return hook != nullptr;
        }

        int hookAfter(uint32_t address, br3_after_fn fn, void *user)
        {
            Hook *hook = fn ? hookFor(address) : nullptr;
            if (hook)
                hook->after.push_back({fn, user, current().mod});
            return hook != nullptr;
        }

        uint64_t getReg(const br3_call *call, int number) { return call ? reg(call->context, number) : 0; }
        void setRegister(br3_call *call, int number, uint64_t value)
        {
            if (call)
                setReg(call->context, number, value);
        }
        float getFloat(const br3_call *call, int number)
        {
            return call && number >= 0 && number < 32 ? call->context->f[number] : 0.0f;
        }
        void setFloat(br3_call *call, int number, float value)
        {
            if (call && number >= 0 && number < 32)
                call->context->f[number] = value;
        }
        uint64_t callArg(const br3_call *call, int index) { return call && index >= 0 && index < 8 ? call->args[index] : 0; }
        uint32_t callAddress(const br3_call *call) { return call ? call->address : 0; }

        GuestInvocation invocationOf(uint32_t address)
        {
            GuestInvocation invocation{};
            invocation.kind = GuestInvocationKind::HleCall;
            invocation.context.pc = address;
            invocation.context.vu0_vf[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f); // always this on the console, and matrices need it
            // Stack 0 asks for the scheduler's own, return address 0 marks the end.
            const GuestThread *const main = runtime().eeScheduler().thread(EeScheduler::kMainThreadId);
            setReg(&invocation.context, 28, main ? reg(&main->context, 28) : 0x213EF0u);
            return invocation;
        }

        int callGame(uint32_t address, const uint64_t *args, int count, br3_done_fn done, void *user)
        {
            Mod *const mod = current().mod;
            if (current().side != Side::Game || !mod || !runtime().hasFunction(address) || count < 0 || count > 8 || (count && !args))
                return 0;
            GuestInvocation invocation = invocationOf(address);
            for (int i = 0; i < count; ++i)
                setReg(&invocation.context, BR3_REG_A0 + i, args[i]);
            invocation.onComplete = [mod, done, user](const R5900Context &finished, R5900Context &)
            {
                const uint64_t answer = reg(&finished, BR3_REG_V0);
                if (done)
                    runMod(*mod, Side::Game, "its call_game answer", [done, answer, user] { done(answer, user); });
            };
            runtime().eeScheduler().queueInvocation(std::move(invocation));
            return 1;
        }
    }

    bool addHook(uint32_t address, BeforeCall before, AfterCall after)
    {
        if (!runtime().hasFunction(address))
            return false;
        Hook &hook = g_hooks[address];
        if (before)
            hook.ownBefore.push_back(before);
        if (after)
            hook.ownAfter.push_back(after);
        return true;
    }

    void installHooks()
    {
        ps2_call_watch::onDispatch = &onDispatch;
        for (auto &[address, hook] : g_hooks)
        {
            hook.original = runtime().lookupFunction(address);
            runtime().replaceFunction(address, &hookedFunction);
        }
    }

    void removeHooks()
    {
        for (auto &[address, hook] : g_hooks)
            if (hook.original)
                runtime().replaceFunction(address, hook.original);
        if (g_lost)
            addLog("[mods] " + std::to_string(g_lost) + " hooked calls never returned");
        g_hooks.clear();
        g_waiting.clear();
        ps2_call_watch::waiting = 0;
    }

    size_t hookCount() { return g_hooks.size(); }
    uint32_t argument(const br3_call &call, int index) { return static_cast<uint32_t>(call.args[index]); }
    uint32_t result(const br3_call &call) { return static_cast<uint32_t>(reg(call.context, BR3_REG_V0)); }
    void setResult(br3_call &call, uint32_t value)
    {
        setReg(call.context, BR3_REG_V0, static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(value))));
    }

    void setArgument(br3_call &call, int index, uint32_t value)
    {
        call.args[index] = static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(value)));
        setReg(call.context, BR3_REG_A0 + index, call.args[index]);
    }

    bool callGuest(uint32_t address, std::initializer_list<uint32_t> values, float number, std::function<void(uint32_t)> done)
    {
        if (!runtime().hasFunction(address))
            return false;
        GuestInvocation invocation = invocationOf(address);
        int at = BR3_REG_A0;
        for (const uint32_t value : values)
            setReg(&invocation.context, at++, static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(value))));
        invocation.context.f[12] = number;
        if (done)
            invocation.onComplete = [done = std::move(done)](const R5900Context &finished, R5900Context &)
            { done(static_cast<uint32_t>(reg(&finished, BR3_REG_V0))); };
        runtime().eeScheduler().queueInvocation(std::move(invocation));
        return true;
    }

    void fillHooks(br3_mod_api &api)
    {
        api.hook_before = &hookBefore;
        api.hook_after = &hookAfter;
        api.get_reg = &getReg;
        api.set_reg = &setRegister;
        api.get_float = &getFloat;
        api.set_float = &setFloat;
        api.call_arg = &callArg;
        api.call_address = &callAddress;
        api.call_game = &callGame;
    }
}
