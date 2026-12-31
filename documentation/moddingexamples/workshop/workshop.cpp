/* Workshop: pick two fighters, watch motions and attacks slowly or frame by frame, change the hits, build attacks of
 * your own, and copy the result as code for your mod.
 * F8 shows and hides the window, in every fight. F9 lets the fight stand still, F10 goes one frame further.
 * In the picture: the left mouse button turns the camera, the right one moves it, the wheel zooms.
 * Build: drop this folder onto BuildMod.cmd. */
#include "br3.h"

#include <windows.h>
#pragma comment(lib, "user32.lib") /* the keyboard */

enum class Play { Nothing, Motion, GameAttack, OwnAttack };

/* The window is drawn by another thread than the game, so what both need is in here. */
struct Shared
{
    std::mutex lock;
    /* from the window to the game */
    bool load = false, start = false, repeat = true, camera = false, guards = false, changed = false;
    int stage = 6, fighter[2]{12, 1}, costume[2]{0, 0};
    Play play = Play::Nothing;
    int number = 0, who = 0;
    float distance = 1.2f, turn = 0, tip = 5, away = 4;
    Position aside;
    Attack own;
    std::map<std::pair<int, int>, AttackChange> changes; /* by fighter and attack */
    /* from the game to the window */
    std::map<std::pair<int, int>, std::vector<HitNow>> seen;
    std::string last = "Nothing has played yet.";
};
static Shared shared;
static std::atomic<bool> shown{false};
static int hits = 0, damage = 0;

static bool pressed(int key, bool &before)
{
    DWORD program = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &program);
    const bool now = program == GetCurrentProcessId() && (GetAsyncKeyState(key) & 0x8000), first = now && !before;
    before = now;
    return first;
}

/* ---- the game's side ---- */

static void look()
{
    const Position a = match.players[0].position, b = match.players[1].position;
    const float turn = shared.turn * 3.14159f / 180, tip = shared.tip * 3.14159f / 180;
    const Position to{(a.x + b.x) / 2 + shared.aside.x, 0.9f + shared.aside.y, (a.z + b.z) / 2 + shared.aside.z};
    camera.look({{to.x + std::sin(turn) * std::cos(tip) * shared.away, to.y + std::sin(tip) * shared.away, to.z + std::cos(turn) * std::cos(tip) * shared.away}, to});
}

static void everyFrame()
{
    static bool f8 = false, f9 = false, f10 = false, looked = false;
    static int wait = 0, time = 0, idle = 0, hit = -1;
    static bool started = false;
    if (pressed(VK_F8, f8))
        shown = !shown;
    if (shown && pressed(VK_F9, f9))
        match.speed.frozen = !match.speed.frozen;
    if (shown && pressed(VK_F10, f10))
        match.speed.frozen = true, match.speed.step();

    const std::lock_guard<std::mutex> hold(shared.lock);
    if (shown && shared.load && match.running && !match.paused)
    {
        shared.load = false, shared.play = Play::Nothing;
        match.speed.frozen = false;
        match.loadFight(shared.stage, static_cast<Fighter>(shared.fighter[0]), shared.costume[0], static_cast<Fighter>(shared.fighter[1]), shared.costume[1], Control::Person, Control::Person);
        return;
    }
    if (std::exchange(shared.changed, false))
        for (const auto &[where, change] : shared.changes)
            fighters.get(static_cast<Fighter>(where.first)).attack(where.second) = change;
    if (!shown || !match.fighting || match.paused)
    {
        match.players[1].canGuard = true;
        if (std::exchange(looked, false))
            camera.release();
        wait = 0;
        return;
    }
    if (shared.camera)
        look(), looked = true;
    else if (std::exchange(looked, false))
        camera.release();

    Player &one = match.players[0], &two = match.players[1];
    two.canGuard = shared.guards;
    if (std::exchange(shared.start, false))
        wait = 90, match.speed.frozen = false;
    if (shared.play == Play::Nothing || match.speed.frozen)
        return;
    if (wait > 0) /* until both stand still */
    {
        if (--wait > 12 && one.animation.number <= 3 && two.animation.number <= 3)
            wait = 12;
        if (wait == 10)
        {
            const Position at = one.position;
            two.position = {at.x + (two.position.x < at.x ? -shared.distance : shared.distance), 0, at.z};
            one.health = one.maxHealth, two.health = two.maxHealth;
        }
        if (wait == 0)
        {
            hits = damage = time = idle = 0, hit = -1, started = false;
            if (shared.play == Play::Motion)
                match.players[shared.who].animation.play(shared.number);
            else if (shared.play == Play::OwnAttack)
                one.startAttack(shared.own);
            else
                one.startAttack(shared.number);
        }
        return;
    }
    ++time;
    const bool on = shared.play == Play::Motion ? match.players[shared.who].animation.motion == shared.number : one.animation.number >= 0x90;
    started = started || on;
    if (shared.play == Play::GameAttack && one.animation.number == shared.number + 0x90)
        if (const HitNow now = one.hitNow; now.number >= 0 && !now.boxes.empty())
        {
            const std::pair<int, int> where{static_cast<int>(one.fighter), shared.number};
            const bool clean = !shared.changes.count(where); /* else it shows what was changed */
            if (now.number != hit && clean)
            {
                auto &all = shared.seen[where];
                if (static_cast<int>(all.size()) <= now.number)
                    all.resize(static_cast<size_t>(now.number) + 1);
                all[static_cast<size_t>(now.number)] = now;
            }
            hit = now.number;
        }
    idle = on ? 0 : idle + 1;
    if (idle < 25 && time < 400)
        return;
    if (shared.play == Play::GameAttack && started)
        shared.seen[{static_cast<int>(one.fighter), shared.number}]; /* seen, even if it has no hits */
    shared.last = !started ? "It did not start." : shared.play == Play::Motion ? "" : std::to_string(hits) + (hits == 1 ? " hit, " : " hits, ") + std::to_string(damage) + " damage";
    if (shared.repeat && started)
        wait = 90;
    else
        shared.play = Play::Nothing;
}

/* ---- the code to copy ---- */

static const std::vector<std::string> heights{"High", "Middle", "Low"}, reactions{"Normal", "Down", "Stagger", "KnockAway", "Launch"};
static const std::vector<std::pair<int, std::string>> parts{{6, "head"}, {10, "one hand"}, {14, "other hand"}, {17, "one foot"}, {20, "other foot"}};

static std::string number(float value)
{
    std::ostringstream text;
    text << std::round(value * 1000) / 1000;
    const std::string done = text.str();
    return done + (done.find('.') == std::string::npos ? "" : "f");
}
static std::string boxCode(const std::string &hit, const HitBox &box)
{
    std::string text = "    " + hit + ".addHitBox(" + std::to_string(box.bone) + ", " + number(box.size);
    if (box.offset.x != 0 || box.offset.y != 0 || box.offset.z != 0)
        text += ", {" + number(box.offset.x) + ", " + number(box.offset.y) + ", " + number(box.offset.z) + "}";
    return text + ");\n";
}
static std::string codeOf(int fighter, int attack, const AttackChange &change)
{
    const std::string name = "attack" + std::to_string(attack);
    std::string text = "    AttackChange &" + name + " = fighters.get(Fighter::" + nameOf(static_cast<Fighter>(fighter)) + ").attack(" + std::to_string(attack) + ");\n";
    if (change.removed)
        text += "    " + name + ".remove();\n";
    for (const auto &[index, hit] : change.hits)
    {
        const auto line = [&](const char *what, const std::string &value) { text += "    " + name + ".hits[" + std::to_string(index) + "]." + what + " = " + value + ";\n"; };
        if (hit.windup >= 0) line("windup", std::to_string(hit.windup));
        if (hit.active >= 0) line("active", std::to_string(hit.active));
        if (hit.damage >= 0) line("damage", std::to_string(hit.damage));
        if (hit.strength >= 0) line("strength", std::to_string(hit.strength));
        if (hit.boxSize != 1) line("boxSize", number(hit.boxSize));
        if (hit.height) line("height", "AttackHeight::" + heights[static_cast<size_t>(*hit.height)]);
        if (hit.reaction) line("reaction", "HitReaction::" + reactions[static_cast<size_t>(*hit.reaction)]);
        if (hit.breaksGuard) line("breaksGuard", *hit.breaksGuard ? "true" : "false");
    }
    return text;
}
static std::string codeOf(int fighter, const Attack &attack, const std::string &command)
{
    std::string text = "    Attack move;\n    move.animation = " + std::to_string(attack.animation) + ";\n    move.recovery = " + std::to_string(attack.recovery) + ";\n";
    for (size_t i = 0; i < attack.hits.size(); ++i)
    {
        const AttackHit &hit = attack.hits[i];
        const std::string name = "hit" + std::to_string(i + 1);
        const auto line = [&](const char *what, const std::string &value) { text += "    " + name + "." + what + " = " + value + ";\n"; };
        text += "\n    AttackHit &" + name + " = move.addHit();\n";
        line("windup", std::to_string(hit.windup)), line("active", std::to_string(hit.active));
        line("damage", std::to_string(hit.damage)), line("strength", std::to_string(hit.strength));
        if (hit.height != AttackHeight::Middle) line("height", "AttackHeight::" + heights[static_cast<size_t>(hit.height)]);
        if (hit.reaction != HitReaction::Normal) line("reaction", "HitReaction::" + reactions[static_cast<size_t>(hit.reaction)]);
        if (hit.breaksGuard) line("breaksGuard", "true");
        for (const HitBox &box : hit.boxes)
            text += boxCode(name, box);
    }
    return text + "\n    fighters.get(Fighter::" + nameOf(static_cast<Fighter>(fighter)) + ").addSpecialMove(\"" + command + "\", [move](Player &player) { player.startAttack(move); });\n";
}

/* ---- the window ---- */

static int page = 0, motion = 144, frame = 0, attack = 0, hitShown = 0, ownHit = 0;
static std::string command = "22P", note;
static Attack own;

static void start(Play what, int which)
{
    shared.play = what, shared.number = which, shared.start = true, note.clear();
}
template <typename T> static bool choose(const std::string &label, T &value, const std::vector<std::string> &names)
{
    int now = static_cast<int>(value);
    const bool changed = ui.dropdown(label, now, names);
    value = static_cast<T>(now);
    return changed;
}
/* A slider for a number that can also stay as the game has it. */
static bool edit(const std::string &label, int &value, int usual, int most)
{
    int now = value < 0 ? usual : value;
    if (!ui.slider(label, now, 0, most))
        return false;
    value = now == usual ? -1 : now;
    return true;
}

static void fightPart()
{
    std::vector<std::string> names;
    for (int i = 1; i <= 14; ++i)
        names.push_back(nameOf(static_cast<Fighter>(i)));
    for (int i = 0; i < 2; ++i)
    {
        int pick = shared.fighter[i] - 1;
        if (ui.dropdown(i ? "Opponent" : "Fighter", pick, names))
            shared.fighter[i] = pick + 1;
        ui.slider(i ? "His costume##other" : "Costume", shared.costume[i], 0, 9);
    }
    ui.slider("Stage", shared.stage, 1, 9);
    if (ui.button("Load the fight"))
        shared.load = true;
    ui.text(" ");
    ui.slider("Distance in meters", shared.distance, 0.4f, 5.0f);
    ui.checkbox("The opponent guards", shared.guards);
    bool boxes = match.showBoxes;
    if (ui.checkbox("Show the hit boxes", boxes))
        match.showBoxes = boxes;
    ui.checkbox("Camera of the workshop", shared.camera);
    if (shared.camera)
    {
        ui.text("Left mouse button: turn. Right: move. Wheel: zoom.");
        if (ui.button("Camera back to the start"))
            shared.turn = 0, shared.tip = 5, shared.away = 4, shared.aside = {};
    }
}

static void motionPart()
{
    ui.dropdown("Who", shared.who, {"the fighter", "the opponent"});
    const Animation &now = match.players[shared.who].animation;
    if (ui.button("<##motion"))
        motion = (std::max)(motion - 1, 0), start(Play::Motion, motion);
    ui.sameLine();
    if (ui.button(">##motion"))
        ++motion, start(Play::Motion, motion);
    ui.sameLine();
    ui.slider("Number##motion", motion, 0, 1000);
    if (ui.button("Play##motion"))
        start(Play::Motion, motion);
    const int length = static_cast<int>(now.length * 60);
    frame = static_cast<int>(now.time * 60);
    if (length > 0 && ui.slider("Frame of " + std::to_string(length), frame, 0, length))
    {
        match.speed.frozen = true;
        now.time = static_cast<float>(frame) / 60;
        match.speed.step(); /* the game makes a new pose only when a frame passes */
    }
}

static void attackPart()
{
    if (ui.button("<##attack"))
        attack = (std::max)(attack - 1, 0), start(Play::GameAttack, attack);
    ui.sameLine();
    if (ui.button(">##attack"))
        ++attack, start(Play::GameAttack, attack);
    ui.sameLine();
    ui.slider("Number##attack", attack, 0, 400);
    if (ui.button("Play##attack"))
        start(Play::GameAttack, attack);
    const int fighter = static_cast<int>(match.players[0].fighter);
    const std::pair<int, int> where{fighter, attack};
    const auto seen = shared.seen.find(where);
    if (seen == shared.seen.end())
        return ui.text("Play it once, then its hits are here.");
    AttackChange change = shared.changes.count(where) ? shared.changes[where] : AttackChange{};
    bool changed = ui.checkbox("No button leads to it any more", change.removed);
    if (seen->second.empty())
        ui.text("It has no hits.");
    else
    {
        std::vector<std::string> names;
        for (size_t i = 0; i < seen->second.size(); ++i)
            names.push_back("hits[" + std::to_string(i) + "]");
        hitShown = std::clamp(hitShown, 0, static_cast<int>(names.size()) - 1);
        ui.dropdown("Hit", hitShown, names);
        const HitNow &usual = seen->second[static_cast<size_t>(hitShown)];
        HitChange hit = change.hits.count(hitShown) ? change.hits[hitShown] : HitChange{};
        bool touched = edit("Frames until it hits", hit.windup, usual.untilHit, 90);
        touched |= edit("Frames in which it hits", hit.active, usual.hitting, 60);
        touched |= edit("Damage", hit.damage, usual.damage, 100);
        touched |= edit("Strength", hit.strength, usual.strength, 80);
        touched |= ui.slider("Size of the boxes", hit.boxSize, 0.1f, 6.0f);
        AttackHeight height = hit.height.value_or(usual.height);
        if (choose("Height", height, heights))
            hit.height = height, touched = true;
        HitReaction reaction = hit.reaction.value_or(usual.reaction);
        if (choose("Reaction", reaction, reactions))
            hit.reaction = reaction, touched = true;
        bool breaks = hit.breaksGuard.value_or(usual.breaksGuard);
        if (ui.checkbox("Breaks the guard", breaks))
            hit.breaksGuard = breaks, touched = true;
        if (touched)
            change.hits[hitShown] = hit, changed = true;
        if (ui.button("Make an attack of my own out of it"))
        {
            own = {};
            own.animation = attack + 144;
            for (const HitNow &one : seen->second)
            {
                AttackHit &to = own.addHit();
                to.windup = one.untilHit, to.active = (std::max)(one.hitting, 1), to.damage = one.damage, to.strength = one.strength;
                to.height = one.height, to.reaction = one.reaction, to.breaksGuard = one.breaksGuard, to.boxes = one.boxes;
            }
            page = 3, note = "Look at the number of the animation: it is the motion that this attack plays.";
        }
    }
    if (ui.button("Everything like the game has it"))
        change = {}, changed = true;
    ui.sameLine();
    if (ui.button("Copy as code##attack"))
        ui.copy(codeOf(fighter, attack, change)), note = "Copied. Put it into start() of your mod.";
    if (changed)
        shared.changes[where] = change, shared.changed = true;
}

static void ownPart()
{
    ui.slider("Number of the motion", own.animation, 0, 1000);
    ui.slider("Frames after the last hit", own.recovery, 0, 120);
    if (ui.button("One more hit"))
        own.addHit().addHitBox(10, 0.3f), ownHit = static_cast<int>(own.hits.size()) - 1;
    if (!own.hits.empty())
    {
        ui.sameLine();
        if (ui.button("Remove the last hit"))
            own.hits.pop_back();
    }
    if (!own.hits.empty())
    {
        std::vector<std::string> names;
        for (size_t i = 0; i < own.hits.size(); ++i)
            names.push_back(std::to_string(i + 1));
        ownHit = std::clamp(ownHit, 0, static_cast<int>(names.size()) - 1);
        ui.dropdown("Hit##own", ownHit, names);
        AttackHit &hit = own.hits[static_cast<size_t>(ownHit)];
        ui.slider("Frames until it hits##own", hit.windup, 0, 90);
        ui.slider("Frames in which it hits##own", hit.active, 1, 60);
        ui.slider("Damage##own", hit.damage, 0, 100);
        ui.slider("Strength##own", hit.strength, 0, 80);
        choose("Height##own", hit.height, heights);
        choose("Reaction##own", hit.reaction, reactions);
        ui.checkbox("Breaks the guard##own", hit.breaksGuard);
        for (size_t i = 0; i < hit.boxes.size(); ++i)
        {
            const std::string end = "##box" + std::to_string(i);
            HitBox &box = hit.boxes[i];
            ui.slider("Bone" + end, box.bone, 0, 60);
            for (const auto &[bone, name] : parts)
                if (bone == box.bone)
                    ui.sameLine(), ui.text(name);
            ui.slider("Size in meters" + end, box.size, 0.05f, 2.0f);
        }
        if (ui.button("One more box"))
            hit.addHitBox(14, 0.3f);
        if (hit.boxes.size() > 1)
        {
            ui.sameLine();
            if (ui.button("Remove the last box"))
                hit.boxes.pop_back();
        }
    }
    if (ui.button("Play##own"))
        shared.own = own, start(Play::OwnAttack, 0);
    ui.textBox("Command", command);
    if (ui.button("Copy as code##own"))
        ui.copy(codeOf(static_cast<int>(match.players[0].fighter), own, command)), note = "Copied. Put it into start() of your mod.";
}

static void window()
{
    if (!shown || !match.running)
        return;
    const std::lock_guard<std::mutex> hold(shared.lock);
    if (const Mouse mouse = ui.mouse; shared.camera && mouse.onPicture)
    {
        if (mouse.left)
            shared.turn = std::remainder(shared.turn - mouse.movedX * 0.4f, 360.0f), shared.tip = std::clamp(shared.tip + mouse.movedY * 0.3f, -10.0f, 85.0f);
        else if (mouse.right)
        {
            const float turn = shared.turn * 3.14159f / 180, meters = shared.away * 0.002f;
            shared.aside.x -= std::cos(turn) * mouse.movedX * meters, shared.aside.z += std::sin(turn) * mouse.movedX * meters, shared.aside.y += mouse.movedY * meters;
        }
        if (mouse.wheel != 0)
            shared.away = std::clamp(shared.away * std::pow(0.88f, mouse.wheel), 0.5f, 15.0f);
    }
    ui.panel("Workshop", 20, 60, [] {
        for (int i = 0; i < 2; ++i)
        {
            const Player &player = match.players[i];
            ui.text(player.name + ": does " + std::to_string(player.animation.number) + ", motion " + std::to_string(player.animation.motion) + ", frame " +
                    std::to_string(static_cast<int>(player.animation.time * 60)) + " of " + std::to_string(static_cast<int>(player.animation.length * 60)));
        }
        bool still = match.speed.frozen;
        if (ui.checkbox("Stands still (F9)", still))
            match.speed.frozen = still;
        ui.sameLine();
        if (ui.button("One frame (F10)"))
            match.speed.frozen = true, match.speed.step();
        ui.sameLine();
        ui.checkbox("Again and again", shared.repeat);
        static float speed = 1;
        if (ui.slider("Speed", speed, 0.05f, 1.0f))
            speed >= 0.99f ? match.speed.stopSlowMotion() : match.speed.slowMotion(speed);
        ui.tabs("pages", page, {"Fight", "Motions", "Attacks", "Your own"});
        if (page == 0)
            fightPart();
        else if (page == 1)
            motionPart();
        else if (page == 2)
            attackPart();
        else
            ownPart();
        ui.text(shared.last);
        if (!note.empty())
            ui.text(note);
    });
}

void start()
{
    own.animation = 144;
    own.addHit().addHitBox(10, 0.3f);
    events.everyFrame(everyFrame);
    events.draw(window);
    events.hit([](Hit &hit) {
        if (hit.attacker.id == 1)
            ++hits, damage += hit.damage;
    });
    pauseMenu.add("WORKSHOP", [] {
        shown = true;
        pauseMenu.close();
    });
}
