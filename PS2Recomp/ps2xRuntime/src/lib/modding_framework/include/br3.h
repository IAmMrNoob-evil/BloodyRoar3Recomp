/* The easy way to write a Bloody Roar 3 mod, in C++:
 *
 *     #include "br3.h"
 *
 *     void start()
 *     {
 *         events.everyFrame([] {
 *             if (match.players[0].health < 20)
 *                 match.players[0].health = 100;
 *         });
 *     }
 *
 * This one file is all of it: a layer over br3_mod_api.h (the functions underneath, for mods in C). It needs a game that has version 8 of
 * those. documentation/moddingapi/cpp.md explains everything in here with examples. */
#ifndef BR3_H
#define BR3_H

#ifndef __cplusplus
#error "br3.h is for C++. Give your file a name that ends in .cpp, or use br3_mod_api.h."
#endif
#ifndef _MSC_VER
#error "br3.h needs Microsoft's C++ compiler (or clang-cl), which BuildMod.cmd uses."
#endif

#include "br3_mod_api.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* The one function you have to write. It runs once, before the game starts. */
void start();

namespace br3
{
    /* ---------------------------------------------------------------- names for the game's numbers */

    enum class Fighter
    {
        None = 0,
        Alice = BR3_FIGHTER_ALICE,
        Bakuryu = BR3_FIGHTER_BAKURYU,
        Busuzima = BR3_FIGHTER_BUSUZIMA,
        Gado = BR3_FIGHTER_GADO,
        Jenny = BR3_FIGHTER_JENNY,
        Long = BR3_FIGHTER_LONG,
        Shina = BR3_FIGHTER_SHINA,
        Shenlong = BR3_FIGHTER_SHENLONG,
        Xion = BR3_FIGHTER_XION,
        Stun = BR3_FIGHTER_STUN,
        Uriko = BR3_FIGHTER_URIKO,
        Yugo = BR3_FIGHTER_YUGO,
        Kohryu = BR3_FIGHTER_KOHRYU,
        Uranus = BR3_FIGHTER_URANUS,
    };

    enum class Screen
    {
        Unknown = 0,
        Start = BR3_SCREEN_START, /* memory card, company movies, legal text */
        Opening = BR3_SCREEN_OPENING,
        Title = BR3_SCREEN_TITLE,
        Demo = BR3_SCREEN_DEMO,
        Makers = BR3_SCREEN_MAKERS,
        Game = BR3_SCREEN_GAME, /* select screens, fights, ending */
        Watch = BR3_SCREEN_WATCH,
        Viewers = BR3_SCREEN_VIEWERS,
    };

    enum class Mode
    {
        None = BR3_KIND_NONE,
        Title = BR3_KIND_TITLE, /* title and demo */
        Arcade = BR3_KIND_ARCADE,
        Versus = BR3_KIND_VERSUS,
        Practice = BR3_KIND_PRACTICE,
        Survival = BR3_KIND_SURVIVAL,
        ComBattle = BR3_KIND_CPU_BATTLE,
    };

    enum class ExtraMode
    {
        None,
        SuddenDeath,
        NoGuard,
        HighestDifficulty,
        KnockDown,
        HighSpeed,
        LowSpeed,
        HyperBeast,
        SumoWrestling,
    };

    enum class MatchState
    {
        None,
        Waiting, /* there are fighters, but the round is not running */
        Fighting,
        RoundOver,
        MatchOver,
    };

    enum class Form
    {
        Human = BR3_FORM_HUMAN,
        Beast1 = 1, /* the first beast form, only a mod or the game itself uses it */
        Beast = BR3_FORM_BEAST,
        SuperBeast = BR3_FORM_SUPER_BEAST,
    };

    /* What a fighter does (player.getState). The first one that is true counts, so the order matters. */
    enum class PlayerState
    {
        None,
        Thrown, /* is being thrown */
        Throwing,
        Lying, /* face up or face down */
        GettingUp,
        SafeLanding,  /* lands on its feet after a hit */
        Flying,       /* flies after a hit */
        Hurt,         /* is hit */
        ChangingForm, /* into the beast or back */
        Guarding,
        Attacking,
        SideStepping,
        Dashing,
        WalkingForward,
        WalkingBack,
        Falling, /* comes down from a jump */
        Jumping,
        InAir,
        Crouching,
        Standing,
    };

    enum class Button
    {
        L2 = BR3_PAD_L2,
        R2 = BR3_PAD_R2,
        L1 = BR3_PAD_L1,
        R1 = BR3_PAD_R1,
        Triangle = BR3_PAD_TRIANGLE,
        Circle = BR3_PAD_CIRCLE,
        Cross = BR3_PAD_CROSS,
        Square = BR3_PAD_SQUARE,
        Select = BR3_PAD_SELECT,
        L3 = BR3_PAD_L3,
        R3 = BR3_PAD_R3,
        Start = BR3_PAD_START,
        Up = BR3_PAD_UP,
        Right = BR3_PAD_RIGHT,
        Down = BR3_PAD_DOWN,
        Left = BR3_PAD_LEFT,
    };

    enum class SoundKind
    {
        Effect = BR3_SOUND_EFFECT,
        EffectStop = BR3_SOUND_EFFECT_STOP, /* number -1 is all */
        Music = BR3_SOUND_MUSIC,
        MusicStop = BR3_SOUND_MUSIC_STOP,
        MusicPause = BR3_SOUND_MUSIC_HOLD,
        MusicResume = BR3_SOUND_MUSIC_GO_ON,
        MusicFade = BR3_SOUND_MUSIC_FADE,
    };

    inline const char *nameOf(Fighter fighter)
    {
        switch (fighter)
        {
        case Fighter::Alice: return "Alice";
        case Fighter::Bakuryu: return "Bakuryu";
        case Fighter::Busuzima: return "Busuzima";
        case Fighter::Gado: return "Gado";
        case Fighter::Jenny: return "Jenny";
        case Fighter::Long: return "Long";
        case Fighter::Shina: return "Shina";
        case Fighter::Shenlong: return "Shenlong";
        case Fighter::Xion: return "Xion";
        case Fighter::Stun: return "Stun";
        case Fighter::Uriko: return "Uriko";
        case Fighter::Yugo: return "Yugo";
        case Fighter::Kohryu: return "Kohryu";
        case Fighter::Uranus: return "Uranus";
        default: return "";
        }
    }

    inline const char *nameOf(Screen screen)
    {
        switch (screen)
        {
        case Screen::Start: return "start";
        case Screen::Opening: return "opening";
        case Screen::Title: return "title";
        case Screen::Demo: return "demo";
        case Screen::Makers: return "makers";
        case Screen::Game: return "game";
        case Screen::Watch: return "watch";
        case Screen::Viewers: return "viewers";
        default: return "unknown";
        }
    }

    inline const char *nameOf(Mode mode)
    {
        switch (mode)
        {
        case Mode::Title: return "title";
        case Mode::Arcade: return "arcade";
        case Mode::Versus: return "versus";
        case Mode::Practice: return "practice";
        case Mode::Survival: return "survival";
        case Mode::ComBattle: return "COM battle";
        default: return "none";
        }
    }

    inline std::ostream &operator<<(std::ostream &out, Fighter one) { return out << nameOf(one); }
    inline std::ostream &operator<<(std::ostream &out, Screen one) { return out << nameOf(one); }
    inline std::ostream &operator<<(std::ostream &out, Mode one) { return out << nameOf(one); }

    /* Red, green, blue and opacity, 0 to 255 each. */
    struct Color
    {
        int red = 255, green = 255, blue = 255, opacity = 255;

        static constexpr Color rgb(int red, int green, int blue) { return {red, green, blue, 255}; }
        static constexpr Color rgba(int red, int green, int blue, int opacity) { return {red, green, blue, opacity}; }
        uint32_t packed() const
        {
            const auto part = [](int value) { return static_cast<uint32_t>(std::clamp(value, 0, 255)); };
            return BR3_RGBA(part(red), part(green), part(blue), part(opacity));
        }
    };

    struct Colors
    {
        Color white{255, 255, 255}, black{0, 0, 0}, grey{128, 128, 128}, red{255, 60, 60}, green{80, 220, 80}, blue{80, 140, 255},
            yellow{255, 220, 60}, orange{255, 150, 40}, shade{0, 0, 0, 160};
    };
    inline constexpr Colors colors;

    /* A place in the stage, in meters; y goes up. */
    struct Position
    {
        float x = 0, y = 0, z = 0;
    };
    inline std::ostream &operator<<(std::ostream &out, const Position &one) { return out << one.x << ", " << one.y << ", " << one.z; }

    /* ---------------------------------------------------------------- behind the scenes */

    namespace detail
    {
        using Function = std::function<void()>;

        inline const br3_mod_api *api = nullptr;
        inline bool starting = false;             /* start() is running */
        inline thread_local bool drawing = false; /* in a function that runs on the window's thread */
        inline std::mutex waitingLock;
        inline std::vector<Function> waiting; /* what drawing functions want from the game's thread */
        inline std::atomic<uint64_t> frames{0};

        inline std::vector<Function> everyFrame, matchStart, matchEnd, matchLeft, roundIntro, roundStart, roundEnd, screenChange, paused, resumed,
            draw, settings, closing, drawInPicture;

        /* For what only works on the game's thread: from a drawing function, at its next frame. */
        inline void change(Function what)
        {
            if (!drawing)
                return what();
            const std::lock_guard<std::mutex> hold(waitingLock);
            waiting.push_back(std::move(what));
        }

        /* Says what went wrong, then lets the game stop the mod. */
        template <class Run>
        void careful(const char *what, Run run)
        {
            try
            {
                run();
            }
            catch (const std::exception &problem)
            {
                api->log((std::string("error in ") + what + ": " + problem.what()).c_str());
                throw;
            }
        }

        inline void run(const std::vector<Function> &all, const char *what)
        {
            careful(what, [&] {
                for (const Function &one : all)
                    one();
            });
        }

        template <class One, class... Given>
        void runAll(const std::vector<One> &all, const char *what, Given &&...given)
        {
            careful(what, [&] {
                for (const One &one : all)
                    one(given...);
            });
        }

        inline bool worked(int answer, const std::string &what)
        {
            if (!answer)
                api->log((what + " did not work").c_str());
            return answer != 0;
        }

        /* Things that need the running game do nothing in start(). That is easy to miss, so it is written down. */
        inline bool ready(const char *what)
        {
            if (starting)
                api->log((std::string(what) + " does nothing in start(). Put it into an event").c_str());
            return !starting;
        }

        template <class One>
        void add(std::vector<One> &to, One one, const char *what)
        {
            if (starting)
                to.push_back(std::move(one));
            else
                api->log((std::string("events.") + what + " only works in start()").c_str());
        }

        inline br3_screen readScreen()
        {
            br3_screen now{};
            api->get_screen(&now, sizeof now);
            return now;
        }
        inline br3_match readMatch()
        {
            br3_match now{};
            now.winner = now.match_winner = -1;
            if (!api->get_match(&now, sizeof now))
                now.state = BR3_MATCH_NONE;
            return now;
        }
        inline br3_fighter readFighter(int index)
        {
            br3_fighter now{};
            api->get_fighter(index, &now, sizeof now);
            return now;
        }

        /* The game counts in centimeters, and up is below 0 there. */
        template <class Value>
        Value peek(uint32_t address)
        {
            Value value{};
            if (address)
                api->read(address, &value, sizeof value);
            return value;
        }
        template <class Value>
        void poke(uint32_t address, Value value)
        {
            if (address)
                api->write(address, &value, sizeof value);
        }
        /* Runs a function of the game at its next safe moment. */
        inline void call(uint32_t address, std::vector<uint64_t> numbers)
        {
            change([address, numbers = std::move(numbers)] { api->call_game(address, numbers.data(), static_cast<int>(numbers.size()), nullptr, nullptr); });
        }
        inline uint64_t whole(int value) { return static_cast<uint64_t>(static_cast<int64_t>(value)); }

        inline std::ofstream logFile{}, buttonFile{};
        inline std::mutex logLock;
        inline std::atomic<uint64_t> chance{0x4252334368616E63ull ^ static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count())};

        /* What mods want of each player and what needs a hook of br3.h itself. */
        inline std::atomic<float> motionSpeed[2]{1.0f, 1.0f};
        inline std::atomic<bool> motionStands[2], wantsBeast[2];
        inline std::atomic<int> wantsAction[2]{-1, -1};
        inline std::map<int, float> boneSizes[2]; /* game thread */
        inline int opacity[2]{255, 255};
        /* The place of a bone in the lists of a model, or -1. */
        inline int boneOf(uint32_t model, int bone)
        {
            const uint32_t data = model ? peek<uint32_t>(peek<uint32_t>(model + 0x10) + 0x1C) : 0;
            return data && bone >= 0 && bone < peek<int>(data + 0x2C) ? peek<int16_t>(peek<uint32_t>(data + 0x28) + 2 * static_cast<uint32_t>(bone)) : -1;
        }
        inline void sizeBone(uint32_t model, int bone, float size)
        {
            if (const int at = boneOf(model, bone); at >= 0)
                for (uint32_t i = 0; i < 3; ++i)
                    poke<float>(peek<uint32_t>(model + 0x14) + 0xB0 * static_cast<uint32_t>(at) + 0x60 + 4 * i, size);
        }
        struct Playing /* game thread */
        {
            int number = 0, before = 0;
            float blend = 0;
            uint32_t motion = 0; /* 0: it has not begun */
            bool asked = false, loop = false, repeated = false;
        };
        inline Playing playing[2];
        struct Flying /* game thread */
        {
            int left = 0;
            float up = 0, forward = 0;
        };
        inline Flying flying[2];

        inline Position fromGame(float x, float y, float z) { return {x / 100, 0 - y / 100, z / 100}; }
    }

    /* print("health: ", match.players[0].health): writes to the log in F2 > Mods and to mods/mods.log. */
    template <class... Parts>
    void print(const Parts &...parts)
    {
        std::ostringstream line;
        line << std::boolalpha;
        ((line << parts), ...);
        detail::api->log(line.str().c_str());
        const std::lock_guard<std::mutex> hold(detail::logLock);
        if (detail::logFile)
            detail::logFile << line.str() << std::endl;
    }

    /* ---------------------------------------------------------------- a fighter in a fight */

    namespace detail
    {
        inline constexpr uint32_t kOurs = 0x42523343; /* a third value that the game does not have, to know our own call */
        inline uint32_t bodyPlayer(int index) /* what plays the motions of his body */
        {
            const uint32_t fighter = readFighter(index).address;
            return fighter ? peek<uint32_t>(fighter + 0x40) : 0;
        }
        /* After a motion of ours: what he did before. */
        inline void goBack(int index)
        {
            const Playing now = std::exchange(playing[index], Playing{});
            const uint32_t at = bodyPlayer(index);
            if (!at || !now.motion || peek<uint32_t>(at + 0x20) != now.motion)
                return;
            if (!now.repeated) /* it is over then, and the script of what he does goes on by itself */
                return poke<float>(at + 0x10, peek<float>(now.motion + 0x0C));
            playing[index].blend = 0.1f;
            call(0x177510, {at, whole(now.before), kOurs});
        }
    }

    class Animation
    {
    public:
        explicit Animation(int index) : m_index(index) {}
        __declspec(property(get = getNumber)) int number; /* the game's number for what he does, documentation/game/fighters.md */
        int getNumber() const { return detail::readFighter(m_index).animation; }
        /* A motion of your own, out of a .mot file in the mod's folder. blend: seconds from the pose before, 0 as the motion says.
         * It ends when the fighter does something else. */
        bool play(const std::string &file, int number, bool loop = false, float blend = 0.15f) const
        {
            return detail::ready("animation.play") && detail::api->play_motion(m_index, file.c_str(), number, blend, loop) != 0;
        }
        /* One of the game's own motions, out of the fighter's file or the one of all fighters. motion shows the numbers. */
        void play(int number, bool loop = false, float blend = 0.15f) const
        {
            if (!detail::ready("animation.play"))
                return;
            detail::change([index = m_index, number, loop, blend] {
                const uint32_t at = body(index);
                if (!at)
                    return;
                detail::Playing &now = detail::playing[index];
                if (!now.asked && (!now.motion || detail::peek<uint32_t>(at + 0x20) != now.motion))
                    now.before = detail::peek<int>(at + 0x24), now.repeated = (detail::peek<uint32_t>(at) & 8) != 0;
                now.number = number, now.loop = loop, now.blend = blend, now.motion = 0, now.asked = true;
                detail::call(0x177510, {at, detail::whole(number), detail::kOurs});
            });
        }
        /* Only what play has started. */
        bool stop() const
        {
            if (!detail::ready("animation.stop"))
                return false;
            detail::change([index = m_index] { detail::goBack(index); });
            return detail::api->stop_motion(m_index) != 0;
        }
        __declspec(property(get = getMotion)) int motion;                 /* number of the motion, as in the .mot files */
        __declspec(property(get = getTime, put = setTime)) float time;    /* how far it is, in seconds */
        __declspec(property(get = getLength)) float length;               /* in seconds */
        /* The moves wait for their motion, so these change how fast he really is. Until the match is left. */
        __declspec(property(get = getSpeed, put = setSpeed)) float speed;     /* 1 is normal */
        __declspec(property(get = getPaused, put = setPaused)) bool paused;
        __declspec(property(get = getMirrored)) bool mirrored;
        __declspec(property(get = getLoops)) bool loops;                  /* it begins again at its end */
        int getMotion() const { return detail::peek<int>(at(0x24)); }
        float getTime() const { return detail::peek<float>(at(0x10)); }
        void setTime(float value) const { detail::poke<float>(at(0x10), std::clamp(value, 0.0f, (std::max)(getLength(), 0.0f))); }
        float getLength() const
        {
            const uint32_t now = detail::peek<uint32_t>(at(0x20));
            return now ? detail::peek<float>(now + 0x0C) : 0;
        }
        float getSpeed() const { return detail::motionSpeed[m_index]; }
        void setSpeed(float value) const { detail::motionSpeed[m_index] = std::clamp(value, 0.0f, 10.0f); }
        bool getPaused() const { return detail::motionStands[m_index]; }
        void setPaused(bool on) const { detail::motionStands[m_index] = on; }
        bool getMirrored() const { return (detail::peek<uint32_t>(at(0)) & 4) != 0; }
        bool getLoops() const { return (detail::peek<uint32_t>(at(0)) & 8) != 0; }

    private:
        static uint32_t body(int index) { return detail::bodyPlayer(index); }
        uint32_t at(uint32_t place) const
        {
            const uint32_t now = body(m_index);
            return now ? now + place : 0;
        }
        int m_index;
    };

    /* A model that you have put on a fighter or into the stage. Keep it to change it later. Everything can be written in a row:
     * attachModel("hat.obj", 6).move(0, 0.1f, 0).size(1.2f). */
    class Attached
    {
    public:
        Attached() = default;
        explicit Attached(int number, Position at = {}) : m_number(number)
        {
            m_place.x = at.x, m_place.y = at.y, m_place.z = at.z;
            send();
        }
        explicit operator bool() const { return m_number != 0; } /* false: it did not work, the log says why */
        /* Meters. On a fighter from the bone to his right, up and forward, as if he stood straight. In the stage a place like stage positions. */
        Attached &move(float right, float up, float forward) { return m_place.x = right, m_place.y = up, m_place.z = forward, send(); }
        /* Degrees: nods forward, turns around, leans to the side. */
        Attached &turn(float x, float y, float z) { return m_place.turn_x = x, m_place.turn_y = y, m_place.turn_z = z, send(); }
        Attached &size(float times) { return m_place.size = times, send(); }
        Attached &color(Color one) { return m_place.color = one.packed(), send(); } /* white leaves it as it is; opacity counts too */
        Attached &hide() { return m_place.hidden = 1, send(); }
        Attached &show() { return m_place.hidden = 0, send(); }
        Attached &onBeast(bool on) { return m_place.not_beast = !on, send(); } /* false: not while the fighter is a beast */
        void remove()
        {
            detail::change([number = m_number] { detail::api->model_remove(number); });
            m_number = 0;
        }

    private:
        Attached &send()
        {
            if (m_number)
                detail::change([number = m_number, place = m_place] { detail::api->model_set(number, &place, sizeof(place)); });
            return *this;
        }
        int m_number = 0;
        br3_model_place m_place{0, 0, 0, 0, 0, 0, 1, 0, 0, 0xFFFFFFFFu};
    };

    /* How big the parts of his body are and what hangs on them, until the match is left. */
    class Looks
    {
    public:
        explicit Looks(int index) : m_index(index) {}
        Looks(const Looks &) = delete;
        Looks &operator=(const Looks &) = delete;

        /* 1 is normal. What hangs on the bone grows too. The numbers are in documentation/game/model-files.md, 6 is the head. */
        void boneSize(int bone, float size) const
        {
            if (!detail::ready("looks.boneSize"))
                return;
            detail::change([index = m_index, bone, size = std::clamp(size, 0.01f, 20.0f)] {
                if (size != 1)
                    detail::boneSizes[index][bone] = size;
                else if (detail::boneSizes[index].erase(bone))
                    if (const uint32_t fighter = detail::readFighter(index).address)
                        detail::sizeBone(detail::peek<uint32_t>(fighter + 0x110), bone, 1);
            });
        }
        void bigHead(bool on = true) const { boneSize(6, on ? 2.0f : 1.0f); }
        void bigHands(bool on = true) const { boneSize(10, on ? 2.0f : 1.0f), boneSize(14, on ? 2.0f : 1.0f); }
        void normal() const
        {
            for (int bone = 0; bone < 256; ++bone)
                boneSize(bone, 1);
        }
        /* 255 is solid, 0 is not there. Until you set it to 255 again or the match is left. His shadow stays. */
        void opacity(int value) const
        {
            if (!detail::ready("looks.opacity"))
                return;
            detail::change([index = m_index, value = std::clamp(value, 0, 255)] {
                detail::opacity[index] = value;
                const uint32_t fighter = detail::readFighter(index).address, model = fighter ? detail::peek<uint32_t>(fighter + 0x110) & 0x1FFFFFFF : 0;
                if (!model || !value)
                    return;
                const uint32_t parts = detail::peek<uint32_t>(model + 0x10), bones = detail::peek<uint32_t>(model + 0x1C);
                detail::call(0x1056B0, {parts, bones, static_cast<uint32_t>(value * 128 / 255)});
                if (value == 255) // turning it off leaves the strength as it was, so the full one goes in first
                    detail::call(0x1055A8, {parts, bones});
            });
        }
        /* Hangs a model on a bone: a hat, a weapon. file is an .obj in the mod's folder, with its .mtl and .png next to it. 1 unit is a
         * meter and up is Y, as Blender writes it. Best in events.matchStart. Not in drawing functions. */
        Attached attachModel(const std::string &file, int bone) const
        {
            return detail::ready("looks.attachModel") ? Attached(detail::api->model_add(m_index, bone, file.c_str())) : Attached();
        }

    private:
        int m_index;
    };

    /* ---------------------------------------------------------------- attacks */

    enum class AttackHeight { High, Middle, Low }; /* high misses who crouches, middle who ducks, low who jumps */
    enum class HitReaction { Normal, Down, Stagger, KnockAway, Launch };

    struct HitBox
    {
        int bone = 10;       /* 10 and 14 are the hands, 17 and 20 the feet, 6 the head */
        float size = 0.15f;  /* meters */
        Position offset{};   /* turns with the bone */
    };
    /* One hit of an attack of yours. */
    struct AttackHit
    {
        int windup = 10;   /* frames before it can hit; from the second hit on, counted from the end of the one before */
        int active = 3;    /* frames in which it can hit */
        int damage = 10;
        int strength = 10; /* how far it pushes and how long he is stunned */
        AttackHeight height = AttackHeight::Middle;
        HitReaction reaction = HitReaction::Normal;
        bool breaksGuard = false;
        std::vector<HitBox> boxes; /* every hit needs at least one */
        AttackHit &addHitBox(int bone, float size = 0.15f, Position offset = {})
        {
            boxes.push_back({bone, size, offset});
            return *this;
        }
    };
    /* Your own attack: player.startAttack(attack). Without hits it is only a motion, like a taunt. */
    struct Attack
    {
        int animation = 0;  /* number of a motion of the fighter; animation.motion shows them */
        int recovery = 20;  /* frames after the last hit until he can move again */
        std::vector<AttackHit> hits;
        AttackHit &addHit() { return hits.emplace_back(); }
        int frames() const
        {
            int all = recovery;
            for (const AttackHit &hit : hits)
                all += hit.windup + hit.active;
            return all;
        }
    };
    /* The hit that an attack is in or about to do. */
    struct HitNow
    {
        int number = -1;             /* 0 is the first one of the attack, -1 there is none */
        int untilHit = 0, hitting = 0; /* frames until it can hit, and in which it can */
        int damage = 0, strength = 0;
        AttackHeight height = AttackHeight::Middle;
        HitReaction reaction = HitReaction::Normal;
        bool breaksGuard = false;
        std::vector<HitBox> boxes;
    };
    /* What you change of an attack that the game has. Below 0, and what you do not set, stays as it is. */
    struct HitChange
    {
        int windup = -1, active = -1, damage = -1, strength = -1;
        float boxSize = 1; /* times this */
        std::optional<AttackHeight> height;
        std::optional<HitReaction> reaction;
        std::optional<bool> breaksGuard;
    };
    struct AttackChange
    {
        std::map<int, HitChange> hits; /* hits[0] is the first one */
        bool removed = false;
        void remove() { removed = true; } /* no button leads to it any more; startAttack still does */
        void restore() { hits.clear(), removed = false; }
    };

    namespace detail
    {
        struct OwnAttack /* game thread */
        {
            Attack attack;
            bool asked = false, on = false;
            int frame = 0;
            size_t next = 0; /* the hit that comes next */
        };
        inline OwnAttack own[2];
        inline std::map<std::pair<int, int>, AttackChange> attackChanges; /* by fighter and attack */
        inline int hitNow[2]{-1, -1}; /* which hit of a changed attack */
        inline std::atomic<bool> noGuard[2]{};

        inline uint32_t marksOf(uint32_t marks, std::optional<AttackHeight> height, std::optional<HitReaction> reaction, std::optional<bool> breaks)
        {
            if (height)
                marks = (marks & ~0x1C0u) | (*height == AttackHeight::High ? 0x100u : *height == AttackHeight::Middle ? 0x80u : 0x40u);
            if (reaction)
                marks = (marks & ~0x780000u) | (*reaction == HitReaction::Normal ? 0u : 0x40000u << static_cast<uint32_t>(*reaction));
            if (breaks)
                marks = *breaks ? marks | 0x20000u : marks & ~0x20000u;
            return marks;
        }
    }

    class Player
    {
    public:
        explicit Player(int index) : animation(index), looks(index), m_index(index) {}
        Player(const Player &) = delete;
        Player &operator=(const Player &) = delete;
        explicit operator bool() const { return now().address != 0; } /* false: not there */

        const Animation animation;
        const Looks looks;

        /* Who it is; only to read. */
        __declspec(property(get = getId)) int id; /* 1 or 2 */
        __declspec(property(get = getFighter)) Fighter fighter;
        __declspec(property(get = getName)) std::string name;
        __declspec(property(get = getCostume)) int costume;
        __declspec(property(get = getIsComputer)) bool isComputer;

        /* Read and change them like normal numbers. Changing them does nothing once the player is knocked out. */
        __declspec(property(get = getHealth, put = setHealth)) int health;          /* 0 knocks it out, only while the round is on */
        __declspec(property(get = getMaxHealth, put = setMaxHealth)) int maxHealth; /* until the next match */
        __declspec(property(get = getBeast, put = setBeast)) int beast;             /* the beast gauge */
        /* Only to read. */
        __declspec(property(get = getMaxBeast)) int maxBeast;     /* two bars */
        __declspec(property(get = getBeastBar)) int beastBar;     /* one bar */
        __declspec(property(get = getBeastGone)) bool beastGone;  /* a super beast has used it up */
        __declspec(property(get = getForm)) Form form;
        __declspec(property(get = getIsBeast)) bool isBeast;
        __declspec(property(get = getKnockedOut)) bool knockedOut;
        __declspec(property(get = getRoundsWon)) int roundsWon;
        __declspec(property(get = getDistance)) float distance; /* to the other fighter, in meters */
        __declspec(property(get = getLastDamage)) int lastDamage; /* what the last hit took */
        __declspec(property(get = getHitStun)) int hitStun;     /* frames that a hit holds him, on top of its motion */
        __declspec(property(get = getGuardStun)) int guardStun; /* frames that a guarded hit holds him */
        __declspec(property(get = getLastAction)) int lastAction; /* what he did before, as animation.number */
        __declspec(property(get = getAttack)) int attack;       /* number of its attack. It stays until the next one */
        __declspec(property(get = getAddress)) uint32_t address;
        __declspec(property(get = getRawState)) uint32_t rawState; /* one bit for each mark, documentation/game/fighter-values.md */

        /* Read and change them too. */
        __declspec(property(get = getPosition, put = setPosition)) Position position; /* the walls still stop him */
        __declspec(property(get = getDirection, put = setDirection)) int direction;   /* 0 to 65535 is once around. When he moves or attacks, the game turns him to the opponent again */
        __declspec(property(get = getFallSpeed, put = setFallSpeed)) float fallSpeed; /* meters per frame, below 0 he goes up */
        __declspec(property(get = getComboCount, put = setComboCount)) int comboCount; /* hits in a row that he has landed. Later ones are weaker */
        /* These belong to his form: the game sets them again in a new round and when he changes into the beast or back. */
        __declspec(property(get = getStrength, put = setStrength)) int strength; /* damage that he does x strength / 256 */
        __declspec(property(get = getDefense, put = setDefense)) int defense;    /* damage that he takes x defense / 256, so more is worse */
        __declspec(property(get = getWeight, put = setWeight)) int weight;       /* heavy ones fly less far */

        /* Throws him into the air, in meters per frame. 0.1 is a normal jump or so. */
        void launch(float up, float forward = 0) const
        {
            if (!detail::ready("launch"))
                return;
            detail::change([index = m_index, up, forward] { detail::flying[index] = {3, up * -100, forward * 100}; });
        }
        /* Into the beast, as soon as he can, or back to human with false. quiet: back without the effect and the sound. */
        void beastMode(bool on = true, bool quiet = false) const
        {
            if (!detail::ready("beastMode"))
                return;
            detail::wantsBeast[m_index] = on;
            if (!on)
                detail::change([index = m_index, quiet] {
                    const br3_fighter one = detail::readFighter(index);
                    if (one.address && one.form != BR3_FORM_HUMAN)
                        detail::call(0x133BA0, {one.address, quiet ? 0x17u : 0x14u, 0});
                });
        }

        /* false: he gets hit even when he stands still or holds back. Until the match is left. */
        __declspec(property(get = getCanGuard, put = setCanGuard)) bool canGuard;
        bool getCanGuard() const { return !detail::noGuard[m_index]; }
        void setCanGuard(bool on) const { detail::noGuard[m_index] = !on; }
        __declspec(property(get = getHitNow)) HitNow hitNow;
        HitNow getHitNow() const
        {
            const uint32_t he = now().address;
            HitNow out;
            if (!he || detail::hitNow[m_index] < 0 || detail::peek<int>(he + 0x220) < 0x90)
                return out;
            const uint32_t marks = detail::peek<uint32_t>(he + 0x134);
            out.number = detail::hitNow[m_index];
            out.untilHit = (std::max)(detail::peek<int>(he + 0x274), 0) >> 8, out.hitting = (std::max)(detail::peek<int>(he + 0x270), 0) >> 8;
            out.damage = detail::peek<int>(he + 0x280), out.strength = detail::peek<int>(he + 0x288);
            out.height = marks & 0x100 ? AttackHeight::High : marks & 0x40 ? AttackHeight::Low : AttackHeight::Middle;
            for (int i = 1; i <= 4; ++i)
                if (marks & (0x40000u << i))
                    out.reaction = static_cast<HitReaction>(i);
            out.breaksGuard = (marks & 0x20000) != 0;
            if (const uint32_t list = detail::peek<uint32_t>(he + 0x150))
                for (uint32_t at = detail::peek<uint32_t>(list + 0x3C), i = 0; at && i < 20; ++i, at += 0x40)
                    if (const uint32_t on = detail::peek<uint32_t>(at); on & 8)
                        out.boxes.push_back({detail::peek<int>(at + 8), detail::peek<float>(at + 0x1C) / 100,
                                             {detail::peek<float>(at + 0x10) / 100, detail::peek<float>(at + 0x14) / -100, detail::peek<float>(at + 0x18) / 100}});
            return out;
        }

        /* One of his attacks, as soon as he can: 0x00 punch, 0x10 kick, 0x20 beast, and more in documentation/moddingapi/cpp.md. */
        void startAttack(int number) const
        {
            detail::change([index = m_index] { detail::own[index].asked = false; });
            startAction(number + 0x90);
        }
        /* One of your own. It runs inside the normal punch, so for events.attackStart it is attack 0. Only while he stands on the ground. */
        void startAttack(const Attack &attack) const
        {
            startAction(0x90);
            detail::change([index = m_index, attack] {
                detail::own[index].attack = attack, detail::own[index].asked = true;
            });
        }
        /* Anything he can do, by the number that animation.number and events.actionChange show. A jump (0x13) also needs up to be held. */
        void startAction(int number) const
        {
            if (detail::ready("startAction") && now().address)
                detail::wantsAction[m_index] = std::clamp(number, 0, 0x1FFF);
        }
        /* Where a part of his body is. 6 is the head, 10 and 14 are the hands. */
        Position bone(int number) const
        {
            const uint32_t he = now().address, model = he ? detail::peek<uint32_t>(he + 0x110) : 0;
            const int one = detail::boneOf(model, number);
            if (one < 0)
                return {};
            const uint32_t place = detail::peek<uint32_t>(model + 0x1C) + 0x40 * static_cast<uint32_t>(one) + 0x30;
            return detail::fromGame(detail::peek<float>(place), detail::peek<float>(place + 4), detail::peek<float>(place + 8));
        }

        void heal(int amount) const { health = health + amount; }
        void hurt(int amount) const { health = health - amount; }
        void addBeast(int amount) const { beast = beast + amount; } /* or takes it, with a minus */
        void knockOut() const { health = 0; }

        /* What it does now. If several are true at once, the one that comes first in PlayerState. */
        PlayerState getState() const
        {
            const uint32_t bits = rawState;
            for (int one = 1; one <= static_cast<int>(PlayerState::Standing); ++one)
                if (bits & bitsOf(static_cast<PlayerState>(one)))
                    return static_cast<PlayerState>(one);
            return PlayerState::None;
        }
        /* Is this one true now, whatever else is. */
        bool getState(PlayerState state) const { return (rawState & bitsOf(state)) != 0; }

        int getId() const { return m_index + 1; }
        Fighter getFighter() const { return static_cast<Fighter>(now().character); }
        std::string getName() const { return nameOf(getFighter()); }
        int getCostume() const { return now().costume; }
        bool getIsComputer() const { return now().computer != 0; }
        int getHealth() const { return now().life; }
        void setHealth(int value) const { set(BR3_VALUE_LIFE, (std::max)(value, 0), "health"); }
        int getMaxHealth() const { return now().life_max; }
        void setMaxHealth(int value) const { set(BR3_VALUE_LIFE_MAX, value, "maxHealth"); }
        int getBeast() const { return now().gauge; }
        void setBeast(int value) const { set(BR3_VALUE_GAUGE, value, "beast"); }
        int getMaxBeast() const { return BR3_GAUGE_MAX; }
        int getBeastBar() const { return BR3_GAUGE_BAR; }
        bool getBeastGone() const { return now().gauge_gone != 0; }
        Form getForm() const { return static_cast<Form>(now().form); }
        bool getIsBeast() const { return now().form != BR3_FORM_HUMAN; }
        bool getKnockedOut() const { return now().out != 0; }
        int getRoundsWon() const { return detail::readFighter(1 - m_index).rounds_lost; }
        Position getPosition() const
        {
            const br3_fighter one = now();
            return detail::fromGame(one.x, one.y, one.z);
        }
        void setPosition(Position to) const
        {
            if (!detail::ready("position"))
                return;
            /* The game takes his place from the model in every picture, so that is what has to move. */
            detail::change([index = m_index, to] {
                const br3_fighter one = detail::readFighter(index);
                const uint32_t model = one.address ? detail::peek<uint32_t>(one.address + 0x110) : 0;
                if (!model)
                    return;
                const float wanted[3] = {to.x * 100, to.y * -100, to.z * 100}, is[3] = {one.x, one.y, one.z};
                for (uint32_t i = 0; i < 3; ++i)
                {
                    detail::poke<float>(model + 0xA0 + 4 * i, detail::peek<float>(model + 0xA0 + 4 * i) + wanted[i] - is[i]);
                    detail::poke<float>(one.address + 0x180 + 4 * i, wanted[i]);
                }
                if (const uint32_t bones = detail::peek<uint32_t>(model + 0x14))
                    detail::poke<uint32_t>(bones, detail::peek<uint32_t>(bones) & ~4u); /* work it out again */
                if (to.y > 0.01f && detail::peek<float>(one.address + 0x1C4) == 0)
                    detail::poke<float>(one.address + 0x1C4, 0.684f); /* he falls */
            });
        }
        int getDirection() const { return get<int>(0x194) & 0xFFFF; }
        void setDirection(int to) const
        {
            if (!detail::ready("direction"))
                return;
            detail::change([index = m_index, to] {
                const uint32_t at = detail::readFighter(index).address, model = at ? detail::peek<uint32_t>(at + 0x110) : 0;
                if (model)
                    detail::call(0x1703A0, {model, detail::whole(static_cast<int16_t>(to - detail::peek<int>(at + 0x194)))});
            });
        }
        float getFallSpeed() const { return get<float>(0x1C0) / 100; }
        void setFallSpeed(float value) const { put<float>(0x1C0, value * 100); }
        int getLastDamage() const { return get<int>(0x260); }
        int getComboCount() const { return get<int16_t>(0x14C); }
        void setComboCount(int value) const { put<int16_t>(0x14C, static_cast<int16_t>(std::clamp(value, 0, 999))); }
        int getHitStun() const { return get<int>(0x29C); }
        int getGuardStun() const { return get<int>(0x294); }
        int getLastAction() const { return get<int>(0x224); }
        int getStrength() const { return get<int>(0x824); }
        void setStrength(int value) const { put<int>(0x824, std::clamp(value, 0, 65536)); }
        int getDefense() const { return get<int>(0x828); }
        void setDefense(int value) const { put<int>(0x828, std::clamp(value, 0, 65536)); }
        int getWeight() const { return get<int>(0x81C); }
        void setWeight(int value) const { put<int>(0x81C, std::clamp(value, 1, 65536)); }
        float getDistance() const
        {
            const br3_fighter one = now(), two = detail::readFighter(1 - m_index);
            return std::hypot(one.x - two.x, one.y - two.y, one.z - two.z) / 100;
        }
        int getAttack() const { return now().attack; }
        uint32_t getAddress() const { return now().address; }
        uint32_t getRawState() const { return now().doing; }

    private:
        static constexpr uint32_t bitsOf(PlayerState state)
        {
            switch (state)
            {
            case PlayerState::Thrown: return BR3_DOING_IS_THROWN;
            case PlayerState::Throwing: return BR3_DOING_THROW;
            case PlayerState::Lying: return BR3_DOING_LIES;
            case PlayerState::GettingUp: return 0x40000;
            case PlayerState::SafeLanding: return 0x40;
            case PlayerState::Flying: return 0x6000000;
            case PlayerState::Hurt: return BR3_DOING_IS_HIT;
            case PlayerState::ChangingForm: return BR3_DOING_CHANGES_FORM;
            case PlayerState::Guarding: return BR3_DOING_GUARD;
            case PlayerState::Attacking: return BR3_DOING_ATTACK;
            case PlayerState::SideStepping: return 0x200;
            case PlayerState::Dashing: return 0x400;
            case PlayerState::WalkingForward: return 0x2;
            case PlayerState::WalkingBack: return 0x4;
            case PlayerState::Falling: return 0x2000;
            case PlayerState::Jumping: return 0x1000;
            case PlayerState::InAir: return BR3_DOING_AIR;
            case PlayerState::Crouching: return BR3_DOING_CROUCH;
            case PlayerState::Standing: return 0x1;
            default: return 0;
            }
        }
        br3_fighter now() const { return detail::readFighter(m_index); }
        template <class Value>
        Value get(uint32_t place) const
        {
            const uint32_t at = now().address;
            return at ? detail::peek<Value>(at + place) : Value{};
        }
        template <class Value>
        void put(uint32_t place, Value value) const
        {
            if (const uint32_t at = now().address)
                detail::poke<Value>(at + place, value);
        }
        void set(int what, int value, const char *name) const
        {
            if (detail::ready(name))
                detail::api->fighter_set(m_index, what, value);
        }
        int m_index;
    };

    /* ---------------------------------------------------------------- the match */

    namespace detail
    {
        inline std::atomic<bool> timeStands{false};
        inline std::atomic<int> standsAt{-1};
        inline std::atomic<float> slowness{1};
        inline std::atomic<bool> frozen{false};
        inline std::atomic<int> steps{0};
        inline std::atomic<int> slowFor{0}; /* frames, below 0 without an end */
        inline constexpr uint32_t kStandStill = 0x1F405E; /* 2 bytes: the fight stands still for one picture less than this */
    }

    struct Speed
    {
        /* The whole fight stands still for that many frames, like the game does it after a hard hit. */
        void freeze(int frames) const
        {
            if (detail::ready("match.speed.freeze") && detail::readMatch().state != BR3_MATCH_NONE)
                detail::poke<int16_t>(detail::kStandStill, static_cast<int16_t>(std::clamp(frames, 0, 3600) + 1));
        }
        /* 0.5 is half as fast. frames: how long. Without it, until stopSlowMotion or until the match is left. */
        void slowMotion(float speed, int frames = 0) const
        {
            detail::slowness = std::clamp(speed, 0.01f, 1.0f);
            detail::slowFor = frames > 0 ? frames : -1;
        }
        void stopSlowMotion() const { detail::slowness = 1.0f, detail::slowFor = 0; }
        /* The fight stands still without a menu, until you set it to false or the match is left. step lets it go on for some frames. */
        __declspec(property(get = getFrozen, put = setFrozen)) bool frozen;
        bool getFrozen() const { return detail::frozen; }
        void setFrozen(bool on) const { detail::frozen = on, detail::steps = 0; }
        void step(int frames = 1) const { detail::steps += (std::max)(frames, 0); }
    };

    struct Timer
    {
        __declspec(property(get = getSeconds)) int seconds;                 /* left in this round, -1 without a limit */
        __declspec(property(get = getFrames, put = setFrames)) int frames;  /* the same in frames, 60 a second. -1 takes the limit away */
        __declspec(property(get = getStopped, put = setStopped)) bool stopped; /* until the match is left */
        int getSeconds() const
        {
            const int left = getFrames();
            return left < 0 ? -1 : left / 60;
        }
        int getFrames() const { return detail::readMatch().time_left; }
        void setFrames(int value) const
        {
            if (!detail::ready("match.timer.frames"))
                return;
            detail::standsAt = value;
            detail::api->match_set(BR3_MATCH_TIME_LEFT, value);
        }
        bool getStopped() const { return detail::timeStands; }
        void setStopped(bool on) const
        {
            if (on != detail::timeStands)
                detail::standsAt = -1;
            detail::timeStands = on;
        }
    };

    /* One opponent of the arcade mode. Changes count from his fight on. */
    class Opponent
    {
    public:
        explicit Opponent(uint32_t address) : m_address(address) {}
        __declspec(property(get = getFighter, put = setFighter)) Fighter fighter;
        __declspec(property(get = getStage, put = setStage)) int stage;
        __declspec(property(get = getComStrength, put = setComStrength)) int comStrength;
        Fighter getFighter() const { return static_cast<Fighter>(detail::peek<int16_t>(m_address + 6)); }
        void setFighter(Fighter one) const { detail::poke<int16_t>(m_address + 6, static_cast<int16_t>(one)); }
        int getStage() const { return detail::peek<int16_t>(m_address + 4); }
        void setStage(int number) const { detail::poke<int16_t>(m_address + 4, static_cast<int16_t>(std::clamp(number, 1, 9))); }
        int getComStrength() const { return detail::peek<int16_t>(m_address + 8); }
        void setComStrength(int value) const { detail::poke<int16_t>(m_address + 8, static_cast<int16_t>(std::clamp(value, 0, 255))); }

    private:
        uint32_t m_address;
    };

    struct Arcade
    {
        __declspec(property(get = getOpponents)) std::vector<Opponent> opponents; /* empty outside of arcade and survival */
        __declspec(property(get = getCurrent)) int current;                       /* which of them it is now, from 0 */
        std::vector<Opponent> getOpponents() const
        {
            std::vector<Opponent> all;
            const int kind = detail::readScreen().kind;
            if (kind == BR3_KIND_ARCADE || kind == BR3_KIND_SURVIVAL)
                for (int i = 0; i < std::clamp<int>(detail::peek<int16_t>(0x1F52B6), 0, 20); ++i)
                    all.emplace_back(0x1F52D4 + 0xCu * static_cast<uint32_t>(i));
            return all;
        }
        int getCurrent() const { return detail::peek<int16_t>(0x1F52BA); }
    };

    /* Who moves a fighter. Normal: as the game has it. */
    enum class Control { Normal, Person, Computer };

    namespace detail
    {
        struct NextFight /* game thread */
        {
            int step = 0; /* 1: asked for, 2: its fighters are being made */
            int stage = 0, fighter[2]{}, costume[2]{};
            Control control[2]{};
        };
        inline NextFight nextFight;
        inline Control controls[2]{}; /* for every fight */
        inline Control controlOf(int player) { return nextFight.step && nextFight.control[player] != Control::Normal ? nextFight.control[player] : controls[player]; }
        /* Fighter +0x0A says who moves him, +0x18 whose buttons he listens to. */
        inline void setControl(uint32_t fighter, int player, Control who)
        {
            if (!fighter || who == Control::Normal)
                return;
            const int16_t strength = peek<int16_t>(0x1F52AC);
            poke<int16_t>(fighter + 0x0A, who == Control::Person ? int16_t{0} : strength >= 0x10 ? strength : int16_t{0x10});
            poke<uint32_t>(fighter + 0x18, who == Control::Person ? 0x1F5394u + 0x58u * static_cast<uint32_t>(player) : 0u);
        }
    }

    class Match
    {
    public:
        Player players[2]{Player(0), Player(1)}; /* for (Player &player : match.players) */
        Player &player(int id) { return players[id == 2 ? 1 : 0]; }

        const Timer timer;
        const Speed speed;
        const Arcade arcade;

        /* Only to read. */
        __declspec(property(get = getRunning)) bool running;   /* there is a fight, its intro and end included */
        __declspec(property(get = getFighting)) bool fighting; /* a round is on right now */
        __declspec(property(get = getPaused)) bool paused;     /* a pause menu is open */
        __declspec(property(get = getReplay)) bool replay;     /* the end of the round is shown again. The game really fights it again */
        __declspec(property(get = getState)) MatchState state;
        __declspec(property(get = getRound)) int round;             /* 1 for the first, 0 for the deciding round after a draw */
        __declspec(property(get = getRoundWinner)) int roundWinner; /* 1 or 2 once the round is over, 0 is a draw or not yet */
        __declspec(property(get = getWinner)) int winner;           /* 1 or 2 once the match is won, else 0 */
        __declspec(property(get = getStage)) int stage;
        __declspec(property(get = getAddress)) uint32_t address;
        /* 1 to 5. Goes back to the options with the next game. */
        __declspec(property(get = getRoundsToWin, put = setRoundsToWin)) int roundsToWin;

        /* How strong the computer plays, 0 to 255. The game sets it again each round. */
        __declspec(property(get = getComStrength, put = setComStrength)) int comStrength;
        /* Leaves the match, back to the start of the game. */
        void quit() const
        {
            if (detail::ready("match.quit") && getRunning())
                detail::call(0x12BBF0, {});
        }

        /* Person or computer, for every fight that is made from now on: set it in start(), on a select screen, whenever you like. */
        void setControl(int player, Control who) const
        {
            if (player == 0 || player == 1)
                detail::change([player, who] { detail::controls[player] = who; });
        }
        /* Ends this fight and begins another one in the same mode, with who plays if you want that. Only during a match. */
        void loadFight(int stage, Fighter fighter1, int costume1, Fighter fighter2, int costume2, Control player1 = Control::Normal, Control player2 = Control::Normal) const
        {
            if (!detail::ready("match.loadFight"))
                return;
            detail::change([=] {
                if (detail::readMatch().state == BR3_MATCH_NONE || detail::nextFight.step)
                    return;
                const auto known = [](Fighter one) { return static_cast<int>(one) >= 1 && static_cast<int>(one) <= 99; };
                if (!known(fighter1) || !known(fighter2) || stage < 1 || stage > 99)
                    return detail::api->log("match.loadFight: there is no such fighter or stage");
                detail::nextFight = {1, stage, {static_cast<int>(fighter1), static_cast<int>(fighter2)}, {costume1, costume2}, {player1, player2}};
                /* The way the game itself leaves a fight when a second player joins in the middle of it. */
                detail::poke<int16_t>(0x1F5292, 4);
                detail::poke<uint32_t>(0x1F5288, 2);
                detail::call(0x12FCB4, {2});
            });
        }
        /* Shows what hits (red) and what can be hit, as the makers of the game saw it. */
        __declspec(property(get = getShowBoxes, put = setShowBoxes)) bool showBoxes;
        bool getShowBoxes() const { return detail::peek<int16_t>(0x1F4B80) != 0; }
        void setShowBoxes(bool on) const { detail::poke<int16_t>(0x1F4B80, on ? 3 : 0), detail::poke<int16_t>(0x1F4B82, on ? 3 : 0); }

        int getComStrength() const { return detail::peek<int>(comAt()); }
        void setComStrength(int value) const { detail::poke<int>(comAt(), std::clamp(value, 0, 255)); }
        bool getRunning() const { return detail::readMatch().state != BR3_MATCH_NONE; }
        bool getFighting() const { return detail::readMatch().state == BR3_MATCH_FIGHTING; }
        bool getPaused() const { return getRunning() && detail::readScreen().paused != 0; }
        bool getReplay() const { return detail::readMatch().replay != 0; }
        MatchState getState() const
        {
            const br3_match now = detail::readMatch();
            return now.match_winner >= 0 ? MatchState::MatchOver : static_cast<MatchState>(now.state);
        }
        int getRound() const { return detail::readMatch().round; }
        int getRoundWinner() const { return detail::readMatch().winner + 1; }
        int getWinner() const { return detail::readMatch().match_winner + 1; }
        int getStage() const { return detail::readMatch().stage; }
        uint32_t getAddress() const { return detail::readMatch().address; }
        int getRoundsToWin() const { return detail::readMatch().rounds_to_win; }
        void setRoundsToWin(int value) const
        {
            if (detail::ready("match.roundsToWin"))
                detail::api->match_set(BR3_MATCH_ROUNDS_TO_WIN, value);
        }

    private:
        static uint32_t comAt()
        {
            const uint32_t at = detail::readMatch().address;
            return at ? at + 0x1C : 0;
        }
    };
    inline Match match;

    /* ---------------------------------------------------------------- fighters: special moves of your own */

    namespace detail
    {
        struct Move
        {
            int combo = 0, step = 0; /* of a string, 0: none */
            Fighter fighter{};
            std::vector<uint16_t> directions; /* 0x1000 up, 0x2000 forward, 0x4000 down, 0x8000 back */
            uint16_t buttons = 0;
            int frames = 0;
            bool needsBeast = false;
            std::function<void(Player &)> run;
        };
        inline std::vector<std::shared_ptr<Move>> moves;
        inline std::vector<std::function<void(Player &, int)>> specialMove;

        /* "236P": directions like on the number pad for somebody who looks to the right, then P, K, B or G, or several with a +. */
        inline bool readInput(const std::string &input, Move &move)
        {
            constexpr uint16_t pad[] = {0, 0xC000, 0x4000, 0x6000, 0x8000, 0, 0x2000, 0x9000, 0x1000, 0x3000};
            for (const char one : input)
            {
                if (one >= '1' && one <= '9' && !move.buttons)
                    move.directions.push_back(pad[one - '0']);
                else if (const size_t at = std::string("PKBG").find(one); at != std::string::npos)
                    move.buttons |= std::array<uint16_t, 4>{0x80, 0x40, 0x20, 0x08}[at];
                else if (one != '+' || !move.buttons)
                    return false;
            }
            return move.buttons != 0;
        }

        /* Right before the game decides what he does, so that the move wins over the game's own attack. */
        inline int combos = 0, comboNow[2]{}, comboStep[2]{};
        inline void watchMoves(int index, const br3_fighter &now)
        {
            if (comboNow[index] && wantsAction[index] < 0 && peek<int>(now.address + 0x220) < 0x90)
                comboNow[index] = 0; /* he does no attack any more */
            static std::vector<std::pair<uint16_t, uint64_t>> last[2]; /* directions, and since when */
            const uint16_t held = peek<uint16_t>(now.address + 0x36E), pressed = peek<uint16_t>(now.address + 0x370), direction = held & 0xF000;
            auto &all = last[index];
            /* After one of ours the game forgets what it has recognized in the same buttons; it does so for up to 5 frames. */
            static uint64_t quietUntil[2]{};
            const auto forget = [&] { poke<int16_t>(now.address + 0x504, -1), poke<int16_t>(now.address + 0x7DC, -1); };
            if (frames < quietUntil[index])
                forget();
            if (all.empty() || all.back().first != direction)
                all.emplace_back(direction, frames.load());
            if (all.size() > 24)
                all.erase(all.begin());
            if (!pressed || readMatch().state != BR3_MATCH_FIGHTING)
                return;
            std::shared_ptr<Move> best;
            for (const auto &move : moves)
            {
                if (static_cast<int>(move->fighter) != static_cast<int>(match.players[index].fighter) || (held & move->buttons) != move->buttons || !(pressed & move->buttons) ||
                    (move->needsBeast && now.form == BR3_FORM_HUMAN) || (move->step ? comboNow[index] != move->combo || comboStep[index] != move->step - 1 || wantsAction[index] >= 0
                                 : best && (best->step || best->directions.size() >= move->directions.size())))
                    continue;
                size_t left = move->directions.size();
                for (size_t i = all.size(); left && i-- > 0;)
                {
                    const uint64_t until = i + 1 < all.size() ? all[i + 1].second : frames.load();
                    if (frames - until > static_cast<uint64_t>(move->frames))
                        break;
                    if (all[i].first == move->directions[left - 1])
                        --left;
                    else if (i + 1 == all.size() && move->directions.size())
                        break; /* the last direction is still held when the button comes */
                }
                if (!left)
                    best = move;
            }
            if (!best)
                return;
            all.clear();
            forget(), quietUntil[index] = frames + 8;
            comboNow[index] = best->combo, comboStep[index] = best->step;
            careful("a special move", [&] { best->run(match.players[index]); });
        }
    }

    class SpecialMove
    {
    public:
        explicit SpecialMove(std::shared_ptr<detail::Move> move) : m_move(std::move(move)) {}
        __declspec(property(get = getFrames, put = setFrames)) int frames;            /* how long the whole input may take */
        __declspec(property(get = getNeedsBeast, put = setNeedsBeast)) bool needsBeast; /* only in the beast form */
        int getFrames() const { return m_move->frames; }
        void setFrames(int value) const { m_move->frames = std::clamp(value, 1, 600); }
        bool getNeedsBeast() const { return m_move->needsBeast; }
        void setNeedsBeast(bool on) const { m_move->needsBeast = on; }

    private:
        std::shared_ptr<detail::Move> m_move;
    };

    /* combo.add("236P", 0x10).add("P", 1).add("K", kick): the first step is how it starts, the next ones can be pressed while the attack before
     * them runs. An attack is a number of the game's or an Attack of yours. */
    class Combo
    {
    public:
        explicit Combo(Fighter fighter) : m_fighter(fighter), m_number(++detail::combos) {}
        Combo &add(const std::string &input, int attack)
        {
            return put(input, [attack](Player &player) { player.startAttack(attack); });
        }
        Combo &add(const std::string &input, const Attack &attack)
        {
            return put(input, [attack](Player &player) { player.startAttack(attack); });
        }

    private:
        Combo &put(const std::string &input, std::function<void(Player &)> run)
        {
            auto move = std::make_shared<detail::Move>();
            const bool good = detail::readInput(input, *move);
            move->fighter = m_fighter, move->run = std::move(run), move->combo = m_number, move->step = m_steps++;
            move->frames = 10 + 8 * static_cast<int>(move->directions.size());
            if (detail::worked(good && detail::starting, "combo.add \"" + input + "\""))
                detail::moves.push_back(move);
            return *this;
        }
        Fighter m_fighter;
        int m_number, m_steps = 0;
    };

    class FighterInfo
    {
    public:
        explicit FighterInfo(Fighter fighter) : m_fighter(fighter) {}
        /* addSpecialMove("236P", [](Player &player) { player.startAttack(0x10); }); Only in start(). */
        SpecialMove addSpecialMove(const std::string &input, std::function<void(Player &)> run) const
        {
            auto move = std::make_shared<detail::Move>();
            const bool good = detail::readInput(input, *move);
            move->fighter = m_fighter, move->run = std::move(run);
            move->frames = 10 + 8 * static_cast<int>(move->directions.size());
            if (detail::worked(good && detail::starting && move->run, "addSpecialMove \"" + input + "\""))
                detail::moves.push_back(move);
            return SpecialMove(move);
        }

        /* Changes an attack that the game has: get(Fighter::Yugo).attack(0).hits[0].damage = 30. In start() or later. Write AttackChange &. */
        AttackChange &attack(int number) const { return detail::attackChanges[{static_cast<int>(m_fighter), number}]; }
        /* In percent of what everybody has, 1 to 1000. From the next fight on. */
        void health(int percent) const { detail::worked(detail::api->fighter_health(static_cast<int>(m_fighter), percent) != 0, "fighters.get().health"); }
        /* A string: every press is its own attack. Only in start(). */
        Combo addCombo() const { return Combo(m_fighter); }

    private:
        Fighter m_fighter;
    };

    /* A new stage, costume or fighter, as a copy of one of the game's. Replace its files with file(). Everybody finds it on the select
     * screens with R2; match.loadFight takes its number too. Only in start(). */
    class Addition
    {
    public:
        Addition() = default;
        Addition(int number, std::string files) : m_number(number), m_files(std::move(files)) {}
        explicit operator bool() const { return m_number != 0; } /* false: there was no room, or no such base */
        __declspec(property(get = getNumber)) int number;
        int getNumber() const { return m_number; }
        operator Fighter() const { return static_cast<Fighter>(m_number); }
        /* own is a file of the mod's folder. name is as in the game's folder: "0000.ttm" of a stage or fighter; of a costume "00.ttm" and
         * "00.ti" for the human, "10.ttm" and "10.ti" for the beast. */
        const Addition &file(const std::string &name, const std::string &own) const
        {
            if (m_number && !detail::api->replace_file((m_files + name).c_str(), own.c_str()))
                detail::api->log((own + " could not be used for " + m_files + name).c_str());
            return *this;
        }
        /* Only of a fighter: his voice and the other sounds of his own. Tools/sounds.py makes the two files out of .wav files. */
        const Addition &sounds(const std::string &cfg, const std::string &wfp) const
        {
            const std::string to = m_files.rfind("chr/", 0) == 0 && m_files.size() == 8 ? "se/" + m_files.substr(0, 7) + "00." : "";
            if (m_number && (to.empty() || !detail::api->replace_file((to + "cfg").c_str(), cfg.c_str()) || !detail::api->replace_file((to + "wfp").c_str(), wfp.c_str())))
                detail::api->log((cfg + " and " + wfp + " could not be used as sounds").c_str());
            return *this;
        }

    private:
        int m_number = 0;
        std::string m_files;
    };
    namespace detail
    {
        inline std::filesystem::path ownFile(const std::string &file)
        {
            const std::string whole = api->mod_dir + file;
            return std::filesystem::path(std::u8string(whole.begin(), whole.end()));
        }
        inline std::string threeDigits(int number) { return std::string(number < 10 ? "00" : number < 100 ? "0" : "") + std::to_string(number); }
        inline const char *folderOf(Fighter one)
        {
            constexpr const char *all[]{"", "ali", "bak", "bus", "gad", "jen", "lon", "mar", "ron", "shu", "stu", "uli", "yug", "mba", "ura"};
            const int number = static_cast<int>(one);
            return number > 0 && number < 15 ? all[number] : "";
        }
    }
    /* What fighters.addSlot gives. */
    class Slot
    {
    public:
        Slot() = default;
        explicit Slot(int number) : m_number(number) {}
        explicit operator bool() const { return m_number != 0; }
        __declspec(property(get = getNumber)) int number;
        int getNumber() const { return m_number; }
        operator Fighter() const { return static_cast<Fighter>(m_number); }
        /* In percent of what everybody has, 1 to 1000. From the next fight on. */
        const Slot &health(int percent) const
        {
            detail::worked(detail::api->fighter_health(m_number, percent) != 0, "health of a slot");
            return *this;
        }

    private:
        int m_number = 0;
    };

    struct Fighters
    {
        FighterInfo get(Fighter fighter) const { return FighterInfo(fighter); }
        Addition add(const std::string &name, Fighter copyOf) const
        {
            const int number = detail::api->add_fighter(name.c_str(), static_cast<int>(copyOf));
            return {number, "chr/" + detail::threeDigits(number) + "/"};
        }
        /* One of the game's fighters under another name, with health and a costume of his own. He is on no list: start the fight with
         * match.loadFight(stage, slot, ...). costume -1: the one that loadFight says. Only in start(). */
        Slot addSlot(const std::string &name, Fighter fighter, int costume = -1) const
        {
            const int number = detail::api->slot_add(name.c_str(), static_cast<int>(fighter), costume);
            detail::worked(number != 0, "fighters.addSlot \"" + name + "\"");
            return Slot(number);
        }
    };
    inline Fighters fighters;

    /* The screen where fighters are chosen. The game's grid has no room for more. */
    struct CharacterSelect
    {
        /* Can be chosen, or not, whatever the save says. From the next select screen on. The save stays as it is. */
        void unlock(Fighter fighter) const { lock(fighter, 1, "unlock"); }
        void lock(Fighter fighter) const { lock(fighter, 2, "lock"); }
        void resetLock(Fighter fighter) const { lock(fighter, 0, "resetLock"); }
        /* The fighter that player 0 or 1 is looking at. Empty: he is not choosing. */
        std::optional<Fighter> cursor(int player) const
        {
            const int fighter = detail::api->get_cursor(player);
            return fighter ? std::optional<Fighter>(static_cast<Fighter>(fighter)) : std::nullopt;
        }

    private:
        static void lock(Fighter fighter, int how, const char *what)
        {
            detail::worked(detail::api->fighter_lock(static_cast<int>(fighter), how) != 0, std::string("characterSelect.") + what);
        }
    };
    inline CharacterSelect characterSelect;

    /* ---------------------------------------------------------------- the stage */

    namespace detail
    {
        inline std::atomic<uint32_t> stageAt{0};
        inline std::mutex stageLock;
        inline std::optional<Color> lightColor, fogColor;
        struct StagePart { bool hide, before; };
        inline std::map<uint32_t, StagePart> stageParts; /* by where it is, under stageLock */
        inline std::optional<float> fogStart, fogFull;
        inline std::optional<Position> windIs;
        inline void resetStage()
        {
            const std::lock_guard<std::mutex> hold(stageLock);
            stageAt = 0;
            stageParts.clear();
            lightColor.reset(), fogColor.reset(), fogStart.reset(), fogFull.reset(), windIs.reset();
        }
        template <class Value>
        void keep(std::optional<Value> &to, Value value)
        {
            const std::lock_guard<std::mutex> hold(stageLock);
            to = value;
        }
    }

    enum class WallType
    {
        Breakable,  /* breaks when it has taken its health, unless the option for walls says no */
        Glass,      /* breaks then even if the option says no */
        Untouchable /* takes no damage */
    };
    /* stage.walls[0]. Read and change them like normal numbers. */
    class Wall
    {
    public:
        explicit Wall(uint32_t place) : m_place(place) {}
        explicit operator bool() const { return m_place != 0; } /* false: there is no such wall */
        __declspec(property(get = getHealth, put = setHealth)) int health; /* what it can take; below half of it the wall looks cracked */
        __declspec(property(get = getDamage, put = setDamage)) int damage; /* what it has taken so far */
        __declspec(property(get = getType, put = setType)) WallType type;
        __declspec(property(get = getBroken)) bool broken;
        int getHealth() const { return m_place ? detail::peek<int16_t>(m_place + 8) : 0; }
        void setHealth(int value) const
        {
            if (m_place)
                detail::poke<int16_t>(m_place + 8, static_cast<int16_t>(std::clamp(value, 1, 32000)));
        }
        int getDamage() const { return broken ? health : m_place ? detail::peek<int16_t>(m_place + 0xA) : 0; }
        void setDamage(int value) const
        {
            if (m_place && !broken)
                detail::poke<int16_t>(m_place + 0xA, static_cast<int16_t>(std::clamp(value, 0, health - 1)));
        }
        WallType getType() const
        {
            const uint32_t bits = m_place ? detail::peek<uint32_t>(m_place) : 0;
            return bits & 8 ? WallType::Untouchable : bits & 4 ? WallType::Glass : WallType::Breakable;
        }
        void setType(WallType one) const
        {
            if (m_place)
                detail::poke<uint32_t>(m_place, (detail::peek<uint32_t>(m_place) & ~12u) | (one == WallType::Untouchable ? 8u : one == WallType::Glass ? 4u : 0u));
        }
        bool getBroken() const { return m_place && detail::peek<int16_t>(m_place + 0xA) < 0; }

    private:
        uint32_t m_place;
    };

    struct Walls
    {
        Wall operator[](int wall) const { return Wall(one(wall)); }
        __declspec(property(get = getCount)) int count;
        int getCount() const { return detail::peek<int>(at(0x58)); }
        bool broken(int wall) const { return one(wall) && detail::peek<int16_t>(one(wall) + 0x0A) < 0; }
        /* It falls over at the next hit against it. */
        void weaken(int wall) const
        {
            if (const uint32_t place = one(wall); place && !broken(wall))
                detail::poke<int16_t>(place + 0x0A, static_cast<int16_t>(detail::peek<int16_t>(place + 0x08) - 1));
        }
        /* In pieces at once, whatever the setting for walls is. */
        void breakDown(int wall) const
        {
            if (const uint32_t place = one(wall); place && !broken(wall))
                detail::poke<int16_t>(place + 0x0A, -1);
        }
        void repair(int wall) const
        {
            if (const uint32_t place = one(wall))
                detail::poke<int16_t>(place + 0x0A, 0);
        }

    private:
        static uint32_t at(uint32_t place)
        {
            const uint32_t stage = detail::stageAt;
            return stage ? stage + place : 0;
        }
        uint32_t one(int wall) const { return wall >= 0 && wall < getCount() ? detail::peek<uint32_t>(at(0x5C)) + 0x30 * static_cast<uint32_t>(wall) : 0; }
    };

    /* What you set stays until the match is left. */
    struct Light
    {
        __declspec(property(put = setColor)) Color color; /* the light is multiplied with it: white is normal */
        void setColor(Color one) const { detail::keep(detail::lightColor, one); }
        void reset() const { detail::keep(detail::lightColor, Color{}); }
    };

    struct Fog
    {
        __declspec(property(put = setColor)) Color color;
        __declspec(property(put = setStart)) float start; /* meters from the camera */
        __declspec(property(put = setFull)) float full;
        void setColor(Color one) const { detail::keep(detail::fogColor, one); }
        void setStart(float meters) const { detail::keep(detail::fogStart, (std::max)(meters, 0.01f)); }
        void setFull(float meters) const { detail::keep(detail::fogFull, (std::max)(meters, 0.02f)); }
        void reset() const
        {
            const std::lock_guard<std::mutex> hold(detail::stageLock);
            detail::fogColor.reset(), detail::fogStart.reset(), detail::fogFull.reset();
        }
    };

    /* The pieces the stage is made of: floor, railing, houses. Their numbers are different in every stage; go through them to see which is which.
     * What you change stays until the match is left. Things that move around by themselves, like trains, are not among them. */
    struct StageParts
    {
        __declspec(property(get = getCount)) int count;
        int getCount() const { return model() ? std::clamp(detail::peek<int>(file() + 0x0C), 0, 4096) : 0; }
        void hide(int part) const { set(part, 1); }
        void show(int part) const { set(part, 2); } /* also one that the stage itself hides */
        void reset(int part) const { set(part, 0); }
        bool hidden(int part) const { return part >= 0 && part < getCount() && (detail::peek<uint16_t>(at(part)) & 2); }

    private:
        static uint32_t model() { return detail::stageAt ? detail::peek<uint32_t>(detail::stageAt + 0x30) & 0x1FFFFFFF : 0; }
        static uint32_t file() { return detail::peek<uint32_t>(detail::peek<uint32_t>(model() + 0x10) + 0x1C) & 0x1FFFFFFF; }
        static uint32_t at(int part) { return (detail::peek<uint32_t>(file() + 8) & 0x1FFFFFFF) + 0x80 * static_cast<uint32_t>(part); }
        void set(int part, int how) const
        {
            if (part < 0 || part >= getCount())
                return;
            const std::lock_guard<std::mutex> hold(detail::stageLock);
            const auto found = detail::stageParts.find(at(part));
            if (how && found == detail::stageParts.end())
                detail::stageParts[at(part)] = {how == 1, (detail::peek<uint16_t>(at(part)) & 2) != 0};
            else if (how)
                found->second.hide = how == 1;
            else if (found != detail::stageParts.end())
            {
                detail::poke<uint16_t>(at(part), static_cast<uint16_t>((detail::peek<uint16_t>(at(part)) & ~2) | (found->second.before ? 2 : 0)));
                detail::stageParts.erase(found);
            }
        }
    };

    struct Stage
    {
        Walls walls;
        StageParts parts;
        Light light;
        Fog fog;
        __declspec(property(get = getFloorHeight)) float floorHeight;
        __declspec(property(get = getWind, put = setWind)) Position wind; /* moves hair and clothes, until the match is left */
        float getFloorHeight() const
        {
            const uint32_t stage = detail::stageAt;
            return stage ? detail::peek<float>(stage + 0x80) / -100 : 0;
        }
        /* Puts a model there, like looks.attachModel. Until the match is left. */
        Attached addModel(const std::string &file, Position at) const
        {
            return detail::ready("stage.addModel") ? Attached(detail::api->model_add(-1, 0, file.c_str()), at) : Attached();
        }
        Position getWind() const { return {detail::peek<float>(0x1F6FA0), -detail::peek<float>(0x1F6FA4), detail::peek<float>(0x1F6FA8)}; }
        void setWind(Position one) const { detail::keep(detail::windIs, one); }
        /* It breaks as soon as both lie on it. Only where the game has a floor that can break. */
        void crackFloor() const
        {
            if (const uint32_t stage = detail::stageAt; stage && detail::ready("stage.crackFloor"))
                detail::call(0x146278, {stage, 2000});
        }
    };
    inline Stage stage;

    /* Over the whole picture of a match, under your own drawing. */
    struct PictureEffects
    {
        void fadeOut(int frames = 30, bool white = false) const { fade(white ? -2 : -1, frames); } /* it stays dark until fadeIn */
        void fadeIn(int frames = 30, bool white = false) const { fade(white ? 2 : 1, frames); }
        void flash(int frames = 10) const { fade(2, frames); }

    private:
        static void fade(int kind, int frames)
        {
            if (detail::ready("picture.effects"))
                detail::call(0x12C8F0, {detail::whole(kind), detail::whole((std::max)(frames, 1))});
        }
    };
    enum class Align { Left, Middle, Right };

    /* A .png of yours for picture.image. Load it once, best in start(). Bigger than 256 x 256 is made smaller. */
    class Image
    {
    public:
        Image() = default;
        explicit Image(const std::string &file) : number(detail::api->load_image(file.c_str())) {}
        explicit operator bool() const { return number != 0; }
        int number = 0;
    };

    /* Draws into the game's own picture, only in events.drawInPicture. It has 640 x 448 points, whatever the window has. */
    struct Picture
    {
        static constexpr float width = 640, height = 448;
        PictureEffects effects;

        void box(float x, float y, float wide, float high, Color color = {}) const { quarter(x, y, wide, high, color, 0); }
        void image(const Image &one, float x, float y, float wide, float high, Color color = {}) const { quarter(x, y, wide, high, color, one.number); }
        void triangle(float x1, float y1, Color c1, float x2, float y2, Color c2, float x3, float y3, Color c3) const
        {
            const br3_corner three[]{{x1, y1, c1.packed(), 0, 0}, {x2, y2, c2.packed(), 0, 0}, {x3, y3, c3.packed(), 0, 0}};
            detail::api->picture_triangles(three, 3, 0);
        }
        void line(float x1, float y1, float x2, float y2, Color color = {}, float thickness = 2) const
        {
            const float x = x2 - x1, y = y2 - y1, length = std::sqrt(x * x + y * y);
            if (length <= 0)
                return;
            const float a = -y / length * thickness / 2, b = x / length * thickness / 2;
            triangle(x1 + a, y1 + b, color, x2 + a, y2 + b, color, x1 - a, y1 - b, color);
            triangle(x2 + a, y2 + b, color, x2 - a, y2 - b, color, x1 - a, y1 - b, color);
        }
        /* With the game's own letters. They are yellow and red; the color goes over that. Gives the width. */
        float text(float x, float y, const std::string &text, Color color = {}, float size = 24, bool shadow = true, Align align = Align::Left) const
        {
            if (shadow)
                detail::api->picture_text(x + size / 12, y + size / 12, text.c_str(), Color::rgba(0, 0, 0, color.opacity * 3 / 4).packed(), size, static_cast<int>(align));
            return detail::api->picture_text(x, y, text.c_str(), color.packed(), size, static_cast<int>(align));
        }
        float textWidth(const std::string &text, float size = 24) const { return detail::api->picture_text_width(text.c_str(), size); }
        void tint(Color color) const { box(0, 0, width, height, color); } /* over everything; give it an opacity */

    private:
        static void quarter(float x, float y, float wide, float high, Color color, int image)
        {
            const uint32_t c = color.packed();
            const br3_corner a{x, y, c, 0, 0}, b{x + wide, y, c, 1, 0}, d{x, y + high, c, 0, 1}, e{x + wide, y + high, c, 1, 1};
            const br3_corner six[]{a, b, d, b, e, d};
            detail::api->picture_triangles(six, 6, image);
        }
    };
    inline Picture picture;

    /* ---------------------------------------------------------------- new things and menus */

    struct Stages
    {
        Addition add(const std::string &name, int copyOf) const
        {
            const int number = detail::api->add_stage(name.c_str(), copyOf);
            return {number, "stg/" + detail::threeDigits(number) + "/"};
        }
    };
    inline Stages stages;
    struct Costumes
    {
        Addition add(const std::string &name, Fighter fighter, int copyOf = 0) const
        {
            const int number = detail::api->add_costume(name.c_str(), static_cast<int>(fighter), copyOf);
            return {number, std::string("chr/") + detail::folderOf(fighter) + "/0" + std::to_string(number)};
        }
    };
    inline Costumes costumes;

    /* A line of your own in the pause menu, in fights and practice. Only in start(). The menu stays open until pauseMenu.close(). */
    struct PauseMenu
    {
        void add(const std::string &name, detail::Function run) const
        {
            static std::deque<detail::Function> all;
            all.push_back(std::move(run));
            detail::api->pause_item(name.c_str(), [](void *which) { detail::careful("a line in the pause menu", *static_cast<detail::Function *>(which)); }, &all.back());
        }
        void close() const { detail::api->resume(); }
    };
    inline PauseMenu pauseMenu;

    /* mainMenu.add("MY SETTING", [] { ... }): in the main menu, in a list that opens with R2. Only in start(). */
    struct MainMenu
    {
        void add(const std::string &name, detail::Function run) const
        {
            static std::deque<detail::Function> all;
            all.push_back(std::move(run));
            detail::worked(detail::api->main_item(name.c_str(), [](void *which) { detail::careful("a line in the main menu", *static_cast<detail::Function *>(which)); }, &all.back()) != 0, "mainMenu.add \"" + name + "\"");
        }
    };
    inline MainMenu mainMenu;

    /* Lines on the page MOD OPTIONS, in the game's own OPTIONS. Left and right change them. What the player chose is kept in options.txt in the
     * mod's folder and is there again the next time. The variable has to live as long as the mod (static or global). Only in start().
     *
     *   static bool hats = true;    options.add("HATS", hats);
     *   static int size = 5;        options.add("SIZE", size, 1, 10);
     *   static int color = 0;       options.add("COLOR", color, {"RED", "BLUE"});     color is 0 or 1
     *   options.add("START AGAIN", [] { ... });                                       only something to press */
    struct Options
    {
        void add(const std::string &name, bool &value) const
        {
            add(name, 0, 1, {"OFF", "ON"}, [&value] { return value ? 1 : 0; }, [&value](int to) { value = to != 0; }, true);
        }
        void add(const std::string &name, int &value, int least, int most) const
        {
            add(name, least, most, {}, [&value] { return value; }, [&value](int to) { value = to; }, true);
        }
        void add(const std::string &name, int &value, std::vector<std::string> names) const
        {
            const int most = static_cast<int>(names.size()) - 1;
            add(name, 0, most, std::move(names), [&value] { return value; }, [&value](int to) { value = to; }, true);
        }
        void add(const std::string &name, detail::Function run) const
        {
            add(name, 0, 0, {}, [] { return 0; }, [run = std::move(run)](int) { run(); }, false);
        }

    private:
        struct One
        {
            std::string name;
            int least = 0, most = 0;
            std::vector<std::string> names{};
            std::function<int()> get{};
            std::function<void(int)> set{};
            bool kept = false;
        };
        static std::deque<One> &all()
        {
            static std::deque<One> list;
            return list;
        }
        static void add(const std::string &name, int least, int most, std::vector<std::string> names, std::function<int()> get, std::function<void(int)> set, bool kept)
        {
            if (!detail::worked(!names.empty() ? static_cast<int>(names.size()) == most - least + 1 : most >= least, "options.add \"" + name + "\""))
                return;
            One &one = all().emplace_back(One{name, least, most, std::move(names), std::move(get), std::move(set), kept});
            if (kept)
                read(one);
            std::vector<const char *> words;
            for (const std::string &word : one.names)
                words.push_back(word.c_str());
            detail::worked(detail::api->option_item(name.c_str(), least, most, words.empty() ? nullptr : words.data(), [](void *which, int set, int to) {
                One &it = *static_cast<One *>(which);
                int value = it.least;
                detail::careful("a line in the options", [&] {
                    if (set)
                    {
                        it.set(to);
                        if (it.kept)
                            write();
                    }
                    value = it.get();
                });
                return value; }, &one) != 0, "options.add \"" + name + "\"");
        }
        static void read(const One &one)
        {
            std::ifstream in(detail::ownFile("options.txt"));
            for (std::string line; std::getline(in, line);)
                if (line.size() > one.name.size() + 1 && line.compare(0, one.name.size(), one.name) == 0 && line[one.name.size()] == '=')
                    if (const int value = std::atoi(line.c_str() + one.name.size() + 1); value >= one.least && value <= one.most)
                        one.set(value);
        }
        static void write()
        {
            std::ofstream out(detail::ownFile("options.txt"));
            for (const One &one : all())
                if (one.kept)
                    out << one.name << '=' << one.get() << '\n';
        }
    };
    inline Options options;

    /* ---------------------------------------------------------------- menus */

    /* What happens after your function. Default: a line of the game does what it always does, one of yours leaves the menu open. */
    enum class After { Default = BR3_AFTER_NOTHING, Stay = BR3_AFTER_STAY, Close = BR3_AFTER_CLOSE };

    class Item;
    class Menu;
    namespace detail
    {
        using ItemFunction = std::function<After(int)>;
        inline int runItem(int item, void *which)
        {
            After after = After::Default;
            careful("a line in a menu", [&] { after = (*static_cast<ItemFunction *>(which))(item); });
            return static_cast<int>(after);
        }
        template <class Run>
        ItemFunction *itemFunction(Run run) /* [] { }, [](Item item) { }, both may return an After */
        {
            static std::deque<ItemFunction> all;
            all.push_back([run = std::move(run)]([[maybe_unused]] int number) mutable -> After {
                const auto call = [&] {
                    if constexpr (std::is_invocable_v<Run &>)
                        return run();
                    else
                        return run(Item(number));
                };
                if constexpr (std::is_void_v<decltype(call())>)
                    return call(), After::Default;
                else
                    return call();
            });
            return &all.back();
        }
    }

    /* A line in a menu: yours, the game's or another mod's. Lines of the game on the title screen are pictures and cannot be moved. */
    class Item
    {
    public:
        Item() = default;
        explicit Item(int number) : id(number) {}
        explicit operator bool() const { return id != 0; } /* false: there is no such line */
        int id = 0;

        const Item &rename(const std::string &name) const { return done(detail::api->item_name(id, name.c_str()), "rename"); }
        const Item &hide() const { return done(detail::api->item_hide(id, 1), "hide"); }
        const Item &show() const { return done(detail::api->item_hide(id, 0), "show"); }
        const Item &moveBefore(Item other) const { return done(other.id ? detail::api->item_before(id, other.id) : 0, "moveBefore"); }
        const Item &moveToEnd() const { return done(detail::api->item_before(id, 0), "moveToEnd"); }
        const Item &opens(const Menu &menu) const;
        /* Before the game does something. After::Stay or After::Close: it does nothing more. Only in start(). */
        template <class Run>
        const Item &onSelect(Run run) const { return done(detail::api->on_item(id, &detail::runItem, detail::itemFunction(std::move(run))), "onSelect"); }

    private:
        const Item &done(int good, const char *what) const
        {
            detail::worked(good != 0, std::string("item.") + what);
            return *this;
        }
    };

    class Menu
    {
    public:
        Menu() = default;
        explicit Menu(int number) : id(number) {}
        explicit operator bool() const { return id != 0; }
        int id = 0;

        /* Only in start(). The menu stays open, unless the function returns After::Close. */
        template <class Run>
        Item add(const std::string &name, Run run) const { return added(detail::api->item_add(id, name.c_str(), &detail::runItem, detail::itemFunction(std::move(run))), name); }
        Item add(const std::string &name) const { return added(detail::api->item_add(id, name.c_str(), nullptr, nullptr), name); }
        /* A line that opens a page of its own. It may have such lines too. */
        Menu addSubmenu(const std::string &name) const
        {
            const Menu made(detail::api->menu_add(name.c_str()));
            add(name).opens(made);
            return made;
        }
        /* The line with this name, the one it had in the beginning. */
        Item find(const std::string &name) const { return Item(detail::api->item_find(id, name.c_str())); }

    private:
        static Item added(int number, const std::string &name)
        {
            detail::worked(number != 0, "menu.add \"" + name + "\"");
            return Item(number);
        }
    };
    inline const Item &Item::opens(const Menu &menu) const { return done(menu.id ? detail::api->item_opens(id, menu.id) : 0, "opens"); }

    /* menus.pause.add("REFILL", [] { ...; return After::Close; });   menus.pause.addSubmenu("EXTRAS").add("HIDE HUD", [] { hud.hide(); });
     * pause is the one of fights and of practice. New lines of main are in the list that R2 opens, those of options on the page MOD OPTIONS. */
    struct Menus
    {
        Menu pause{BR3_MENU_PAUSE}, main{BR3_MENU_MAIN}, options{BR3_MENU_OPTIONS};
    };
    inline Menus menus;

    /* What the game keeps on the memory card, as it is right now. Changes count at once, and the game saves them like its own (if AUTO SAVE
     * is on, or by hand in the options). */
    struct FighterRecord
    {
        int used = 0, winsAgainstComputer = 0, fightsAgainstComputer = 0, winsAgainstPeople = 0, fightsAgainstPeople = 0, mostWinsInARow = 0;
    };
    struct Saved
    {
        FighterRecord record(Fighter one) const
        {
            const uint32_t at = recordAt(one);
            return at ? FighterRecord{number(at), number(at + 4), number(at + 6), number(at + 8), number(at + 10), number(at + 12)} : FighterRecord{};
        }
        void setRecord(Fighter one, const FighterRecord &to) const
        {
            detail::change([at = recordAt(one), to] {
                if (!at)
                    return;
                const int all[]{to.used, -1, to.winsAgainstComputer, to.fightsAgainstComputer, to.winsAgainstPeople, to.fightsAgainstPeople, to.mostWinsInARow};
                for (uint32_t i = 0; i < 7; ++i)
                    if (i != 1)
                        detail::poke<uint16_t>(at + 2 * i, static_cast<uint16_t>(std::clamp(all[i], 0, 65535)));
                changed();
            });
        }
        /* Kohryu and Uranus are hidden at first. */
        void unlockFighters() const
        {
            detail::change([] { detail::poke<uint32_t>(0x1F4BD4, detail::peek<uint32_t>(0x1F4BD4) | 3u), changed(); });
        }
        bool isUnlocked(Fighter one) const
        {
            const uint32_t bits = detail::peek<uint32_t>(0x1F4BD4);
            return one == Fighter::Kohryu ? (bits & 1) != 0 : one == Fighter::Uranus ? (bits & 2) != 0 : one != Fighter::None;
        }
        /* All of it, 2 kB, into a file in the mod's folder, and back. */
        bool exportTo(const std::string &file) const
        {
            std::vector<char> all(kSize + kOptionsSize);
            detail::api->read(kAt, all.data(), kSize);
            detail::api->read(kOptions, all.data() + kSize, kOptionsSize);
            std::ofstream out(detail::ownFile(file), std::ios::binary);
            out.write("BR3SAVE1", 8);
            out.write(all.data(), static_cast<std::streamsize>(all.size()));
            return out.good();
        }
        bool importFrom(const std::string &file) const
        {
            std::ifstream in(detail::ownFile(file), std::ios::binary);
            const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (all.size() != 8 + kSize + kOptionsSize || all.compare(0, 8, "BR3SAVE1") != 0)
                return false;
            detail::change([all] {
                detail::api->write(kAt, all.data() + 8, kSize);
                detail::api->write(kOptions, all.data() + 8 + kSize, kOptionsSize);
                changed();
            });
            return true;
        }

    private:
        static constexpr uint32_t kAt = 0x1F5578, kSize = 0x710, kOptions = 0x1F4BB0, kOptionsSize = 0x48;
        static uint32_t recordAt(Fighter one)
        {
            const int which = static_cast<int>(one);
            return which >= 1 && which <= 14 ? 0x1F5970 + 0x2C * static_cast<uint32_t>(which) : 0;
        }
        static int number(uint32_t at) { return detail::peek<uint16_t>(at); }
        static void changed() { detail::poke<uint32_t>(0x1F5598, 1); }
    };
    inline Saved saved;

    /* ---------------------------------------------------------------- the game as a whole */

    struct Global
    {
        __declspec(property(get = getScreen)) Screen screen;
        __declspec(property(get = getMode)) Mode mode;
        __declspec(property(get = getExtraMode)) ExtraMode extraMode;
        __declspec(property(get = getModFolder)) std::string modFolder; /* your mod's folder, with a separator at the end */
        __declspec(property(get = getGameId)) std::string gameId;       /* "SLUS_202.12" */
        Screen getScreen() const { return static_cast<Screen>(detail::readScreen().screen); }
        Mode getMode() const { return static_cast<Mode>(detail::readScreen().kind); }
        ExtraMode getExtraMode() const { return static_cast<ExtraMode>(detail::readScreen().extra_mode); }
        std::string getModFolder() const { return detail::api->mod_dir; }
        std::string getGameId() const { return detail::api->game_id; }
    };
    inline Global global;

    /* The game's own settings, the ones on its OPTIONS pages: game.options. They are the player's real settings, and the game saves them.
     * Difficulty, attack level, rounds, time, walls and blood count from the next game on. Not in start(): the game loads its own after it. */
    enum class WallRule { Unbreakable = 0, Normal = 1, Weak = 2, None = 3 };
    struct GameOptions
    {
        __declspec(property(get = getDifficulty, put = setDifficulty)) int difficulty;    /* 1 to 8, how strong the computer is */
        __declspec(property(get = getAttackLevel, put = setAttackLevel)) int attackLevel; /* 1 to 8. At a high one everybody has less health */
        __declspec(property(get = getRounds, put = setRounds)) int rounds;                /* 1 to 5, how many somebody has to win */
        __declspec(property(get = getRoundTime, put = setRoundTime)) int roundTime;       /* 20, 40, 60 or 90 seconds, 0 is no limit */
        __declspec(property(get = getWalls, put = setWalls)) WallRule walls;
        __declspec(property(get = getMusicVolume, put = setMusicVolume)) int musicVolume;    /* 0 to 100 */
        __declspec(property(get = getEffectVolume, put = setEffectVolume)) int effectVolume; /* 0 to 100 */
        __declspec(property(get = getStereo, put = setStereo)) bool stereo;
        __declspec(property(get = getVibration, put = setVibration)) bool vibration;
        __declspec(property(get = getAutoSave, put = setAutoSave)) bool autoSave;

        int getDifficulty() const { return read(0x04) + 1; }
        void setDifficulty(int to) const { write(0x04, std::clamp(to, 1, 8) - 1); }
        int getAttackLevel() const { return read(0x30) + 1; }
        void setAttackLevel(int to) const { write(0x30, std::clamp(to, 1, 8) - 1); }
        int getRounds() const { return read(0x32); }
        void setRounds(int to) const { write(0x32, std::clamp(to, 1, 5)); }
        int getRoundTime() const
        {
            constexpr int seconds[]{20, 40, 60, 90, 0};
            return seconds[std::clamp(read(0x34), 0, 4)];
        }
        void setRoundTime(int to) const { write(0x34, to <= 0 ? 4 : to < 30 ? 0 : to < 50 ? 1 : to < 75 ? 2 : 3); }
        WallRule getWalls() const { return static_cast<WallRule>(read(0x38) > 3 ? 0 : read(0x38)); }
        void setWalls(WallRule to) const { write(0x38, static_cast<int>(to)); }
        int getMusicVolume() const { return read(0x0C); }
        void setMusicVolume(int to) const { write(0x0C, std::clamp(to, 0, 100), 0x1C4754); }
        int getEffectVolume() const { return read(0x0A); }
        void setEffectVolume(int to) const { write(0x0A, std::clamp(to, 0, 100), 0x1C47BC); }
        bool getStereo() const { return read(0x06) != 0; }
        void setStereo(bool to) const { write(0x06, to, 0x1C4808); }
        bool getVibration() const { return read(0x46) != 0; }
        void setVibration(bool to) const { write(0x46, to, 0x11F4AC); }
        bool getAutoSave() const { return read(0x1C) != 0; }
        void setAutoSave(bool to) const { write(0x1C, to); }

    private:
        static int read(uint32_t place) { return detail::peek<int16_t>(0x1F4BB0 + place); }
        static void write(uint32_t place, int to, uint32_t function = 0) /* function: puts it into effect */
        {
            if (!detail::ready("game.options"))
                return;
            detail::change([place, to, function] {
                detail::poke<int16_t>(0x1F4BB0 + place, static_cast<int16_t>(to));
                if (function)
                    detail::call(function, {detail::whole(to)});
            });
        }
    };

    struct Game
    {
        const GameOptions options;
        /* How much memory the PS2 has, in MB: 32 in the real one, 256 at most. Only set it in start(). It is for mods with big models; the
         * mod more_memory lets the player choose. If several mods ask, the biggest number counts. */
        __declspec(property(get = getMemory, put = setMemory)) int memory;
        int getMemory() const { return detail::api->game_memory(0); }
        void setMemory(int megabytes) const
        {
            if (detail::starting)
                detail::api->game_memory((std::max)(megabytes, 1));
            else
                detail::api->log("game.memory can only be set in start()");
        }
        __declspec(property(get = getFreeMemory)) float freeMemory; /* how much of it is free now, in MB */
        float getFreeMemory() const { return static_cast<float>(detail::api->free_memory(nullptr)) / 1048576; }

        __declspec(property(get = getFrames)) uint64_t frames; /* counts up all the time, 60 a second */
        uint64_t getFrames() const { return detail::frames; }

        /* A file of the game out of your mod's folder: replaceGFiles("chr/yug/0000.mot", "yugo.mot"). It counts from the next time the
         * game loads it, for most files that is the next fight. */
        void replaceGFiles(const std::string &name, const std::string &path) const
        {
            detail::change([name, path] { detail::worked(detail::api->replace_file(name.c_str(), path.c_str()), "game.replaceGFiles \"" + name + "\""); });
        }
        /* The same with bytes out of your code. */
        void replaceGFiles(const std::string &name, std::vector<uint8_t> data) const
        {
            detail::change([name, data = std::move(data)] {
                detail::worked(!data.empty() && detail::api->replace_file_data(name.c_str(), data.data(), static_cast<uint32_t>(data.size())),
                               "game.replaceGFiles \"" + name + "\"");
            });
        }
        /* The game's own file again. */
        void restoreGFile(const std::string &name) const
        {
            detail::change([name] { detail::api->replace_file(name.c_str(), nullptr), detail::api->replace_file_data(name.c_str(), nullptr, 0); });
        }
        /* The game's own file as it is on the disc. Empty if there is none. */
        std::vector<uint8_t> readGFile(const std::string &name) const
        {
            std::vector<uint8_t> data(detail::api->read_file(name.c_str(), nullptr, 0));
            if (!data.empty() && !detail::api->read_file(name.c_str(), data.data(), static_cast<uint32_t>(data.size())))
                data.clear();
            return data;
        }
        bool hasGFile(const std::string &name) const { return detail::api->read_file(name.c_str(), nullptr, 0) != 0; }

        /* from and to included. It is not the game's own chance, so it changes nothing there. */
        int random(int from, int to) const
        {
            if (to <= from)
                return from;
            uint64_t now = (detail::chance += 0x9E3779B97F4A7C15ull);
            now = (now ^ (now >> 30)) * 0xBF58476D1CE4E5B9ull;
            now = (now ^ (now >> 27)) * 0x94D049BB133111EBull;
            now ^= now >> 31;
            return static_cast<int>(from + static_cast<int64_t>(now % (static_cast<uint64_t>(static_cast<int64_t>(to) - from) + 1)));
        }
        void randomSeed(uint64_t number) const { detail::chance = number; } /* the same number gives the same ones after it */
    };
    inline Game game;

    enum class Video { Activision = 0, Hudson = 1, Opening = 2, Ending = 3 };
    namespace detail
    {
        inline std::atomic<int> nextVideo{-1};
    }
    struct Misc
    {
        /* A movie needs nearly all memory of the PS2, so the game leaves what is on first. After it comes the title screen. */
        void playVideo(Video which) const
        {
            if (detail::ready("misc.playVideo"))
                detail::change([which] {
                    const int screen = detail::peek<uint8_t>(0x1F4218);
                    if (screen < BR3_SCREEN_TITLE || screen == BR3_SCREEN_MAKERS || screen > BR3_SCREEN_GAME || detail::nextVideo >= 0)
                        return;
                    detail::nextVideo = std::clamp(static_cast<int>(which), 0, 3);
                    if (detail::readMatch().state != BR3_MATCH_NONE && screen == BR3_SCREEN_GAME)
                        return detail::call(0x12BBF0, {});
                    if (detail::peek<uint8_t>(0x1F421A) < 0xF0)
                        detail::poke<uint8_t>(0x1F421A, 0xF0);
                });
        }
    };
    inline Misc misc;

    /* Saves what happens to a file; only in start(). record.log(global.modFolder + "log.txt") */
    struct Record
    {
        bool log(const std::string &path) const { return open(detail::logFile, path, "record.log"); }             /* what print writes */
        bool buttons(const std::string &path) const { return open(detail::buttonFile, path, "record.buttons"); } /* frame, player, what is held: each change */

    private:
        static bool open(std::ofstream &file, const std::string &path, const char *what)
        {
            std::ofstream fresh;
            if (detail::starting)
                fresh.open(std::filesystem::path(reinterpret_cast<const char8_t *>(path.c_str())));
            const bool good = fresh.is_open();
            if (good)
                file = std::move(fresh);
            return detail::worked(good, std::string(what) + " \"" + path + "\"");
        }
    };
    inline Record record;

    /* The PS2's memory, for everything that has no object. */
    struct Memory
    {
        template <class Value>
        Value read(uint32_t address) const /* read<int>(0x1F54F8). 0 if there is no such address */
        {
            static_assert(std::is_trivially_copyable_v<Value>, "memory.read is for numbers and plain structs, use memory.text for texts");
            Value value{};
            detail::api->read(address, &value, sizeof value);
            return value;
        }
        template <class Value>
        bool write(uint32_t address, Value value) const /* the type counts: write<uint8_t>(address, 1) changes one byte */
        {
            static_assert(std::is_trivially_copyable_v<Value>, "memory.write is for numbers and plain structs");
            return detail::api->write(address, &value, sizeof value) != 0;
        }
        std::string text(uint32_t address, int longest = 127) const
        {
            std::string out;
            char letter = 0;
            while (static_cast<int>(out.size()) < longest && detail::api->read(address + static_cast<uint32_t>(out.size()), &letter, 1) && letter)
                out += letter;
            return out;
        }
    };
    inline Memory memory;

    /* ---------------------------------------------------------------- hooks: your code when the game runs one of its functions */

    class Call
    {
    public:
        explicit Call(br3_call *call) : m_call(call) {}
        Call(const Call &) = delete;
        Call &operator=(const Call &) = delete;

        /* What the game hands to its function, and what the function returns. */
        __declspec(property(get = getArg1, put = setArg1)) int arg1;
        __declspec(property(get = getArg2, put = setArg2)) int arg2;
        __declspec(property(get = getArg3, put = setArg3)) int arg3;
        __declspec(property(get = getArg4, put = setArg4)) int arg4;
        __declspec(property(get = getResult, put = setResult)) int result;
        __declspec(property(get = getDecimalResult, put = setDecimalResult)) float decimalResult; /* for functions that return a float */
        __declspec(property(get = getAddress)) uint32_t address;                                 /* the hooked function */

        /* Number 1 to 8 as it was at the start, also in hooks.after, where arg1 to arg4 may hold something else by then. */
        int firstArg(int number) const { return static_cast<int>(detail::api->call_arg(m_call, number - 1)); }
        /* Its floats, 1 to 8. They are counted for themselves. */
        float decimalArg(int number) const { return detail::api->get_float(m_call, 11 + number); }
        void setDecimalArg(int number, float value) const { detail::api->set_float(m_call, 11 + number, value); }

        /* In hooks.before: the game's function does not run at all. With a number, that is what it returns. */
        void skip() { m_skip = true; }
        void skip(int value) { result = value, m_skip = true; }
        bool skipped() const { return m_skip; }

        /* Any register of the PS2's processor by its number, 64 bits. */
        uint64_t reg(int number) const { return detail::api->get_reg(m_call, number); }
        void setReg(int number, uint64_t value) const { detail::api->set_reg(m_call, number, value); }

        int getArg1() const { return get(BR3_REG_A0); }
        int getArg2() const { return get(BR3_REG_A0 + 1); }
        int getArg3() const { return get(BR3_REG_A0 + 2); }
        int getArg4() const { return get(BR3_REG_A0 + 3); }
        int getResult() const { return get(BR3_REG_V0); }
        float getDecimalResult() const { return detail::api->get_float(m_call, 0); }
        uint32_t getAddress() const { return detail::api->call_address(m_call); }
        void setArg1(int value) const { set(BR3_REG_A0, value); }
        void setArg2(int value) const { set(BR3_REG_A0 + 1, value); }
        void setArg3(int value) const { set(BR3_REG_A0 + 2, value); }
        void setArg4(int value) const { set(BR3_REG_A0 + 3, value); }
        void setResult(int value) const { set(BR3_REG_V0, value); }
        void setDecimalResult(float value) const { detail::api->set_float(m_call, 0, value); }

    private:
        int get(int number) const { return static_cast<int>(reg(number)); }
        void set(int number, int value) const { setReg(number, static_cast<uint64_t>(static_cast<int64_t>(value))); }
        br3_call *m_call;
        bool m_skip = false;
    };

    template <class Run>
    concept HookFunction = std::is_invocable_v<Run &> || std::is_invocable_v<Run &, Call &>;

    /* before and after only in start(). address is where the function starts; run takes nothing or a Call &. */
    class Hooks
    {
    public:
        template <HookFunction Run>
        bool before(uint32_t address, Run run) const { return done(detail::api->hook_before(address, runBefore, keep(std::move(run))), "hooks.before", address); }
        template <HookFunction Run>
        bool after(uint32_t address, Run run) const { return done(detail::api->hook_after(address, runAfter, keep(std::move(run))), "hooks.after", address); }

        /* Runs a function of the game with up to 8 whole numbers, at its next safe moment; done gets what it returned.
         * Only functions that do not wait for something. */
        void call(uint32_t address, std::initializer_list<int64_t> numbers = {}, std::function<void(int)> done = {}) const
        {
            if (!detail::ready("hooks.call"))
                return;
            detail::change([address, given = std::vector<int64_t>(numbers), done = std::move(done)] {
                using Done = std::function<void(int)>;
                std::vector<uint64_t> all(given.begin(), given.end());
                Done *const kept = done ? new Done(done) : nullptr;
                const int good = detail::api->call_game(address, all.data(), static_cast<int>(all.size()), kept ? &answered : nullptr, kept);
                if (!good)
                    delete kept;
                Hooks::done(good, "hooks.call", address);
            });
        }
        /* The functions underneath (br3_mod_api.h), if you ever want them. */
        const br3_mod_api *api() const { return detail::api; }

    private:
        using Hooked = std::function<void(Call &)>;
        static void answered(uint64_t result, void *user)
        {
            const std::function<void(int)> run = std::move(*static_cast<std::function<void(int)> *>(user));
            delete static_cast<std::function<void(int)> *>(user);
            detail::careful("hooks.call", [&] { run(static_cast<int>(result)); });
        }
        static int runBefore(br3_call *raw, void *user)
        {
            Call call(raw);
            detail::careful("a hook", [&] { (*static_cast<Hooked *>(user))(call); });
            return call.skipped() ? BR3_HOOK_SKIP : BR3_HOOK_CONTINUE;
        }
        static void runAfter(br3_call *raw, void *user)
        {
            Call call(raw);
            detail::careful("a hook", [&] { (*static_cast<Hooked *>(user))(call); });
        }
        template <class Run>
        static Hooked *keep(Run run)
        {
            static std::deque<Hooked> all; /* they stay where they are */
            all.push_back([run = std::move(run)]([[maybe_unused]] Call &call) mutable {
                if constexpr (std::is_invocable_v<Run &, Call &>)
                    run(call);
                else
                    run();
            });
            return &all.back();
        }
        static bool done(int answer, const char *what, uint32_t address)
        {
            std::ostringstream where;
            where << what << " 0x" << std::hex << address;
            return detail::worked(answer, where.str());
        }
    };
    inline Hooks hooks;

    /* ---------------------------------------------------------------- bars and texts of a fight */

    class HudPart
    {
    public:
        explicit constexpr HudPart(int part, int player = -1) : m_part(part), m_player(player) {}
        const HudPart &move(float right, float down) const { return detail::api->hud_move(m_part, m_player, right, down), *this; } /* from where it normally is */
        const HudPart &hide() const { return detail::api->hud_show(m_part, m_player, 0), *this; }
        const HudPart &show() const { return detail::api->hud_show(m_part, m_player, 1), *this; }
        const HudPart &reset() const { return move(0, 0).show(); }

    private:
        int m_part, m_player;
    };

    struct HudSide
    {
        HudPart health, beast, name, rounds, text; /* text: the line at the top, stage and time or PRESS START BUTTON */
        explicit constexpr HudSide(int player)
            : health(BR3_HUD_LIFE, player), beast(BR3_HUD_GAUGE, player), name(BR3_HUD_NAME, player), rounds(BR3_HUD_ROUNDS, player), text(BR3_HUD_TEXT, player)
        {
        }
        void hide() const { health.hide(), beast.hide(), name.hide(), rounds.hide(), text.hide(); }
        void show() const { health.show(), beast.show(), name.show(), rounds.show(), text.show(); }
    };

    struct Hud
    {
        HudPart timer{BR3_HUD_TIMER}, roundCall{BR3_HUD_CALL};
        HudSide player1{0}, player2{1};
        void hide() const { timer.hide(), roundCall.hide(), player1.hide(), player2.hide(); }
        void show() const { timer.show(), roundCall.show(), player1.show(), player2.show(); }
    };
    inline Hud hud;

    /* ---------------------------------------------------------------- camera */

    struct CameraPoint
    {
        Position place, target; /* where it is, and what it looks at */
        float angle = 47.5f;    /* how much you see, in degrees */
        float tilt = 0;         /* leans the picture to one side, in degrees */
    };

    namespace detail
    {
        inline std::atomic<float> cameraDistance{1}, cameraHeight{1}, cameraTilt{0}, cameraAngle{0}; /* angle 0: the game's own */
        inline std::mutex cameraLock;
        inline std::optional<CameraPoint> cameraLook;
        inline std::vector<CameraPoint> cameraPath;
        inline int pathFrames = 0, pathAt = 0;
        inline std::vector<std::function<void(CameraPoint &)>> cameraMove;

        inline CameraPoint pointOf(const br3_camera &from)
        {
            return {fromGame(from.x, from.y, from.z), fromGame(from.to_x, from.to_y, from.to_z), from.angle, from.tilt};
        }
        inline void putPoint(const CameraPoint &from, br3_camera &to)
        {
            to.x = from.place.x * 100, to.y = 0 - from.place.y * 100, to.z = from.place.z * 100;
            to.to_x = from.target.x * 100, to.to_y = 0 - from.target.y * 100, to.to_z = from.target.z * 100;
            to.angle = from.angle, to.tilt = from.tilt;
        }
        inline void resetCamera()
        {
            cameraDistance = 1, cameraHeight = 1, cameraTilt = 0, cameraAngle = 0;
            const std::lock_guard<std::mutex> hold(cameraLock);
            cameraLook.reset(), cameraPath.clear();
        }
        /* Where a path is, 0 to 1. It goes through every point, in a curve. */
        inline CameraPoint onPath(const std::vector<CameraPoint> &all, float how)
        {
            const int last = static_cast<int>(all.size()) - 1;
            const float at = std::clamp(how, 0.0f, 1.0f) * last;
            const int i = std::clamp(static_cast<int>(at), 0, (std::max)(last - 1, 0));
            const float t = at - i;
            const auto one = [&](int n) -> const CameraPoint & { return all[static_cast<size_t>(std::clamp(n, 0, last))]; };
            const auto curve = [&](auto part) {
                const float a = part(one(i - 1)), b = part(one(i)), c = part(one(i + 1)), d = part(one(i + 2));
                return 0.5f * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
            };
            return {{curve([](const CameraPoint &p) { return p.place.x; }), curve([](const CameraPoint &p) { return p.place.y; }), curve([](const CameraPoint &p) { return p.place.z; })},
                    {curve([](const CameraPoint &p) { return p.target.x; }), curve([](const CameraPoint &p) { return p.target.y; }), curve([](const CameraPoint &p) { return p.target.z; })},
                    curve([](const CameraPoint &p) { return p.angle; }), curve([](const CameraPoint &p) { return p.tilt; })};
        }
    }

    /* What you set stays until the match is left. distance, height, tilt and angle count while the camera follows the fight: throws and
     * special moves have a camera of their own. */
    class Camera
    {
    public:
        __declspec(property(get = getDistance, put = setDistance)) float distance; /* 1 is normal, 2 twice as far */
        __declspec(property(get = getHeight, put = setHeight)) float height;       /* 1 is normal */
        __declspec(property(get = getTilt, put = setTilt)) float tilt;             /* leans the picture to one side, in degrees */
        __declspec(property(get = getAngle, put = setAngle)) float angle;          /* how much you see, in degrees. Set 0 for the normal one */
        __declspec(property(get = getPoint)) CameraPoint point;                    /* where it is now and what it looks at */
        __declspec(property(get = getMode)) int mode; /* the game's own: 0 moved with the controller, 1 stands still, 2 a script moves it, 3 follows the fight */

        void shake(int strength = 40) const /* 10 to 40 is a normal hit */
        {
            if (detail::ready("camera.shake"))
                detail::api->camera_shake(strength);
        }
        /* It stands there until the next look or release. */
        void look(const CameraPoint &point) const
        {
            const std::lock_guard<std::mutex> hold(detail::cameraLock);
            detail::cameraLook = point, detail::cameraPath.clear();
        }
        void release() const /* back to the normal camera */
        {
            const std::lock_guard<std::mutex> hold(detail::cameraLock);
            detail::cameraLook.reset(), detail::cameraPath.clear();
        }
        /* It moves through these points in that many frames, then back to normal. */
        void playPath(std::vector<CameraPoint> points, int frames) const
        {
            const std::lock_guard<std::mutex> hold(detail::cameraLock);
            detail::cameraLook.reset();
            detail::cameraPath = std::move(points), detail::pathFrames = (std::max)(frames, 1), detail::pathAt = 0;
        }

        float getDistance() const { return detail::cameraDistance; }
        void setDistance(float value) const { detail::cameraDistance = std::clamp(value, 0.05f, 20.0f); }
        float getHeight() const { return detail::cameraHeight; }
        void setHeight(float value) const { detail::cameraHeight = std::clamp(value, 0.0f, 20.0f); }
        float getTilt() const { return detail::cameraTilt; }
        void setTilt(float value) const { detail::cameraTilt = value; }
        float getAngle() const { return now().angle; }
        void setAngle(float value) const { detail::cameraAngle = value; }
        CameraPoint getPoint() const { return detail::pointOf(now()); }
        int getMode() const { return now().kind; }

    private:
        static br3_camera now()
        {
            br3_camera one{};
            detail::api->get_camera(&one, sizeof one);
            return one;
        }
    };
    inline Camera camera;

    /* ---------------------------------------------------------------- effects and sound */

    /* Things that appear at a place, only in a fight. strength is 0 to 60. */
    namespace detail
    {
        inline std::vector<std::function<bool()>> shining; /* game thread. Each draws itself; false: it is over */
        inline float randomly(float most) { static uint32_t state = 0x2545F491; state ^= state << 13, state ^= state >> 17, state ^= state << 5; return (static_cast<float>(state & 0xFFFF) / 32767.5f - 1) * most; }
        inline float lengthOf(Position a, Position b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
        inline Color faded(Color color, float by) { return {color.red, color.green, color.blue, static_cast<int>(static_cast<float>(color.opacity) * std::clamp(by, 0.0f, 1.0f))}; }
        inline void quad(std::vector<br3_scene_corner> &out, Position a, Position b, Position c, Position d, Color first, Color second) /* a b, and c d on the other side */
        {
            const br3_scene_corner one{a.x, a.y, a.z, first.packed(), 0, 0}, two{b.x, b.y, b.z, first.packed(), 1, 0}, three{c.x, c.y, c.z, second.packed(), 0, 1}, four{d.x, d.y, d.z, second.packed(), 1, 1};
            out.insert(out.end(), {one, two, three, two, four, three});
        }
        /* A line with a width, turned to the camera. */
        inline void band(std::vector<br3_scene_corner> &out, Position a, Position b, float wideA, float wideB, Color first, Color second)
        {
            const Position eye = fromGame(peek<float>(0x1F4520), peek<float>(0x1F4524), peek<float>(0x1F4528));
            const Position way{b.x - a.x, b.y - a.y, b.z - a.z}, look{a.x - eye.x, a.y - eye.y, a.z - eye.z};
            Position side{way.y * look.z - way.z * look.y, way.z * look.x - way.x * look.z, way.x * look.y - way.y * look.x};
            const float length = lengthOf(side, {});
            if (!(length > 0))
                return;
            side = {side.x / length / 2, side.y / length / 2, side.z / length / 2};
            const auto move = [&](Position from, float by) { return Position{from.x + side.x * by, from.y + side.y * by, from.z + side.z * by}; };
            quad(out, move(a, -wideA), move(a, wideA), move(b, -wideB), move(b, wideB), first, second);
        }
        inline void glow(const std::vector<br3_scene_corner> &corners)
        {
            if (!corners.empty())
                api->scene_triangles(corners.data(), static_cast<int>(corners.size()), 0, 1);
        }
        inline void shine()
        {
            if (shining.empty() || !match.running)
                return shining.clear();
            const bool stands = match.paused;
            if (!stands)
                std::erase_if(shining, [](const std::function<bool()> &one) { return !one(); });
        }
    }

    struct Effects
    {
        void spark(Position place, int strength = 30) const { play(BR3_EFFECT_SPARKS, place, strength); }
        void hit(Position place, int strength = 30) const { play(BR3_EFFECT_HIT, place, strength); } /* the flash of a hit */
        void guard(Position place, int strength = 30) const { play(BR3_EFFECT_GUARD, place, strength); }
        void guardBreak(Position place, int strength = 30) const { play(BR3_EFFECT_BREAK, place, strength); }
        void blood(Position place, int strength = 30) const { play(BR3_EFFECT_BLOOD, place, strength); } /* only if it is on in the options */
        void beastFull(const Player &player) const { play(BR3_EFFECT_GAUGE, player.position, 30, {0, 1, 0}, player.id); } /* the flash of a full gauge */
        /* Any other one by its number. direction is where it goes to, player the fighter it belongs to. */
        void play(int number, Position place, int strength = 30, Position direction = {0, 1, 0}, int player = 1) const
        {
            if (!detail::ready("effects"))
                return;
            br3_effect one{};
            one.number = number;
            one.player = player == 2 ? 1 : 0;
            one.x = place.x * 100, one.y = 0 - place.y * 100, one.z = place.z * 100;
            one.dir_x = direction.x, one.dir_y = 0 - direction.y, one.dir_z = direction.z;
            one.strength = strength;
            detail::api->play_effect(&one, sizeof one);
        }
        void stop() const /* all of them */
        {
            if (!detail::ready("effects.stop"))
                return;
            detail::api->stop_effects();
            detail::change([] { detail::shining.clear(); });
        }

        /* These four are drawn by the framework, not by the game. Sizes in meters. */
        /* A round wave that grows on the ground and goes away. */
        void wave(Position place, Color color = colors.white, float size = 1.5f, int frames = 30) const
        {
            start([=, age = 0]() mutable {
                const float is = static_cast<float>(++age) / static_cast<float>((std::max)(frames, 1)), outer = size * (1 - (1 - is) * (1 - is)), inner = outer * (0.55f + 0.4f * is);
                std::vector<br3_scene_corner> out;
                constexpr int kParts = 40;
                for (int i = 0; i < kParts; ++i)
                {
                    const float a = 6.2831853f * static_cast<float>(i) / kParts, b = 6.2831853f * static_cast<float>(i + 1) / kParts;
                    const auto at = [&](float angle, float away) { return Position{place.x + std::cos(angle) * away, place.y, place.z + std::sin(angle) * away}; };
                    detail::quad(out, at(a, inner), at(b, inner), at(a, outer), at(b, outer), detail::faded(color, 0), detail::faded(color, 1 - is));
                }
                detail::glow(out);
                return age < frames;
            });
        }
        /* A flash between two places. */
        void lightning(Position from, Position to, Color color = {170, 200, 255}, int frames = 20, float width = 0.06f) const
        {
            start([=, age = 0, way = std::vector<Position>()]() mutable {
                constexpr int kParts = 12;
                if (age++ % 3 == 0) /* another way all the time */
                {
                    const float reach = detail::lengthOf(from, to) * 0.07f;
                    way.clear();
                    for (int i = 0; i <= kParts; ++i)
                    {
                        const float is = static_cast<float>(i) / kParts, off = i && i < kParts ? reach : 0;
                        way.push_back({from.x + (to.x - from.x) * is + detail::randomly(off), from.y + (to.y - from.y) * is + detail::randomly(off), from.z + (to.z - from.z) * is + detail::randomly(off)});
                    }
                }
                std::vector<br3_scene_corner> out;
                const float left = 1 - static_cast<float>(age) / static_cast<float>((std::max)(frames, 1));
                for (size_t i = 0; i + 1 < way.size(); ++i)
                {
                    detail::band(out, way[i], way[i + 1], width * 3, width * 3, detail::faded(color, left * 0.5f), detail::faded(color, left * 0.5f));
                    detail::band(out, way[i], way[i + 1], width, width, detail::faded(colors.white, left), detail::faded(colors.white, left));
                }
                detail::glow(out);
                return age < frames;
            });
        }
        /* A glow that a part of the body leaves behind: 10 and 14 are the hands, 17 and 20 the feet. */
        void trail(const Player &player, int bone, Color color = {255, 200, 90}, int frames = 60, float size = 0.12f) const
        {
            start([=, who = player.id - 1, age = 0, way = std::deque<Position>()]() mutable {
                if (++age <= frames)
                    way.push_front(match.players[who].bone(bone));
                if (way.size() > 14 || (age > frames && !way.empty()))
                    way.pop_back();
                std::vector<br3_scene_corner> out;
                for (size_t i = 0; i + 1 < way.size(); ++i)
                {
                    const float a = 1 - static_cast<float>(i) / static_cast<float>(way.size()), b = 1 - static_cast<float>(i + 1) / static_cast<float>(way.size());
                    detail::band(out, way[i], way[i + 1], size * a, size * b, detail::faded(color, a), detail::faded(color, b));
                }
                detail::glow(out);
                return age <= frames || !way.empty();
            });
        }
        /* Small glowing dots that fly apart and fall down. speed is meters in a second. */
        void particles(Position place, Color color = {255, 160, 60}, int count = 30, float speed = 3, int frames = 45, float size = 0.04f) const
        {
            struct Dot { Position at, way; };
            std::vector<Dot> dots;
            for (int i = 0; i < std::clamp(count, 1, 300); ++i)
                dots.push_back({place, {detail::randomly(speed) / 60, std::abs(detail::randomly(speed)) / 60, detail::randomly(speed) / 60}});
            start([=, age = 0]() mutable {
                std::vector<br3_scene_corner> out;
                const float left = 1 - static_cast<float>(++age) / static_cast<float>((std::max)(frames, 1));
                for (Dot &one : dots)
                {
                    const Position before = one.at;
                    one.way.y -= 9.8f / 3600;
                    one.at = {one.at.x + one.way.x, one.at.y + one.way.y, one.at.z + one.way.z};
                    const Position tail{before.x - one.way.x, before.y - one.way.y, before.z - one.way.z};
                    detail::band(out, one.at, tail, size, size * 0.4f, detail::faded(color, left), detail::faded(color, left * 0.3f));
                }
                detail::glow(out);
                return age < frames;
            });
        }

    private:
        static void start(std::function<bool()> one)
        {
            if (detail::ready("effects"))
                detail::change([one = std::move(one)] {
                    if (detail::shining.size() < 100)
                        detail::shining.push_back(one);
                });
        }
    };
    inline Effects effects;

    namespace detail
    {
        inline constexpr uint32_t kMusicVolume = 0x1C4754, kEffectVolume = 0x1C47BC;
        inline std::atomic<int> musicVolume{-1}, effectVolume{-1};
        inline int volumeOr(int own, uint32_t option) { return own >= 0 ? own : peek<int16_t>(option); }
        /* In start() it is only kept: the game asks for its volume often enough, and gets this one then. */
        inline void setVolume(std::atomic<int> &to, int percent, uint32_t function)
        {
            to = std::clamp(percent, -1, 100);
            if (!starting)
                call(function, {whole(to)});
        }
    }

    struct Music
    {
        void play(int number) const { detail::ready("sound.music.play") && detail::api->play_music(number); }
        void stop() const { detail::ready("sound.music.stop") && detail::api->stop_music(0); }
        void fade() const { detail::ready("sound.music.fade") && detail::api->stop_music(1); }
        void pause() const { detail::ready("sound.music.pause") && detail::api->hold_music(1); }
        void resume() const { detail::ready("sound.music.resume") && detail::api->hold_music(0); }
        /* In percent; below 0 is what the player set in the options. */
        __declspec(property(get = getVolume, put = setVolume)) int volume;
        int getVolume() const { return detail::volumeOr(detail::musicVolume, 0x1F4BBC); }
        void setVolume(int percent) const { detail::setVolume(detail::musicVolume, percent, detail::kMusicVolume); }
    };

    struct SoundEffects
    {
        void play(int number) const { detail::ready("sound.effects.play") && detail::api->play_sound(number); } /* only sounds that are loaded play */
        void stop(int number = -1) const { detail::ready("sound.effects.stop") && detail::api->stop_sound(number); } /* below 0 stops all */
        __declspec(property(get = getVolume, put = setVolume)) int volume; /* as for the music */
        int getVolume() const { return detail::volumeOr(detail::effectVolume, 0x1F4BBA); }
        void setVolume(int percent) const { detail::setVolume(detail::effectVolume, percent, detail::kEffectVolume); }
    };

    /* On everything, like in some stages. kind is 0 to 9, strength 0 to 127. */
    struct Echo
    {
        void start(int kind, int strength) const
        {
            if (detail::ready("sound.echo.start"))
                detail::call(0x1C4878, {detail::whole(std::clamp(kind, 0, 9)), detail::whole(std::clamp(strength, 0, 127)), 0, 0});
        }
        void stop() const
        {
            if (detail::ready("sound.echo.stop"))
                detail::call(0x1C484C, {});
        }
    };

    /* A sound of your own, see sound.load. It is as loud as EFFECTS is in the options, times volume (0 to 1). */
    class OwnSound
    {
    public:
        OwnSound() = default;
        explicit OwnSound(int number) : m_number(number) {}
        explicit operator bool() const { return m_number != 0; }
        void play(float volume = 1.0f, bool again = false) const { m_number && detail::ready("play of a sound") && detail::api->play_own_sound(m_number, volume, again); } /* again: until stop() */
        void stop() const { m_number && detail::ready("stop of a sound") && detail::api->stop_own_sound(m_number); }

    private:
        int m_number = 0;
    };

    struct Sound
    {
        Music music;
        SoundEffects effects;
        Echo echo;
        /* A .wav, .ogg, .mp3 or .flac of the mod's folder. Best in start(): static OwnSound laugh; laugh = sound.load("laugh.wav"); */
        OwnSound load(const std::string &file) const { return OwnSound(detail::api->load_sound(file.c_str())); }
    };
    inline Sound sound;

    /* For events.sound: change number, or set skip and nothing is heard. */
    struct SoundCall
    {
        SoundKind kind;
        int number;
        bool skip = false;
    };

    /* ---------------------------------------------------------------- controllers */

    namespace detail
    {
        inline std::atomic<uint32_t> pressesNext[2];
    }

    /* 0 is the middle of a stick, -1 and 1 the ends. Right and down are above 0. */
    class Controller
    {
    public:
        explicit constexpr Controller(int first, int last) : m_first(first), m_last(last) {}
        bool held(Button button) const { return (now().held & bit(button)) != 0; }
        bool pressed(Button button) const { return (now().pressed & bit(button)) != 0; }   /* in this frame */
        bool released(Button button) const { return (now().released & bit(button)) != 0; } /* in this frame */
        bool repeated(Button button) const /* like pressed, and again and again while it is held, as in menus */
        {
            uint32_t all = 0;
            for (int i = m_first; i <= m_last; ++i)
                all |= detail::peek<uint16_t>(at(i) + 0x10);
            return (all & bit(button)) != 0;
        }
        /* strength is 0 to 255. Does nothing if vibration is off in the game's options. */
        void vibrate(int frames = 20, int strength = 200) const
        {
            if (!detail::ready("vibrate") || !(detail::peek<uint32_t>(0x20C474) & 1))
                return;
            for (int i = m_first; i <= m_last; ++i)
            {
                const int16_t time = static_cast<int16_t>(std::clamp(frames, 0, 600));
                detail::poke<uint8_t>(at(i) + 0x1D, static_cast<uint8_t>(std::clamp(strength, 0, 255)));
                detail::poke<int16_t>(at(i) + 0x36, time);
            }
        }
        void press(Button button) const /* as if it was pressed for one frame, the next one */
        {
            for (int i = m_first; i <= m_last; ++i)
                detail::pressesNext[i] |= bit(button);
        }
        __declspec(property(get = getLeftStickX)) float leftStickX;
        __declspec(property(get = getLeftStickY)) float leftStickY;
        __declspec(property(get = getRightStickX)) float rightStickX;
        __declspec(property(get = getRightStickY)) float rightStickY;
        float getLeftStickX() const { return now().left_x; }
        float getLeftStickY() const { return now().left_y; }
        float getRightStickX() const { return now().right_x; }
        float getRightStickY() const { return now().right_y; }

    private:
        static uint32_t bit(Button button) { return static_cast<uint32_t>(button); }
        static uint32_t at(int player) { return 0x1F4C30 + 0x40 * static_cast<uint32_t>(player); }
        br3_pad now() const
        {
            br3_pad all{};
            for (int i = m_first; i <= m_last; ++i)
            {
                br3_pad one{};
                detail::api->get_pad(i, &one, sizeof one);
                all.held |= one.held, all.pressed |= one.pressed, all.released |= one.released;
                const auto further = [](float &a, float b) { a = std::fabs(b) > std::fabs(a) ? b : a; };
                further(all.left_x, one.left_x), further(all.left_y, one.left_y), further(all.right_x, one.right_x), further(all.right_y, one.right_y);
            }
            return all;
        }
        int m_first, m_last;
    };

    struct Controllers
    {
        Controller players[2]{Controller(0, 0), Controller(1, 1)};
        Controller any{0, 1}; /* both as one */
    };
    inline Controllers controllers;

    /* For events.controllerRead: the game takes what you leave in it. */
    struct ControllerInput
    {
        int player; /* 1 or 2 */
        float leftStickX, leftStickY, rightStickX, rightStickY;
        uint32_t buttons; /* the bits of Button */
        bool held(Button button) const { return (buttons & static_cast<uint32_t>(button)) != 0; }
        void press(Button button) { buttons |= static_cast<uint32_t>(button); }
        void release(Button button) { buttons &= ~static_cast<uint32_t>(button); }
        void block() { buttons = 0, leftStickX = leftStickY = rightStickX = rightStickY = 0; } /* nothing gets through */
    };

    /* ---------------------------------------------------------------- events */

    /* For events.hit and events.guard, if you want to know more than who and how much. */
    struct Hit
    {
        Player &attacker, &victim;
        int damage;  /* you can change it */
        int attack;  /* number of the attack */
        int combo;   /* hits in a row, 1 for the first */
        bool guarded;
    };

    /* For events.wallHit. */
    struct WallHit
    {
        int wall;    /* its number for stage.walls */
        int damage;  /* you can change it */
        bool strong; /* a hard hit, or somebody flies into it */
    };

    struct GameFile
    {
        std::string name; /* in small letters, with / */
        uint32_t address; /* where it is in the game's memory now. You can change it there */
        uint32_t size;    /* in bytes, 0 if it is not known */
        bool replaced;    /* it came from a mod */
    };

    namespace detail
    {
        inline std::vector<std::function<void(Hit &)>> hit, guard;
        inline std::vector<std::function<void(Player &, int &, bool)>> damage;
        inline std::vector<std::function<void(Player &)>> knockOut, beastChange;
        inline std::vector<std::function<void(int)>> wallBreak;
        inline std::vector<std::function<void(WallHit &)>> wallHit;
        inline std::vector<std::function<void(Player &, Player &)>> throwStart;
        inline std::vector<std::function<void(Player &, int)>> attackStart, actionChange;
        inline std::vector<std::function<void(Player &, Button)>> buttonPressed;
        inline std::vector<std::function<void(SoundCall &)>> sounds;
        inline std::vector<std::function<void(GameFile &)>> fileLoaded;
        inline std::vector<std::function<void(ControllerInput &)>> controllerRead;
    }

    /* Only in start(). Each can be used several times. */
    struct Events
    {
        using Function = detail::Function;
        void everyFrame(Function run) const { detail::add(detail::everyFrame, std::move(run), "everyFrame"); }       /* 60 times a second */
        void screenChange(Function run) const { detail::add(detail::screenChange, std::move(run), "screenChange"); } /* global.screen or global.mode */
        void draw(Function run) const { detail::add(detail::draw, std::move(run), "draw"); }                         /* use draw in it */
        void settings(Function run) const { detail::add(detail::settings, std::move(run), "settings"); }             /* F2 > Mods; use ui in it */
        void drawInPicture(Function run) const { detail::add(detail::drawInPicture, std::move(run), "drawInPicture"); } /* in the game's own picture; use picture in it */
        void closing(Function run) const { detail::add(detail::closing, std::move(run), "closing"); }                /* the game closes normally */
        /* match and rounds */
        void matchStart(Function run) const { detail::add(detail::matchStart, std::move(run), "matchStart"); } /* a fight has loaded */
        void roundIntro(Function run) const { detail::add(detail::roundIntro, std::move(run), "roundIntro"); } /* "ROUND 1" */
        void roundStart(Function run) const { detail::add(detail::roundStart, std::move(run), "roundStart"); } /* "FIGHT" */
        void roundEnd(Function run) const { detail::add(detail::roundEnd, std::move(run), "roundEnd"); }       /* knock-out or time up */
        void matchEnd(Function run) const { detail::add(detail::matchEnd, std::move(run), "matchEnd"); }       /* somebody has won */
        void matchLeft(Function run) const { detail::add(detail::matchLeft, std::move(run), "matchLeft"); }    /* the fight is gone */
        void paused(Function run) const { detail::add(detail::paused, std::move(run), "paused"); }
        void resumed(Function run) const { detail::add(detail::resumed, std::move(run), "resumed"); }

        /* fighting */
        /* A punch, kick or weapon hits, no throw: [](Player &attacker, Player &victim, int damage) or [](Hit &hit). With int &damage or
         * hit.damage you can change it. */
        template <class Run>
        void hit(Run run) const { detail::add(detail::hit, asHit(std::move(run)), "hit"); }
        /* The same when it was guarded: [](Player &attacker, Player &victim) or [](Hit &hit). */
        template <class Run>
        void guard(Run run) const { detail::add(detail::guard, asHit(std::move(run)), "guard"); }
        /* Somebody is about to lose health, whatever it is from: [](Player &victim, int &damage). 0 takes nothing. A third value,
         * bool guarded, says if it came through a guard. */
        template <class Run>
        void damage(Run run) const
        {
            detail::add(detail::damage, std::function<void(Player &, int &, bool)>([run = std::move(run)](Player &victim, int &amount, [[maybe_unused]] bool guarded) mutable {
                if constexpr (std::is_invocable_v<Run &, Player &, int &, bool>)
                    run(victim, amount, guarded);
                else
                    run(victim, amount);
            }), "damage");
        }
        void knockOut(std::function<void(Player &)> run) const { detail::add(detail::knockOut, std::move(run), "knockOut"); }
        void throwStart(std::function<void(Player &attacker, Player &victim)> run) const { detail::add(detail::throwStart, std::move(run), "throwStart"); }
        void beastChange(std::function<void(Player &)> run) const { detail::add(detail::beastChange, std::move(run), "beastChange"); } /* player.isBeast is the new form */
        void attackStart(std::function<void(Player &, int attack)> run) const { detail::add(detail::attackStart, std::move(run), "attackStart"); }
        void actionChange(std::function<void(Player &, int animation)> run) const { detail::add(detail::actionChange, std::move(run), "actionChange"); }
        void buttonPressed(std::function<void(Player &, Button)> run) const { detail::add(detail::buttonPressed, std::move(run), "buttonPressed"); } /* in a fight */

        /* The rest of the game */
        /* [](int number) for each effect and music that begins, or [](SoundCall &call) for all of it, to change or silence it. */
        template <class Run>
        void sound(Run run) const
        {
            detail::add(detail::sounds, std::function<void(SoundCall &)>([run = std::move(run)](SoundCall &call) mutable {
                if constexpr (std::is_invocable_v<Run &, SoundCall &>)
                    run(call);
                else if (call.kind == SoundKind::Effect || call.kind == SoundKind::Music)
                    run(call.number);
            }), "sound");
        }
        void fileLoaded(std::function<void(GameFile &)> run) const { detail::add(detail::fileLoaded, std::move(run), "fileLoaded"); }
        void controllerRead(std::function<void(ControllerInput &)> run) const { detail::add(detail::controllerRead, std::move(run), "controllerRead"); }
        /* For every frame of a fight, after camera.distance and the rest: [](CameraPoint &point). You see what you make of it. */
        /* One of the game's own special moves was put in: the number is for startAttack. */
        void specialMove(std::function<void(Player &, int)> run) const { detail::add(detail::specialMove, std::move(run), "specialMove"); }
        void wallHit(std::function<void(WallHit &)> run) const { detail::add(detail::wallHit, std::move(run), "wallHit"); } /* somebody is pushed or thrown against one */
        void wallBreak(std::function<void(int)> run) const { detail::add(detail::wallBreak, std::move(run), "wallBreak"); } /* its number for stage.walls */
        void cameraMove(std::function<void(CameraPoint &)> run) const { detail::add(detail::cameraMove, std::move(run), "cameraMove"); }

    private:
        template <class Run>
        static std::function<void(Hit &)> asHit(Run run)
        {
            return [run = std::move(run)](Hit &one) mutable {
                if constexpr (std::is_invocable_v<Run &, Hit &>)
                    run(one);
                else if constexpr (std::is_invocable_v<Run &, Player &, Player &, int &>)
                    run(one.attacker, one.victim, one.damage);
                else
                    run(one.attacker, one.victim);
            };
        }
    };
    inline Events events;

    /* ---------------------------------------------------------------- drawing */

    /* Over the game, in events.draw. In the window's pixels, from the top left. */
    class Draw
    {
    public:
        __declspec(property(get = getWidth)) float width;
        __declspec(property(get = getHeight)) float height;
        void text(float x, float y, const std::string &text, Color color = {}, float size = 0) const { detail::api->draw_text(x, y, color.packed(), size, text.c_str()); }
        void box(float x, float y, float width, float height, Color color = {}) const { detail::api->draw_rect(x, y, width, height, color.packed(), 0); }
        void outline(float x, float y, float width, float height, Color color = {}, float thickness = 1) const { detail::api->draw_rect(x, y, width, height, color.packed(), thickness); }
        void line(float x1, float y1, float x2, float y2, Color color = {}, float thickness = 1) const { detail::api->draw_line(x1, y1, x2, y2, color.packed(), thickness); }

        float getWidth() const { return size().first; }
        float getHeight() const { return size().second; }

    private:
        static std::pair<float, float> size()
        {
            std::pair<float, float> size{0.0f, 0.0f};
            detail::api->screen_size(&size.first, &size.second);
            return size;
        }
    };
    inline Draw draw;

    /* Settings, in events.settings. Two items with the same label: "Size##1", "Size##2". */
    /* The mouse over the game's picture, not over a window. */
    struct Mouse
    {
        bool onPicture = false, left = false, right = false, middle = false; /* buttons that are held */
        float movedX = 0, movedY = 0, wheel = 0;                             /* since the last picture, in points */
    };

    struct Ui
    {
        /* Only in events.draw. */
        __declspec(property(get = getMouse)) Mouse mouse;
        Mouse getMouse() const
        {
            Mouse now;
            const int buttons = detail::api->mouse(&now.movedX, &now.movedY, &now.wheel);
            now.onPicture = (buttons & 8) != 0, now.left = (buttons & 1) != 0, now.right = (buttons & 2) != 0, now.middle = (buttons & 4) != 0;
            return now;
        }
        void text(const std::string &text) const { detail::api->ui_text(text.c_str()); }
        bool button(const std::string &label) const { return detail::api->ui_button(label.c_str()) != 0; } /* true when clicked */
        bool checkbox(const std::string &label, bool &value) const                                         /* these: true when changed */
        {
            int now = value;
            const bool changed = detail::api->ui_checkbox(label.c_str(), &now) != 0;
            value = now != 0;
            return changed;
        }
        bool slider(const std::string &label, int &value, int least, int most) const { return detail::api->ui_slider_int(label.c_str(), &value, least, most) != 0; }
        bool slider(const std::string &label, float &value, float least, float most) const { return detail::api->ui_slider_float(label.c_str(), &value, least, most) != 0; }
        /* A box to type in. */
        bool textBox(const std::string &label, std::string &value) const
        {
            char now[256]{};
            value.copy(now, sizeof now - 1);
            const bool changed = detail::api->ui_text_box(label.c_str(), now, sizeof now) != 0;
            if (changed)
                value = now;
            return changed;
        }
        /* A window that the player can move, only in events.draw. Your function fills it. The mouse works in it while the window of the game is in front. */
        void panel(const std::string &title, float x, float y, std::function<void()> fill) const
        {
            detail::api->ui_panel(title.c_str(), x, y, [](void *user) { detail::careful("ui.panel", [&] { (*static_cast<std::function<void()> *>(user))(); }); }, &fill);
        }
        void sameLine() const { detail::api->ui_same_line(); } /* the next item goes beside the last one */
        /* A list that opens. value is the number of the chosen name, from 0. True when changed. */
        bool dropdown(const std::string &label, int &value, const std::vector<std::string> &names) const
        {
            const auto all = pointers(names);
            return detail::api->ui_dropdown(label.c_str(), all.data(), static_cast<int>(all.size()), &value) != 0;
        }
        /* Tabs: value is the one that is open. Then show only what belongs to it. */
        bool tabs(const std::string &id, int &value, const std::vector<std::string> &names) const
        {
            const auto all = pointers(names);
            return detail::api->ui_tabs(id.c_str(), all.data(), static_cast<int>(all.size()), &value) != 0;
        }
        void copy(const std::string &text) const { detail::api->ui_copy(text.c_str()); } /* into the clipboard */

    private:
        static std::vector<const char *> pointers(const std::vector<std::string> &names)
        {
            std::vector<const char *> out;
            for (const std::string &name : names)
                out.push_back(name.c_str());
            return out;
        }
    };
    inline Ui ui;

    /* ---------------------------------------------------------------- what the game calls */

    namespace detail
    {
        struct Drawing /* marks the window's thread until the end of the block */
        {
            bool before = std::exchange(drawing, true);
            Drawing() = default;
            Drawing(const Drawing &) = delete;
            Drawing &operator=(const Drawing &) = delete;
            ~Drawing() { drawing = before; }
        };

        /* The replay at the end of a round is the same round once more: these events do not come twice. */
        inline int lastState = BR3_MATCH_NONE;
        inline bool wonBefore = false;
        inline void onMatch(const br3_match *now, const br3_match *, void *)
        {
            if (now->state == BR3_MATCH_NONE)
            {
                if (lastState != BR3_MATCH_NONE)
                {
                    lastState = BR3_MATCH_NONE, wonBefore = false;
                    timeStands = false, slowness = 1.0f, slowFor = 0, frozen = false, steps = 0;
                    for (int i = 0; i < 2; ++i)
                        own[i] = {}, comboNow[i] = 0, noGuard[i] = false,
                        motionSpeed[i] = 1.0f, motionStands[i] = false, wantsBeast[i] = false, playing[i] = {}, flying[i] = {}, wantsAction[i] = -1, boneSizes[i].clear(), opacity[i] = 255;
                    resetStage();
                    if (match.showBoxes)
                        match.showBoxes = false; /* it would be saved with the game's settings */
                    if (nextFight.step == 2)
                        nextFight.step = 0;
                    resetCamera();
                    run(matchLeft, "events.matchLeft");
                }
                return;
            }
            if (now->replay)
                return;
            const int before = std::exchange(lastState, now->state);
            if (before == BR3_MATCH_NONE)
                run(matchStart, "events.matchStart");
            if (now->state == BR3_MATCH_WAITING && before != BR3_MATCH_WAITING)
                run(roundIntro, "events.roundIntro");
            if (now->state == BR3_MATCH_FIGHTING && before != BR3_MATCH_FIGHTING)
                run(roundStart, "events.roundStart");
            if (now->state != BR3_MATCH_FIGHTING)
                wantsBeast[0] = wantsBeast[1] = false, wantsAction[0] = wantsAction[1] = -1;
            if (now->state == BR3_MATCH_ROUND_OVER && before != BR3_MATCH_ROUND_OVER)
                run(roundEnd, "events.roundEnd");
            if (now->match_winner >= 0 && !std::exchange(wonBefore, true))
                run(matchEnd, "events.matchEnd");
        }

        inline void onScreen(const br3_screen *now, const br3_screen *before, void *)
        {
            if (now->screen != before->screen || now->kind != before->kind)
                run(screenChange, "events.screenChange");
            if (now->paused && !before->paused && match.running)
                run(paused, "events.paused");
            if (!now->paused && before->paused && match.running)
                run(resumed, "events.resumed");
        }

        /* What a fighter does is compared with the picture before. */
        inline void watch(int index)
        {
            static br3_fighter last[2]{};
            static bool there[2]{};
            const br3_fighter now = readFighter(index);
            const br3_match fight = readMatch();
            Player &player = match.players[index];
            if (!now.address || fight.replay)
            {
                there[index] = false;
                return;
            }
            const br3_fighter before = std::exchange(last[index], now);
            if (!std::exchange(there[index], true) || before.address != now.address)
                return;
            const auto begins = [&](uint32_t bits) { return (now.doing & bits) && !(before.doing & bits); };
            if (now.out && !before.out)
                runAll(knockOut, "events.knockOut", player);
            if ((now.form != 0) != (before.form != 0))
                runAll(beastChange, "events.beastChange", player);
            if (begins(BR3_DOING_THROW))
                runAll(throwStart, "events.throwStart", player, match.players[1 - index]);
            if (now.animation != before.animation)
                runAll(actionChange, "events.actionChange", player, now.animation);
            if (begins(BR3_DOING_ATTACK) || ((now.doing & BR3_DOING_ATTACK) && now.attack != before.attack))
                runAll(attackStart, "events.attackStart", player, now.attack);
            br3_pad pad{};
            if (!buttonPressed.empty() && api->get_pad(index, &pad, sizeof pad))
                for (uint32_t bit = 1; bit < 0x10000; bit <<= 1)
                    if (pad.pressed & bit)
                        runAll(buttonPressed, "events.buttonPressed", player, static_cast<Button>(bit));
        }

        /* Slow motion: the fight stands still in some of the pictures. */
        inline void slowDown()
        {
            static float due = 0;
            const float speed = slowness;
            if (frozen && !readScreen().paused && readMatch().state != BR3_MATCH_NONE)
            {
                if (steps > 0)
                    --steps, poke<int16_t>(kStandStill, 0);
                else if (peek<int16_t>(kStandStill) < 2)
                    poke<int16_t>(kStandStill, 2);
                return;
            }
            if (speed >= 1.0f || !slowFor || readScreen().paused || readMatch().state == BR3_MATCH_NONE)
                return;
            if (slowFor > 0 && --slowFor == 0)
            {
                slowness = 1.0f;
                return;
            }
            due += speed;
            if (due >= 1.0f)
                due -= 1.0f;
            else if (peek<int16_t>(kStandStill) < 2)
                poke<int16_t>(kStandStill, 2);
        }

        /* When he leaves the floor, the game's script for falling sets a speed of its own once. So ours is set for some frames. */
        inline void fly(int index)
        {
            Flying &now = flying[index];
            const uint32_t at = now.left > 0 ? readFighter(index).address : 0;
            if (!at)
                return;
            --now.left;
            poke<float>(at + 0x1C0, now.up);
            poke<float>(at + 0x1C4, 0.684f); /* what the game takes for hits */
            poke<int>(at + 0x1C8, 0);
            poke<float>(at + 0x1CC, now.forward);
            poke<float>(at + 0x1D0, 0);
        }

        /* A motion that play has started: it ends, or he has begun something else. */
        inline void watchMotion(int index)
        {
            Playing &now = playing[index];
            const uint32_t at = now.motion ? bodyPlayer(index) : 0;
            if (!now.motion)
                return;
            if (!at || peek<uint32_t>(at + 0x20) != now.motion)
                now = {};
            else if (peek<float>(at + 0x10) + 1.5f * peek<float>(at + 0x14) >= peek<float>(now.motion + 0x0C))
            {
                if (!now.loop)
                    goBack(index);
                else if (!(peek<uint32_t>(at) & 8))
                    poke<float>(at + 0x10, 1.0f / 60);
            }
        }

        inline void recordButtons()
        {
            static uint32_t last[2]{};
            for (int i = 0; i < 2 && buttonFile; ++i)
            {
                br3_pad pad{};
                api->get_pad(i, &pad, sizeof pad);
                if (std::exchange(last[i], pad.held) != pad.held)
                    buttonFile << frames << " " << i + 1 << " 0x" << std::hex << pad.held << std::dec << std::endl;
            }
        }

        inline void watchWalls()
        {
            static uint32_t last = 0;
            static std::vector<bool> down;
            const int count = std::clamp(stage.walls.count, 0, 64);
            if (std::exchange(last, stageAt.load()) != last || down.size() != static_cast<size_t>(count))
            {
                down.assign(static_cast<size_t>(count), false);
                for (int i = 0; i < count; ++i)
                    down[static_cast<size_t>(i)] = stage.walls.broken(i);
            }
            for (int i = 0; i < count; ++i)
                if (const bool now = stage.walls.broken(i); down[static_cast<size_t>(i)] != now)
                {
                    down[static_cast<size_t>(i)] = now;
                    if (now && !match.replay)
                        runAll(wallBreak, "events.wallBreak", i);
                }
        }

        /* The game works out light and fog for each model, so ours come right before one is drawn. */
        inline void lightUp()
        {
            const std::lock_guard<std::mutex> hold(stageLock);
            static std::optional<Color> before;
            static float normal[16]{}, ours[16]{};
            if (lightColor || before)
            {
                const Color now = lightColor.value_or(Color{});
                const float by[4] = {now.red / 255.0f, now.green / 255.0f, now.blue / 255.0f, 1};
                for (uint32_t i = 0; i < 16; ++i) /* the colors of three lights, and the light from everywhere */
                {
                    const float is = peek<float>(0x1F47A0 + 4 * i);
                    if (!before || is != ours[i])
                        normal[i] = is;
                    ours[i] = normal[i] * by[i % 4];
                    poke<float>(0x1F47A0 + 4 * i, ours[i]);
                }
                before = lightColor;
            }
            if (fogStart || fogFull)
            {
                const float close = fogStart ? *fogStart * 100 : peek<float>(0x1F4828), full = (std::max)(fogFull ? *fogFull * 100 : peek<float>(0x1F482C), close + 1);
                poke<float>(0x1F476C, ((full + close) * -255.0f / (full - close) + 255.0f) * 0.5f); /* as 0x113B3C does it */
                poke<float>(0x1F477C, full * close * 255.0f / (full - close));
            }
        }

        inline void blow()
        {
            const std::lock_guard<std::mutex> hold(stageLock);
            if (windIs)
                for (uint32_t i = 0; i < 9; ++i)
                {
                    const uint32_t to = i ? 0x210530 + 0x10 * i : 0x1F6FA0;
                    poke<float>(to, windIs->x), poke<float>(to + 4, -windIs->y), poke<float>(to + 8, windIs->z);
                }
        }

        /* The places in the game that the parts above need. */
        inline int indexOf(uint32_t fighter)
        {
            for (int i = 0; i < 2; ++i)
                if (fighter && readFighter(i).address == (fighter & 0x1FFFFFFF))
                    return i;
            return -1;
        }
        inline void putBoxes(uint32_t fighter, const AttackHit &hit)
        {
            const uint32_t balls = peek<uint32_t>(peek<uint32_t>(fighter + 0x150) + 0x3C), model = peek<uint32_t>(fighter + 0x110);
            uint32_t slot = 0;
            for (const HitBox &box : hit.boxes)
            {
                while (slot < 20 && !(peek<uint32_t>(balls + 0x40 * slot) & 3))
                    ++slot;
                const int one = boneOf(model, box.bone);
                if (!balls || slot >= 20 || one < 0)
                    return;
                const uint32_t at = balls + 0x40 * slot++, place = peek<uint32_t>(model + 0x1C) + 0x40 * static_cast<uint32_t>(one);
                const float offset[3]{box.offset.x * 100, box.offset.y * -100, box.offset.z * 100}, size = box.size * 100;
                poke<uint32_t>(at, 8), poke<uint32_t>(at + 4, 0x1F41C0), poke<int>(at + 8, box.bone), poke<uint32_t>(at + 0xC, 0);
                for (uint32_t c = 0; c < 3; ++c)
                {
                    poke<float>(at + 0x10 + 4 * c, offset[c]);
                    float now = peek<float>(place + 0x30 + 4 * c);
                    for (uint32_t r = 0; r < 3; ++r)
                        now += offset[r] * peek<float>(place + 0x10 * r + 4 * c);
                    poke<float>(at + 0x20 + 4 * c, now), poke<float>(at + 0x30 + 4 * c, now);
                }
                poke<float>(at + 0x1C, size), poke<float>(at + 0x2C, size), poke<float>(at + 0x3C, 1);
            }
        }
        /* Every picture: the script of the normal punch waits, and the hits come at their times. */
        inline void runAttack(int index)
        {
            OwnAttack &now = own[index];
            const uint32_t fighter = now.on ? readFighter(index).address : 0;
            if (!fighter || peek<int>(fighter + 0x220) != 0x90)
            {
                now.on = false;
                return;
            }
            const int frame = now.frame++;
            if (!now.attack.hits.empty()) /* the game ends an attack with its motion */
            {
                const Animation &motion = match.players[index].animation;
                const float length = motion.length;
                if (frame < now.attack.frames() && length > 0 && motion.time > length - 0.05f)
                    motion.time = (std::max)(length - 0.05f, 0.0f);
                else if (frame == now.attack.frames())
                    motion.time = length;
            }
            int begin = 0;
            for (size_t i = 0; i < now.next; ++i)
                begin += now.attack.hits[i].windup + now.attack.hits[i].active;
            if (now.next >= now.attack.hits.size() || frame < begin)
                return;
            hitNow[index] = static_cast<int>(now.next);
            const AttackHit &hit = now.attack.hits[now.next++];
            poke<uint32_t>(fighter + 0x134, marksOf(peek<uint32_t>(fighter + 0x134), hit.height, hit.reaction, hit.breaksGuard));
            call(0x131D34, {fighter, 0, whole(hit.damage), whole(hit.strength)});
            const uint64_t times[4]{fighter, 0, whole((std::max)(hit.windup, 0)), whole((std::max)(hit.active, 1))};
            static const AttackHit *waiting[2];
            waiting[index] = &hit;
            api->call_game(0x131EB8, times, 4, [](uint64_t, void *which) {
                const int i = static_cast<int>(reinterpret_cast<intptr_t>(which));
                if (const uint32_t he = own[i].on ? readFighter(i).address : 0)
                    putBoxes(he, *waiting[i]);
            }, reinterpret_cast<void *>(static_cast<intptr_t>(index)));
        }
        inline HitChange *changeFor(uint32_t fighter, int index)
        {
            if (attackChanges.empty() || index < 0)
                return nullptr;
            const auto found = attackChanges.find({peek<int16_t>(fighter + 0x0E), peek<int>(fighter + 0x220) - 0x90});
            if (found == attackChanges.end())
                return nullptr;
            const auto hit = found->second.hits.find((std::max)(hitNow[index], 0));
            return hit == found->second.hits.end() ? nullptr : &hit->second;
        }
        inline void hookAttacks()
        {
            /* While an attack of ours runs, the script of the punch may not set up its own. Our calls come from nowhere. */
            const auto held = [](br3_call *one, int index) { return index >= 0 && own[index].on && (api->get_reg(one, BR3_REG_RA) & 0xFFFFFFFF) != 0; };
            static const auto isHeld = held;
            const auto who = [](br3_call *one) { return static_cast<uint32_t>(api->call_arg(one, 0)) & 0x1FFFFFFF; };
            static const auto whoIs = who;
            api->hook_after(0x131594, [](br3_call *one, void *) {
                const uint32_t fighter = whoIs(one);
                const int i = indexOf(fighter);
                if (i < 0 || !static_cast<uint32_t>(api->get_reg(one, BR3_REG_V0)))
                    return;
                hitNow[i] = -1;
                OwnAttack &now = own[i];
                now.on = now.asked && peek<int>(fighter + 0x220) == 0x90;
                now.asked = false, now.frame = 0, now.next = 0;
            }, nullptr);
            api->hook_before(0x177510, [](br3_call *one, void *) -> int { /* the script asks for the motion of the punch */
                for (int i = 0; i < 2; ++i)
                    if (own[i].on && static_cast<int>(api->call_arg(one, 1)) == 0x90 && (static_cast<uint32_t>(api->call_arg(one, 0)) & 0x1FFFFFFF) == bodyPlayer(i))
                        api->set_reg(one, BR3_REG_A0 + 1, whole(own[i].attack.animation));
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_before(0x131EB8, [](br3_call *one, void *) -> int { /* times */
                const uint32_t fighter = whoIs(one);
                const int i = indexOf(fighter);
                if (isHeld(one, i))
                    return BR3_HOOK_SKIP;
                if (i >= 0 && !own[i].on && static_cast<int>(api->call_arg(one, 2)) >= 0)
                {
                    ++hitNow[i];
                    if (const HitChange *const change = changeFor(fighter, i))
                    {
                        if (change->windup >= 0)
                            api->set_reg(one, BR3_REG_A0 + 2, whole(change->windup));
                        if (change->active >= 0)
                            api->set_reg(one, BR3_REG_A0 + 3, whole(change->active));
                        poke<uint32_t>(fighter + 0x134, marksOf(peek<uint32_t>(fighter + 0x134), change->height, change->reaction, change->breaksGuard));
                        if (change->damage >= 0)
                            poke<int>(fighter + 0x280, change->damage);
                        if (change->strength >= 0)
                            poke<int>(fighter + 0x288, change->strength);
                    }
                }
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_before(0x131D34, [](br3_call *one, void *) -> int { /* power; it may come before or after the times */
                const uint32_t fighter = whoIs(one);
                const int i = indexOf(fighter);
                if (isHeld(one, i))
                    return BR3_HOOK_SKIP;
                if (const HitChange *const change = i >= 0 && !own[i].on ? changeFor(fighter, i) : nullptr; change && !api->call_arg(one, 1))
                {
                    if (change->damage >= 0)
                        api->set_reg(one, BR3_REG_A0 + 2, whole(change->damage));
                    if (change->strength >= 0)
                        api->set_reg(one, BR3_REG_A0 + 3, whole(change->strength));
                }
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            const auto box = [](br3_call *one, void *third) -> int {
                const bool between = third != nullptr;
                const uint32_t fighter = static_cast<uint32_t>(api->call_arg(one, between ? 1 : 0)) & 0x1FFFFFFF;
                const int i = indexOf(fighter);
                if (isHeld(one, i))
                {
                    api->set_reg(one, BR3_REG_V0, whole(-1));
                    return BR3_HOOK_SKIP;
                }
                if (const HitChange *const change = i >= 0 ? changeFor(fighter, i) : nullptr; change && change->boxSize != 1)
                {
                    const uint32_t size = (static_cast<uint32_t>(api->call_arg(one, between ? 4 : 3)) & 0x1FFFFFFF) + 12;
                    poke<float>(size, peek<float>(size) * change->boxSize);
                }
                return BR3_HOOK_CONTINUE;
            };
            static int yes;
            api->hook_before(0x13A20C, box, nullptr);
            api->hook_before(0x13A3A0, box, &yes);
            api->hook_before(0x13AAB4, [](br3_call *one, void *) -> int { /* (attacker, victim, ...): bit 0 is that he guards */
                const uint32_t victim = static_cast<uint32_t>(api->call_arg(one, 1)) & 0x1FFFFFFF;
                if (const int i = indexOf(victim); i >= 0 && noGuard[i])
                    poke<uint32_t>(victim + 0x12C, peek<uint32_t>(victim + 0x12C) & ~1u);
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            for (const uint32_t other : {0x131E88u, 0x131F90u, 0x131FA8u}) /* direction of the push, trails */
                api->hook_before(other, [](br3_call *one, void *) -> int { return isHeld(one, indexOf(whoIs(one))) ? BR3_HOOK_SKIP : BR3_HOOK_CONTINUE; }, nullptr);
        }
        inline void hookParts()
        {
            /* A motion goes on for one picture. Its step is only changed while this runs. */
            static float step[2]{};
            static int changed = -1;
            api->hook_before(0x178E3C, [](br3_call *call, void *) -> int {
                changed = -1;
                for (int i = 0; i < 2; ++i)
                {
                    const float speed = motionStands[i] ? 0.0f : motionSpeed[i].load();
                    if (speed == 1.0f)
                        continue;
                    const uint32_t at = bodyPlayer(i);
                    if (!at || at != (static_cast<uint32_t>(api->call_arg(call, 0)) & 0x1FFFFFFF))
                        continue;
                    changed = i, step[i] = peek<float>(at + 0x14);
                    poke<float>(at + 0x14, step[i] * speed);
                }
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_after(0x178E3C, [](br3_call *call, void *) {
                if (changed >= 0)
                    poke<float>((static_cast<uint32_t>(api->call_arg(call, 0)) & 0x1FFFFFFF) + 0x14, step[changed]);
                changed = -1;
            }, nullptr);
            /* A motion by its number: call_game hands over no floats, so the time for blending comes in here. */
            api->hook_before(0x177510, [](br3_call *call, void *) -> int {
                if (static_cast<uint32_t>(api->call_arg(call, 2)) == kOurs)
                    for (int i = 0; i < 2; ++i)
                        if (bodyPlayer(i) == static_cast<uint32_t>(api->call_arg(call, 0)))
                            api->set_float(call, 12, playing[i].blend);
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_after(0x177510, [](br3_call *call, void *) {
                if (static_cast<uint32_t>(api->call_arg(call, 2)) != kOurs)
                    return;
                for (int i = 0; i < 2; ++i)
                {
                    const uint32_t at = bodyPlayer(i);
                    if (at != static_cast<uint32_t>(api->call_arg(call, 0)) || !std::exchange(playing[i].asked, false))
                        continue;
                    if (static_cast<int>(api->get_reg(call, BR3_REG_V0)) < 0)
                    {
                        api->log(("animation.play: there is no motion " + std::to_string(playing[i].number)).c_str());
                        playing[i] = {};
                    }
                    else
                        playing[i].motion = peek<uint32_t>(at + 0x20);
                }
            }, nullptr);
            api->hook_before(0x145E50, [](br3_call *call, void *) -> int {
                stageAt = static_cast<uint32_t>(api->call_arg(call, 0)) & 0x1FFFFFFF;
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_after(0x145E50, [](br3_call *, void *) { /* it shows and hides the walls itself */
                const std::lock_guard<std::mutex> hold(stageLock);
                for (const auto &[at, part] : stageParts)
                    poke<uint16_t>(at, static_cast<uint16_t>(part.hide ? peek<uint16_t>(at) | 2 : peek<uint16_t>(at) & ~2));
            }, nullptr);
            api->hook_before(0x170688, [](br3_call *call, void *) -> int {
                for (int i = 0; i < 2; ++i)
                    if (!opacity[i])
                        if (const uint32_t fighter = readFighter(i).address; fighter && ((peek<uint32_t>(fighter + 0x110) ^ static_cast<uint32_t>(api->call_arg(call, 0))) & 0x1FFFFFFF) == 0)
                            return BR3_HOOK_SKIP;
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            const auto light = [](br3_call *, void *) -> int { return lightUp(), BR3_HOOK_CONTINUE; };
            api->hook_before(0x101058, light, nullptr);
            api->hook_before(0x101150, light, nullptr);
            api->hook_before(0x1137D4, [](br3_call *call, void *) -> int {
                const std::lock_guard<std::mutex> hold(stageLock);
                if (fogColor)
                    api->set_reg(call, BR3_REG_A0, whole(fogColor->red & 255)), api->set_reg(call, BR3_REG_A0 + 1, whole(fogColor->green & 255)), api->set_reg(call, BR3_REG_A0 + 2, whole(fogColor->blue & 255));
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            /* The bones are worked out: the size of each comes from the pose, which the motions leave alone mostly. */
            api->hook_before(0x136FE0, [](br3_call *call, void *) -> int {
                if (boneSizes[0].empty() && boneSizes[1].empty())
                    return BR3_HOOK_CONTINUE;
                const uint32_t fighter = static_cast<uint32_t>(api->call_arg(call, 0)) & 0x1FFFFFFF;
                if (const int i = indexOf(fighter); i >= 0)
                    for (const auto &[bone, size] : boneSizes[i])
                        sizeBone(peek<uint32_t>(fighter + 0x110), bone, size);
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            if (!wallHit.empty()) /* (stage, damage, kind): for all walls that something touches */
                api->hook_before(0x145AB0, [](br3_call *call, void *) -> int {
                    const uint32_t at = static_cast<uint32_t>(api->call_arg(call, 0));
                    const int kind = static_cast<int>(api->call_arg(call, 2)), count = std::clamp(peek<int>(at + 0x58), 0, 64);
                    const uint32_t walls = peek<uint32_t>(at + 0x5C), shapes = peek<uint32_t>(at + 0x64) ? peek<uint32_t>(peek<uint32_t>(at + 0x64) + 0x3C) : 0;
                    for (int i = 0; shapes && i < count; ++i)
                    {
                        const uint32_t wall = walls + 0x30 * static_cast<uint32_t>(i);
                        /* bit 0: it still shakes from the last one, then only hard hits count */
                        if (peek<int16_t>(wall + 0x0A) < 0 || peek<float>(shapes + 0x40 * static_cast<uint32_t>(i) + 0x1C) == 0 || (kind < 2 && (peek<uint32_t>(wall) & 1)))
                            continue;
                        WallHit one{i, static_cast<int>(api->get_reg(call, BR3_REG_A0 + 1)), kind >= 2};
                        const int before = one.damage;
                        runAll(wallHit, "events.wallHit", one);
                        if (one.damage != before)
                            api->set_reg(call, BR3_REG_A0 + 1, whole(std::clamp(one.damage, 0, 30000)));
                    }
                    return BR3_HOOK_CONTINUE;
                }, nullptr);
            /* misc.playVideo: instead of the title screen the main program goes to the opening movie, and that gets another name. */
            api->hook_before(0x16CF4C, [](br3_call *, void *) -> int {
                if (nextVideo < 0)
                    return BR3_HOOK_CONTINUE;
                poke<uint8_t>(0x1F4218, BR3_SCREEN_OPENING);
                return BR3_HOOK_SKIP;
            }, nullptr);
            api->hook_before(0x1C9D8C, [](br3_call *call, void *) -> int {
                constexpr uint32_t names[]{0x207018, 0x207030, 0x200430, 0x1FDB00};
                if (const int which = nextVideo.exchange(-1); which >= 0)
                    api->set_reg(call, BR3_REG_A0, names[which]), api->set_reg(call, BR3_REG_A0 + 2, 1); /* any button ends it */
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            /* loadFight: when the old fight is gone, the game would go to the select screen or the next opponent. */
            /* special moves */
            api->hook_before(0x1364FC, [](br3_call *call, void *) -> int {
                if (!moves.empty())
                    if (const int i = indexOf(static_cast<uint32_t>(api->call_arg(call, 0))); i >= 0)
                        watchMoves(i, readFighter(i));
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_after(0x133704, [](br3_call *call, void *) {
                const int number = static_cast<int>(api->get_reg(call, BR3_REG_V0));
                if (const int i = number >= 0x90 && !specialMove.empty() && !match.replay ? indexOf(static_cast<uint32_t>(api->call_arg(call, 0))) : -1; i >= 0)
                    runAll(specialMove, "events.specialMove", match.players[i], number - 0x90);
            }, nullptr);
            const auto instead = [](br3_call *, void *) -> int {
                if (nextFight.step != 1)
                    return BR3_HOOK_CONTINUE;
                call(0x12B964, {8});
                return BR3_HOOK_SKIP;
            };
            api->hook_before(0x12B8AC, instead, nullptr);
            api->hook_before(0x12BB34, instead, nullptr);
            api->hook_before(0x12AEDC, [](br3_call *, void *) -> int {
                if (nextFight.step != 1)
                    return BR3_HOOK_CONTINUE;
                nextFight.step = 2;
                poke<int16_t>(0x1F52B8, static_cast<int16_t>(nextFight.stage));
                for (uint32_t i = 0; i < 2; ++i)
                {
                    const uint32_t player = 0x1F5394 + 0x58 * i;
                    const int16_t who = static_cast<int16_t>(nextFight.fighter[i]);
                    if (peek<int16_t>(player + 6) == 2) /* a person plays there */
                        poke<int16_t>(player + 0x0A, who), poke<int16_t>(player + 0x0C, static_cast<int16_t>(nextFight.costume[i]));
                    else
                        poke<int16_t>(0x1F52AE, who);
                }
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_after(0x12AEDC, [](br3_call *, void *) {
                for (int i = 0; i < 2; ++i)
                    setControl(peek<uint32_t>(0x1F54F8 + 4 * static_cast<uint32_t>(i)) & 0x1FFFFFFF, i, controlOf(i));
                nextFight.step = 0;
            }, nullptr);
            api->hook_before(0x136B78, [](br3_call *call, void *) -> int {
                const uint64_t i = api->call_arg(call, 0);
                if (nextFight.step == 2 && i < 2)
                    api->set_reg(call, BR3_REG_A0 + 2, whole(nextFight.fighter[i])), api->set_reg(call, BR3_REG_A0 + 3, whole(nextFight.costume[i]));
                return BR3_HOOK_CONTINUE;
            }, nullptr);
            api->hook_after(0x1364FC, [](br3_call *call, void *) {
                const int i = indexOf(static_cast<uint32_t>(api->call_arg(call, 0)));
                if (i >= 0 && wantsAction[i] < 0 && !attackChanges.empty())
                {
                    const uint32_t he = static_cast<uint32_t>(api->call_arg(call, 0)) & 0x1FFFFFFF;
                    const int chosen = static_cast<int>(api->get_reg(call, BR3_REG_V0));
                    const auto change = attackChanges.find({peek<int16_t>(he + 0x0E), chosen - 0x90});
                    if (change != attackChanges.end() && change->second.removed && chosen != peek<int>(he + 0x220))
                        api->set_reg(call, BR3_REG_V0, whole(peek<int>(he + 0x220)));
                }
                /* The game would go on from its punch into its own strings. */
                if (i >= 0 && wantsAction[i] < 0 && own[i].on && static_cast<int>(api->get_reg(call, BR3_REG_V0)) >= 0x90)
                    api->set_reg(call, BR3_REG_V0, whole(0x90));
                if (i < 0 || wantsAction[i] < 0)
                    return;
                const br3_fighter now = readFighter(i);
                if (now.doing & (BR3_DOING_IS_THROWN | BR3_DOING_IS_HIT | BR3_DOING_LIES | BR3_DOING_CHANGES_FORM))
                    return;
                poke<int>(now.address + 0x220, -1); /* so that the same one can begin again */
                api->set_reg(call, BR3_REG_V0, whole(wantsAction[i].exchange(-1)));
            }, nullptr);
            /* The game decides what he does next. The change into the beast is one of his actions. */
            api->hook_after(0x1364FC, [](br3_call *call, void *) {
                if (!wantsBeast[0] && !wantsBeast[1])
                    return;
                const int i = indexOf(static_cast<uint32_t>(api->call_arg(call, 0)));
                if (i < 0 || !wantsBeast[i])
                    return;
                const br3_fighter now = readFighter(i);
                if (now.form != BR3_FORM_HUMAN)
                    wantsBeast[i] = false;
                else if ((now.doing & 0x11) && !(now.doing & (BR3_DOING_ATTACK | BR3_DOING_THROW | BR3_DOING_IS_THROWN | BR3_DOING_IS_HIT | BR3_DOING_LIES | BR3_DOING_AIR | BR3_DOING_CHANGES_FORM)))
                    api->set_reg(call, BR3_REG_V0, 0xBE), wantsBeast[i] = false;
            }, nullptr);
            /* The game asks for the volume of the options with -1. */
            const auto volume = [](br3_call *call, void *user) -> int {
                const int own = *static_cast<std::atomic<int> *>(user);
                if (own >= 0 && static_cast<int>(api->call_arg(call, 0)) < 0)
                    api->set_reg(call, BR3_REG_A0, static_cast<uint64_t>(own));
                return BR3_HOOK_CONTINUE;
            };
            api->hook_before(kMusicVolume, volume, &musicVolume);
            api->hook_before(kEffectVolume, volume, &effectVolume);
        }

        inline void onFrame(uint64_t, void *)
        {
            ++frames;
            std::vector<Function> now;
            {
                const std::lock_guard<std::mutex> hold(waitingLock);
                now.swap(waiting);
            }
            run(now, "a change from a drawing function");
            if (timeStands)
            {
                const br3_match fight = readMatch();
                if (fight.state != BR3_MATCH_FIGHTING || fight.replay)
                    standsAt = -1;
                else if (standsAt < 0)
                    standsAt = fight.time_left;
                else
                    api->match_set(BR3_MATCH_TIME_LEFT, standsAt);
            }
            slowDown();
            fly(0), fly(1);
            runAttack(0), runAttack(1);
            watchMotion(0), watchMotion(1);
            if (buttonFile.is_open())
                recordButtons();
            watchWalls();
            blow();
            shine();
            watch(0), watch(1);
            run(everyFrame, "events.everyFrame");
        }

        inline void onDraw(void *)
        {
            const Drawing now;
            run(draw, "events.draw");
        }
        inline void onSettings(void *)
        {
            const Drawing now;
            run(settings, "events.settings");
        }

        inline void onHit(br3_hit *from, void *)
        {
            Hit one{match.players[from->attacker], match.players[from->defender], from->damage, from->attack, from->hits, from->guarded != 0};
            if (one.guarded)
                runAll(guard, "events.guard", one);
            else
                runAll(hit, "events.hit", one);
            from->damage = one.damage;
        }

        inline void onDamage(br3_damage *from, void *) { runAll(damage, "events.damage", match.players[from->player], from->damage, from->guarded != 0); }

        inline void onSound(br3_sound *from, void *)
        {
            SoundCall one{static_cast<SoundKind>(from->what), from->number, from->skip != 0};
            runAll(sounds, "events.sound", one);
            from->number = one.number, from->skip = one.skip;
        }

        inline void onFile(const br3_file *from, void *)
        {
            GameFile one{from->name, from->address, from->size, from->replaced != 0};
            runAll(fileLoaded, "events.fileLoaded", one);
        }

        inline void onPad(int player, br3_pad *pad, void *)
        {
            pad->held |= pressesNext[player].exchange(0);
            if (controllerRead.empty())
                return;
            ControllerInput one{player + 1, pad->left_x, pad->left_y, pad->right_x, pad->right_y, pad->held};
            runAll(controllerRead, "events.controllerRead", one);
            pad->held = one.buttons;
            pad->left_x = one.leftStickX, pad->left_y = one.leftStickY, pad->right_x = one.rightStickX, pad->right_y = one.rightStickY;
        }

        inline void onCamera(br3_camera *now, void *)
        {
            std::optional<CameraPoint> wanted;
            {
                const std::lock_guard<std::mutex> hold(cameraLock);
                wanted = cameraLook;
                if (!cameraPath.empty())
                {
                    wanted = onPath(cameraPath, static_cast<float>(pathAt) / pathFrames);
                    if (++pathAt > pathFrames)
                        cameraPath.clear();
                }
            }
            if (wanted)
            {
                putPoint(*wanted, *now);
                now->jump = 1;
            }
            else if (now->kind == 3)
            {
                const float times = cameraDistance;
                now->x = now->to_x + (now->x - now->to_x) * times;
                now->y = (now->to_y + (now->y - now->to_y) * times) * cameraHeight;
                now->z = now->to_z + (now->z - now->to_z) * times;
                now->tilt = cameraTilt;
                if (cameraAngle > 0)
                    now->angle = cameraAngle;
            }
            if (cameraMove.empty())
                return;
            CameraPoint point = pointOf(*now);
            runAll(cameraMove, "events.cameraMove", point);
            putPoint(point, *now);
        }

        inline int begin(const br3_mod_api *table)
        {
            api = table;
            if (table->version < 8)
            {
                table->log("needs a newer version of the game (mod API 8)");
                return 0;
            }
            starting = true;
            try
            {
                ::start();
            }
            catch (const std::exception &problem)
            {
                table->log((std::string("error in start(): ") + problem.what()).c_str());
                return 0;
            }
            starting = false;
            hookParts();
            hookAttacks();
            table->on_match(onMatch, nullptr);
            table->on_frame(onFrame, nullptr);
            table->on_pad(onPad, nullptr);
            table->on_camera(onCamera, nullptr);
            if (!screenChange.empty() || !paused.empty() || !resumed.empty())
                table->on_screen(onScreen, nullptr);
            if (!draw.empty())
                table->on_draw(onDraw, nullptr);
            if (!drawInPicture.empty())
                table->on_picture([](void *) { run(drawInPicture, "events.drawInPicture"); }, nullptr);
            if (!settings.empty())
                table->on_menu(onSettings, nullptr);
            if (!hit.empty() || !guard.empty())
                table->on_hit(onHit, nullptr);
            if (!damage.empty())
                table->on_damage(onDamage, nullptr);
            if (!sounds.empty())
                table->on_sound(onSound, nullptr);
            if (!fileLoaded.empty())
                table->on_file(onFile, nullptr);
            return 1;
        }
    }
}

extern "C" BR3_MOD_EXPORT inline int br3_mod_init(const br3_mod_api *table) { return br3::detail::begin(table); }
extern "C" BR3_MOD_EXPORT inline void br3_mod_shutdown() { br3::detail::run(br3::detail::closing, "events.closing"); }

/* So that you can write match instead of br3::match. */
#ifndef BR3_NO_USING
using namespace br3;
#endif

#endif
