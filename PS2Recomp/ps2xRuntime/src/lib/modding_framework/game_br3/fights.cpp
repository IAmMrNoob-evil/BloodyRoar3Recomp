// Screens, matches, fighters, hits and damage. documentation/game/fights.md, fighter-values.md and hits.md explain them.
#include "places.h"

#include <algorithm>
#include <cstddef>

namespace br3_mods::game
{
    namespace
    {
        // Places in a fighter
        enum : uint32_t
        {
            kFlags = 0x00, kComputer = 0x0A, kPlayer = 0x04, kCharacter = 0x0E, kCostume = 0x10, kForm = 0x12, kRoundsLost = 0x14,
            kOpponent = 0x24,
            kDoing = 0x128, kAllowed = 0x130, kHits = 0x14C, kPlace = 0x180, kAnimation = 0x220, kAttack = 0x234, kDamage = 0x244,
            kDamageStays = 0x248, kLifeMax = 0x254, kNewDamage = 0x258, kGauge = 0x264
        };
        // Places in a round
        enum : uint32_t { kRoundFlags = 0x00, kRoundState = 0x08, kRoundTime = 0x10, kRoundNumber = 0x18 };
        constexpr uint32_t kWinner1 = 0x200, kWinner2 = 0x400, kMatch1 = 0x4000, kMatch2 = 0x8000,
                           kRoundEnded = 0x80 | 0x100 | kWinner1 | kWinner2 | 0x800;
    }

    static bool inside(uint32_t address, uint32_t size) { return address >= 0x100000u && address <= PS2_RAM_SIZE - size && !(address & 3u); }

    // While a fight is loaded, the addresses may still be those of the last one. Then the two do not point at each other.
    uint32_t fighterAddress(int player)
    {
        if (player < 0 || player > 1 || get<int16_t>(kGoingOn) != 3)
            return 0;
        const uint32_t at = get<uint32_t>(kFighters + 4u * static_cast<uint32_t>(player));
        const uint32_t other = get<uint32_t>(kFighters + 4u * static_cast<uint32_t>(1 - player));
        if (!inside(at, 0x900) || !inside(other, 0x900) || !(get<uint32_t>(at + kFlags) & 1u))
            return 0;
        const int character = get<int16_t>(at + kCharacter);
        return get<int16_t>(at + kPlayer) == player && get<uint32_t>(at + kOpponent) == other && character >= 1 &&
                       character <= 14 && get<int32_t>(at + kLifeMax) > 0
                   ? at
                   : 0;
    }

    bool fightIsOn() { return fighterAddress(0) && fighterAddress(1); }

    namespace
    {
        br3_screen g_screenBefore{};
        br3_match g_matchBefore = [] { br3_match none{}; none.winner = none.match_winner = none.time_left = -1; return none; }();

        br3_screen readScreen()
        {
            br3_screen out{};
            out.screen = get<int8_t>(kScreen);
            out.kind = get<int16_t>(kKind);
            const int pause = get<int16_t>(kPause);
            out.paused = pause != 0 && pause != 1;
            out.extra_mode = get<int32_t>(kExtraMode);
            return out;
        }

        uint32_t roundAddress()
        {
            const uint32_t at = get<uint32_t>(kRound);
            const int state = inside(at, 0x40) ? get<int32_t>(at + kRoundState) : -1;
            return state >= 0 && state <= 9 ? at : 0;
        }

        int winnerOf(uint32_t flags, uint32_t one, uint32_t two)
        {
            return !(flags & one) == !(flags & two) ? -1 : flags & one ? 0 : 1;
        }

        br3_match readMatch()
        {
            br3_match out{};
            out.winner = out.match_winner = out.time_left = -1;
            const uint32_t round = roundAddress();
            if (!round || !fighterAddress(0) || !fighterAddress(1))
                return out;
            out.address = round;
            out.state = BR3_MATCH_WAITING;
            out.stage = get<int16_t>(kStage);
            out.rounds_to_win = get<int16_t>(kRoundsToWin);
            out.round = std::max(get<int32_t>(round + kRoundNumber) + 1, 0);
            out.time_left = std::max(get<int32_t>(round + kRoundTime), -1);
            const int replay = get<int16_t>(kReplay);
            out.replay = replay == 3 || replay == 4;
            const uint32_t flags = get<uint32_t>(round + kRoundFlags);
            const int state = get<int32_t>(round + kRoundState);
            if (flags & kRoundEnded)
            {
                out.state = BR3_MATCH_ROUND_OVER;
                out.winner = winnerOf(flags, kWinner1, kWinner2);
                out.match_winner = winnerOf(flags, kMatch1, kMatch2);
            }
            else if (state == 3 || state == 4)
                out.state = BR3_MATCH_FIGHTING;
            return out;
        }

        int getScreen(br3_screen *to, uint32_t size)
        {
            copyOut(readScreen(), to, size);
            return 1;
        }

        int getMatch(br3_match *to, uint32_t size)
        {
            const br3_match now = readMatch();
            copyOut(now, to, size);
            return now.state != BR3_MATCH_NONE;
        }

        int getFighter(int player, br3_fighter *to, uint32_t size)
        {
            br3_fighter out{};
            const uint32_t at = fighterAddress(player);
            if (at)
            {
                out.player = player;
                out.character = get<int16_t>(at + kCharacter);
                out.costume = get<int16_t>(at + kCostume);
                out.computer = get<int16_t>(at + kComputer) != 0;
                out.form = (get<uint16_t>(at + kForm) >> 4) & 0xF;
                out.life_max = get<int32_t>(at + kLifeMax);
                const int damage = get<int32_t>(at + kDamage); // -1 when he was knocked out
                out.out = damage < 0 || (get<uint32_t>(at + kFlags) & 0x10u);
                out.damage = out.out ? out.life_max : std::min(damage, out.life_max);
                out.life = out.life_max - out.damage;
                const int gauge = get<int32_t>(at + kGauge);
                out.gauge = std::max(gauge, 0);
                out.gauge_gone = gauge < 0;
                out.rounds_lost = get<int16_t>(at + kRoundsLost);
                out.animation = get<int32_t>(at + kAnimation);
                out.attack = get<int32_t>(at + kAttack);
                out.doing = get<uint32_t>(at + kDoing);
                out.x = get<float>(at + kPlace);
                out.y = get<float>(at + kPlace + 4);
                out.z = get<float>(at + kPlace + 8);
                out.address = at;
            }
            copyOut(out, to, size);
            return at != 0;
        }

        int setFighter(int player, int value, int number)
        {
            const uint32_t at = fighterAddress(player);
            if (!at)
                return 0;
            const int most = get<int32_t>(at + kLifeMax), damage = get<int32_t>(at + kDamage);
            const bool out = damage < 0 || (get<uint32_t>(at + kFlags) & 0x10u);
            switch (value)
            {
            case BR3_VALUE_LIFE:
                if (out || (number <= 0 && readMatch().state != BR3_MATCH_FIGHTING))
                    return 0;
                if (number <= 0)
                    put<int32_t>(at + kDamage, most + 1); // the game knocks him out itself, in its next picture
                else
                {
                    const int now = most - std::min(number, most);
                    put<int32_t>(at + kDamage, now);
                    put<int32_t>(at + kDamageStays, std::min(get<int32_t>(at + kDamageStays), now));
                }
                return 1;
            case BR3_VALUE_LIFE_MAX:
                if (out)
                    return 0;
                put<int32_t>(at + kLifeMax, std::clamp(number, 1, 100000));
                put<int32_t>(at + kDamage, std::min(damage, std::clamp(number, 1, 100000))); // this alone does not knock him out
                return 1;
            case BR3_VALUE_GAUGE:
                put<int32_t>(at + kGauge, std::clamp(number, 0, BR3_GAUGE_MAX));
                return 1;
            default:
                return 0;
            }
        }

        int setMatch(int value, int number)
        {
            if (value == BR3_MATCH_ROUNDS_TO_WIN)
            {
                put<int16_t>(kRoundsToWin, static_cast<int16_t>(std::clamp(number, 1, 5)));
                return 1;
            }
            const br3_match match = readMatch();
            if (value != BR3_MATCH_TIME_LEFT || match.state == BR3_MATCH_NONE)
                return 0;
            put<int32_t>(match.address + kRoundTime, std::clamp(number, -1, 5999));
            return 1;
        }

        void afterHit(br3_call &call)
        {
            const int how = static_cast<int>(result(call));
            const uint32_t attacker = argument(call, 0), defender = argument(call, 1);
            if (how != 2 && how != 3)
                return;
            br3_hit hit{};
            hit.attacker = attacker == get<uint32_t>(kFighters) ? 0 : 1;
            hit.defender = defender == get<uint32_t>(kFighters) ? 0 : 1;
            hit.guarded = how == 2;
            hit.attack = get<int32_t>(attacker + kAttack);
            hit.hits = get<int16_t>(attacker + kHits);
            // Of a guarded hit the game keeps the damage below 0, so that it is shown in another way.
            const int before = get<int32_t>(defender + kNewDamage);
            const int damage = hit.damage = before < 0 ? -before : before;
            runHit(hit);
            if (hit.damage != damage)
                put<int32_t>(defender + kNewDamage, hit.guarded ? -std::max(hit.damage, 0) : std::max(hit.damage, 0));
        }

        // Before the game takes the new damage off. The tests are its own: when one fails, it takes nothing.
        bool beforeLife(br3_call &call)
        {
            const uint32_t at = argument(call, 0);
            const int fresh = get<int32_t>(at + kNewDamage);
            if (fresh == 0 || get<int32_t>(at + kDamage) < 0 || (get<uint32_t>(at + kAllowed) & 0x810000u) ||
                (get<uint32_t>(at + kFlags) & 9u) != 1u || get<int32_t>(kExtraMode) == 8)
                return true;
            br3_damage damage{};
            damage.player = get<int16_t>(at + kPlayer) != 0;
            damage.guarded = fresh < 0;
            const int before = damage.damage = fresh < 0 ? -fresh : fresh;
            runDamage(damage);
            if (damage.damage != before)
            {
                const int now = std::clamp(damage.damage, 0, 200000);
                put<int32_t>(at + kNewDamage, fresh < 0 ? -now : now);
            }
            return true;
        }
    }

    void watchFights()
    {
        const br3_screen screen = readScreen();
        if (std::memcmp(&screen, &g_screenBefore, sizeof(screen)) != 0)
        {
            const br3_screen before = std::exchange(g_screenBefore, screen);
            runScreen(screen, before);
        }
        const br3_match match = readMatch();
        if (match.state != g_matchBefore.state || match.round != g_matchBefore.round || match.replay != g_matchBefore.replay ||
            match.match_winner != g_matchBefore.match_winner)
        {
            const br3_match before = std::exchange(g_matchBefore, match);
            runMatch(match, before);
        }
    }

    void installFights()
    {
        if (!addHook(kHit, nullptr, &afterHit) || !addHook(kLifeOfPicture, &beforeLife, nullptr))
            addLog("[mods] the functions of the fight were not found");
    }

    void fillFights(br3_mod_api &api)
    {
        api.get_screen = &getScreen;
        api.get_match = &getMatch;
        api.get_fighter = &getFighter;
        api.fighter_set = [](int player, int value, int number) 
        { return onGameThread([=] { return setFighter(player, value, number); }); };
        api.match_set = [](int value, int number) 
        { return onGameThread([=] { return setMatch(value, number); }); };
    }
}
