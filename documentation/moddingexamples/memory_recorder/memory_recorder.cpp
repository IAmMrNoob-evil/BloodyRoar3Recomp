/* Memory recorder: for finding out why the game froze or crashed. It can stay on all the time.
 *
 * now.txt    what the game loads, which fights begin, and every request for memory that got nothing. It is written at
 *            once, so it is complete after a crash too. before.txt is the one of the last time the game ran.
 * freezes    when the game stands still for 10 seconds, one folder with a report and the PS2's whole memory: as it is,
 *            and some seconds before. 32 MB each. Only the last 3 freezes are kept.
 *
 * Build: drop this folder onto BuildMod.cmd. */
#include "br3.h"

#include <condition_variable>
#include <thread>

namespace fs = std::filesystem;

static constexpr uint32_t kMemory = 32u << 20, kHeap = 0x1F4E78; /* what the game gets its pieces of memory from */
static constexpr int kFrozen = 10, kEvery = 3, kKept = 3;        /* seconds, seconds, freezes and copies */

/* ---- the text ---- */

static fs::path folder;
static std::ofstream now;
static std::mutex lock;
static std::deque<std::string> last; /* also what is too much for the file */
static std::atomic<uint64_t> frame{0};

static void note(const std::string &text, bool important = true)
{
    const std::lock_guard<std::mutex> hold(lock);
    const std::string line = std::to_string(frame) + "  " + text;
    last.push_back(line);
    if (last.size() > 600)
        last.pop_front();
    static uintmax_t written = 0;
    if (important && (written += line.size()) < 20u << 20)
        now << line << std::endl;
}

/* ---- the memory ---- */

static uint32_t word(uint32_t at) { return detail::peek<uint32_t>(at & 0x1FFFFFFF); }

struct Room
{
    int free = 0, biggest = 0, pieces = 0;
    bool broken = false; /* the list of pieces does not come back to its beginning */
};
static Room room()
{
    Room out;
    uint32_t at = word(kHeap + 4) & 0x1FFFFFFF;
    for (; at != kHeap + 4; at = word(at) & 0x1FFFFFFF)
    {
        if (at < 0x100000 || at >= kMemory - 16 || (at & 3) || ++out.pieces > 100000)
        {
            out.broken = true;
            break;
        }
        const int size = static_cast<int>(word(at + 8));
        if (!word(at + 12))
            out.free += size, out.biggest = (std::max)(out.biggest, size);
    }
    return out;
}
static std::string roomText()
{
    const Room is = room();
    return std::to_string(is.free / 1024) + " kB free, biggest piece " + std::to_string(is.biggest / 1024) + " kB, " + std::to_string(is.pieces) + " pieces" + (is.broken ? ", THE LIST IS BROKEN" : "");
}
static std::string hex(uint32_t number)
{
    std::ostringstream text;
    text << "0x" << std::hex << number;
    return text.str();
}

/* (which memory, size): all are remembered for the report. The ones that got nothing are written down. */
static std::string request(br3_call *call, const char *how)
{
    return std::string("memory: ") + std::to_string(static_cast<int>(detail::api->call_arg(call, 1))) + " bytes " + how + ", asked from " + hex(static_cast<uint32_t>(detail::api->get_reg(call, BR3_REG_RA)));
}
static int asked(br3_call *call, void *how)
{
    if ((detail::api->call_arg(call, 0) & 0x1FFFFFFF) == kHeap)
        note(request(call, static_cast<const char *>(how)), false);
    return BR3_HOOK_CONTINUE;
}
static void answered(br3_call *call, void *how)
{
    if ((detail::api->call_arg(call, 0) & 0x1FFFFFFF) == kHeap && !static_cast<uint32_t>(detail::api->get_reg(call, BR3_REG_V0)))
        note("GOT NOTHING: " + request(call, static_cast<const char *>(how)) + ". " + roomText());
}

/* ---- a freeze ---- */

static void write(const fs::path &file, const std::vector<char> &memory)
{
    std::ofstream out(file, std::ios::binary);
    out.write(memory.data(), static_cast<std::streamsize>(memory.size()));
}

static void save(const std::vector<std::vector<char>> &copies, size_t newest)
{
    const fs::path all = folder / "freezes";
    std::error_code error;
    fs::create_directories(all, error);
    std::vector<fs::path> old; /* only folders that this mod has made */
    for (const auto &one : fs::directory_iterator(all, error))
        if (one.is_directory(error) && one.path().filename().string().rfind("freeze ", 0) == 0)
            old.push_back(one.path());
    std::sort(old.begin(), old.end());
    for (size_t i = 0; i + kKept - 1 < old.size(); ++i)
        fs::remove_all(old[i], error);

    std::time_t clock = std::time(nullptr);
    std::tm date{};
    localtime_s(&date, &clock);
    char name[40];
    std::strftime(name, sizeof name, "freeze %Y-%m-%d %H-%M-%S", &date);
    const fs::path to = all / name;
    fs::create_directories(to, error);

    std::ofstream report(to / "report.txt");
    report << "The game stood still for " << kFrozen << " seconds at frame " << frame << ".\n" << roomText() << "\n";
    report << "going on (0x1F5292): " << detail::peek<int16_t>(0x1F5292) << ", fighters: " << hex(word(0x1F54F8)) << " " << hex(word(0x1F54FC)) << "\n\nThe last things, the newest at the end:\n";
    {
        const std::lock_guard<std::mutex> hold(lock);
        for (const std::string &line : last)
            report << line << "\n";
    }
    report.close();
    const char *const start = reinterpret_cast<const char *>(detail::api->ram);
    write(to / "memory now.bin", std::vector<char>(start, start + kMemory));
    for (size_t i = 0; i < copies.size(); ++i)
        if (const auto &one = copies[(newest + copies.size() - i) % copies.size()]; !one.empty())
            write(to / ("memory before " + std::to_string(i + 1) + ".bin"), one);
    note("FROZEN, the memory is in " + std::string(name));
}

/* It has a thread of its own, because the game's cannot do anything when it is stuck. */
static std::jthread watcher;
static void watch(std::stop_token stop)
{
    std::vector<std::vector<char>> copies(kKept);
    size_t newest = 0;
    uint64_t before = 0;
    int still = 0, seconds = 0;
    bool saved = false;
    std::mutex sleep;
    std::condition_variable_any wake;
    while (!stop.stop_requested())
    {
        std::unique_lock<std::mutex> hold(sleep);
        wake.wait_for(hold, stop, std::chrono::seconds(1), [] { return false; });
        if (stop.stop_requested())
            return;
        const uint64_t is = frame;
        still = is == before && is ? still + 1 : 0;
        before = is;
        if (still == 0)
        {
            saved = false;
            if (++seconds % kEvery == 0)
            {
                newest = (newest + 1) % copies.size();
                const char *const start = reinterpret_cast<const char *>(detail::api->ram);
                copies[newest].assign(start, start + kMemory);
            }
        }
        else if (still >= kFrozen && !saved)
        {
            saved = true;
            save(copies, newest);
        }
    }
}

/* ---- */

void start()
{
    folder = fs::path(reinterpret_cast<const char8_t *>(global.modFolder.c_str()));
    std::error_code error;
    if (fs::exists(folder / "now.txt", error))
        fs::rename(folder / "now.txt", folder / "before.txt", error);
    now.open(folder / "now.txt");

    static char front[] = "from the front", back[] = "from the end";
    detail::api->hook_before(0x123544, asked, front);
    detail::api->hook_before(0x1236A4, asked, back);
    detail::api->hook_after(0x123544, answered, front);
    detail::api->hook_after(0x1236A4, answered, back);
    detail::api->hook_before(0x119BF0, [](br3_call *call, void *) -> int {
        std::string name;
        for (uint32_t at = static_cast<uint32_t>(detail::api->call_arg(call, 0)) & 0x1FFFFFFF; name.size() < 80 && detail::peek<char>(at); ++at)
            name += detail::peek<char>(at);
        note("loads " + name);
        return BR3_HOOK_CONTINUE;
    }, nullptr);
    events.everyFrame([] {
        ++frame;
        if (frame % 600 == 0)
            note(roomText());
    });
    events.matchStart([] { note("fight: stage " + std::to_string(match.stage) + ", " + match.players[0].name + " and " + match.players[1].name + ". " + roomText()); });
    events.roundStart([] { note("round " + std::to_string(match.round)); });
    events.matchLeft([] { note("the fight is left"); });
    events.closing([] {
        watcher = {};
        note("the game was closed");
    });
    watcher = std::jthread(watch);
}
