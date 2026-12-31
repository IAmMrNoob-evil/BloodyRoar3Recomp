// Drawing inside the game: models on fighters or in the stage, and flat shapes and text in the game's own picture.
//
// Everything is worked out here and becomes one packet for the graphics chip. A mark in the game's own drawing list says where it
// belongs: models come after the fighters and before the health bars, flat things at the very end. When the list comes to the mark,
// the packet is sent. It puts back every setting that it changes, so the game does not notice.
#include "places.h"
#include "runtime/ps2_vif_mark.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <mutex>
#include <set>

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kView = 0x1F4590, kLights = 0x1F4760, kLightColors = 0x1F47A0, kFog = 0x1F4820; // finished, for this picture
        constexpr uint32_t kList = 0x1F4328;      // where the model list goes on; +4 its beginning, +8 the open piece, +0xC the open packet
        constexpr uint32_t kListEnd = 0x1F4338;   // begin of its memory, +4 how much
        constexpr uint32_t kListsOn = 0x1F4320;   // 4: there is a model list
        constexpr uint32_t kDrawModel = 0x170688; // (model)
        constexpr uint32_t kDrawPicture = 0x1AC708; // the health bars and all that are made of these
        constexpr uint32_t kSendLists = 0x11C104;
        constexpr uint32_t kModelOf = 0x110;      // in a fighter
        constexpr uint32_t kLetterOrder = 0x1F76B8, kSmallWidths = 0x1F7768, kBigWidths = 0x1F79E8;
        // Video memory in pages of 8 kB. No picture of the fights on any stage goes here.
        constexpr uint32_t kFirstPage = 0x180, kLastPage = 0x1BA;
        constexpr float kWide = 640.0f, kHigh = 448.0f;
        enum : uint8_t { PRIM = 0x00, RGBAQ = 0x01, ST = 0x02, XYZF2 = 0x04, TEX0 = 0x06, CLAMP = 0x08, TEX1 = 0x14, TEXFLUSH = 0x3F, ALPHA = 0x42,
                         TEST = 0x47, PABE = 0x49, ZBUF = 0x4E, BITBLTBUF = 0x50, TRXPOS = 0x51, TRXREG = 0x52, TRXDIR = 0x53 };

        struct Corner
        {
            float x, y; // points of the picture, or of the chip's own field in the scene
            uint32_t z, color;
            float s, t, q;
            uint8_t fog;
        };
        struct Batch
        {
            int image = 0;
            std::vector<Corner> corners{};
            bool glow = false;
        };
        struct Drawing
        {
            bool scene = false;
            std::vector<Batch> batches{};
        };
        struct Model
        {
            Mod *mod = nullptr;
            int player = 0, bone = 0;
            std::shared_ptr<const Shape> shape;
            br3_model_place place{0, 0, 0, 0, 0, 0, 1, 0, 0, 0xFFFFFFFFu};
        };
        using Matrix = std::array<float, 16>; // rows; a point comes from the left

        // Game thread, all of it.
        std::map<int, Model> g_models;
        std::set<uint32_t> g_drawn; // models of the game in this picture
        std::deque<Drawing> g_waiting;
        Drawing *g_picture = nullptr; // while mods draw into the picture
        bool g_sceneDone = false, g_hadFight = false, g_lettersTried = false;
        struct Shining { Mod *mod; int image; bool glow; std::vector<br3_scene_corner> corners; };
        std::vector<Shining> g_shapes; // what mods want in the stage of this picture
        size_t g_shapeCorners = 0;
        int g_nextModel = 1, g_small = 0, g_big = 0;
        uint64_t g_used = 0;
        uint32_t g_pages[kLastPage - kFirstPage]{}; // number of the image that is there

        Matrix multiply(const Matrix &a, const Matrix &b)
        {
            Matrix out{};
            for (size_t r = 0; r < 4; ++r)
                for (size_t c = 0; c < 4; ++c)
                    for (size_t k = 0; k < 4; ++k)
                        out[r * 4 + c] += a[r * 4 + k] * b[k * 4 + c];
            return out;
        }

        // ---- For the chip ----
        class Packet
        {
        public:
            void set(uint8_t reg, uint64_t value) { m_settings.push_back(value), m_settings.push_back(reg); }
            void flush(bool last = false)
            {
                if (m_settings.empty())
                    return;
                tag(m_settings.size() / 2, 0, 1, 0xE, last);
                data.insert(data.end(), m_settings.begin(), m_settings.end());
                m_settings.clear();
            }
            void tag(uint64_t loops, uint64_t kind, uint64_t registers, uint64_t which, bool last = false)
            {
                data.push_back(loops | (last ? 1ull << 15 : 0) | kind << 58 | registers << 60);
                data.push_back(which);
            }
            std::vector<uint64_t> data;

        private:
            std::vector<uint64_t> m_settings;
        };

        uint32_t pagesOf(const Image &image) { return static_cast<uint32_t>(std::max(1, image.width / 64) * std::max(1, image.height / 32)); }

        // Makes room for an image, where the ones stand that were not used for the longest time.
        void place(Image &image, uint32_t number, Packet &packet)
        {
            image.used = ++g_used;
            if (image.page)
                return;
            const uint32_t need = pagesOf(image);
            uint32_t best = kFirstPage;
            uint64_t oldest = UINT64_MAX;
            for (uint32_t first = kFirstPage; first + need <= kLastPage; ++first)
            {
                uint64_t newest = 0;
                for (uint32_t i = first; i < first + need; ++i)
                    if (const Image *const other = game::image(static_cast<int>(g_pages[i - kFirstPage])))
                        newest = std::max(newest, other->used);
                if (newest < oldest)
                    oldest = newest, best = first;
            }
            for (uint32_t i = best; i < best + need; ++i)
            {
                if (Image *const other = game::image(static_cast<int>(g_pages[i - kFirstPage])))
                {
                    other->page = 0;
                    std::replace(std::begin(g_pages), std::end(g_pages), g_pages[i - kFirstPage], 0u);
                }
            }
            std::fill_n(g_pages + (best - kFirstPage), need, number);
            image.page = best;
            const auto wide = static_cast<uint64_t>(image.width), high = static_cast<uint64_t>(image.height);
            packet.set(BITBLTBUF, static_cast<uint64_t>(best * 32) << 32 | std::max<uint64_t>(1, wide / 64) << 48);
            packet.set(TRXPOS, 0);
            packet.set(TRXREG, wide | high << 32);
            packet.set(TRXDIR, 0);
            packet.flush();
            for (size_t at = 0; at < image.pixels.size();)
            {
                const size_t some = std::min<size_t>(image.pixels.size() - at, 0x7000 * 16);
                packet.tag(some / 16, 2, 0, 0);
                const size_t old = packet.data.size();
                packet.data.resize(old + some / 8);
                std::memcpy(packet.data.data() + old, image.pixels.data() + at, some);
                at += some;
            }
            packet.set(TEXFLUSH, 0);
        }

        uint64_t power(int size)
        {
            uint64_t out = 0;
            while ((1 << out) < size)
                ++out;
            return out;
        }

        // The game's list has come to a mark of ours.
        void onMark()
        {
            if (g_waiting.empty())
                return;
            const Drawing drawing = std::move(g_waiting.front());
            g_waiting.pop_front();
            GS &gs = runtime().gs();
            if (!gs.lastWritten(0x4C) || !gs.lastWritten(0x18) || !gs.lastWritten(0x40))
                return; // the game has not set up its own picture yet
            uint64_t before[0x60];
            for (uint8_t i = 0; i < 0x60; ++i)
                before[i] = gs.lastWritten(i);
            const uint64_t offset = before[0x18];
            const float left = static_cast<float>(offset & 0xFFFF) / 16.0f, top = static_cast<float>(offset >> 32 & 0xFFFF) / 16.0f;
            const uint64_t scissor = before[0x40];
            const float half = (scissor >> 48 & 0x7FF) < 300 ? 0.5f : 1.0f; // the game draws every second line
            Packet packet;
            packet.set(PABE, 0);
            packet.set(ALPHA, 0x44); // the usual way of mixing
            // Nothing for points that cannot be seen. In the scene, what is nearer hides what is behind it.
            packet.set(TEST, 1u | 6u << 1 | 1u << 16 | (drawing.scene ? 2u : 1u) << 17);
            packet.set(ZBUF, (before[ZBUF] & ~(1ull << 32)) | (drawing.scene ? 0 : 1ull << 32));
            packet.set(TEX1, 1u << 5 | 1u << 6 | 1u); // smooth
            packet.set(CLAMP, drawing.scene ? 0 : 5);
            bool glow = false;
            for (const Batch &batch : drawing.batches)
            {
                if (batch.glow && !std::exchange(glow, true)) // they are the last ones. Brighter, and they hide nothing
                {
                    packet.set(ALPHA, 0x48);
                    packet.set(ZBUF, before[ZBUF] | 1ull << 32);
                }
                Image *const picture = game::image(batch.image);
                if (picture)
                {
                    place(*picture, static_cast<uint32_t>(batch.image), packet);
                    packet.set(TEX0, static_cast<uint64_t>(picture->page * 32) | static_cast<uint64_t>(std::max(1, picture->width / 64)) << 14 |
                                         power(picture->width) << 26 | power(picture->height) << 30 | 1ull << 34);
                }
                packet.set(PRIM, 3u | 1u << 3 | (picture ? 1u << 4 : 0u) | (drawing.scene ? 1u << 5 : 0u) | 1u << 6);
                packet.flush();
                for (size_t at = 0; at < batch.corners.size();)
                {
                    const size_t some = std::min<size_t>(batch.corners.size() - at, 0x7FFE); // can be divided by 3 and 2
                    packet.tag(some, 1, 3, ST | RGBAQ << 4 | XYZF2 << 8);
                    for (const size_t end = at + some; at < end; ++at)
                    {
                        const Corner &c = batch.corners[at];
                        const float x = drawing.scene ? c.x : left + c.x, y = drawing.scene ? c.y : top + c.y * half;
                        uint32_t s, t, q;
                        std::memcpy(&s, &c.s, 4), std::memcpy(&t, &c.t, 4), std::memcpy(&q, &c.q, 4);
                        packet.data.push_back(static_cast<uint64_t>(t) << 32 | s);
                        packet.data.push_back(static_cast<uint64_t>(q) << 32 | c.color);
                        packet.data.push_back(static_cast<uint64_t>(std::clamp(x * 16, 0.0f, 65535.0f)) | static_cast<uint64_t>(std::clamp(y * 16, 0.0f, 65535.0f)) << 16 |
                                              static_cast<uint64_t>(c.z) << 32 | static_cast<uint64_t>(c.fog) << 56);
                    }
                    if (some & 1)
                        packet.data.push_back(0);
                }
            }
            for (const uint8_t reg : {BITBLTBUF, TRXPOS, TRXREG, PABE, ALPHA, TEST, ZBUF, TEX1, CLAMP, PRIM})
                packet.set(reg, before[reg]);
            packet.set(TEX0, before[TEX0] & ~(7ull << 61)); // the colour table is still loaded
            packet.flush(true);
            gs.processGIFPacket(reinterpret_cast<const uint8_t *>(packet.data.data()), static_cast<uint32_t>(packet.data.size() * 8));
        }

        // Ends the open piece of the game's list, as its own functions do, and puts a piece with nothing but our mark behind it.
        bool addToList(Drawing drawing)
        {
            uint32_t at = get<uint32_t>(kList);
            const uint32_t open = get<uint32_t>(kList + 8), end = get<uint32_t>(kListEnd) + get<uint32_t>(kListEnd + 4);
            if (!(get<uint32_t>(kListsOn) & 4) || !at || g_waiting.size() > 8 || (at & 0x1FFFFFFF) + 0x40 > (end & 0x1FFFFFFF))
                return false;
            for (; at & 0xC; at += 4)
                put<uint32_t>(at, 0);
            if (open)
            {
                const uint32_t size = (at - open) / 16 - 1;
                put<uint32_t>(open, get<uint32_t>(open) + size);
                if (!get<uint32_t>(open + 0xC))
                    put<uint32_t>(open + 0xC, size | 0x50000000u);
            }
            put<uint32_t>(at, 0x10000000u);
            put<uint32_t>(at + 4, 0);
            put<uint32_t>(at + 8, 0x11000000u); // first everything before it
            put<uint32_t>(at + 12, 0x07000000u | ps2_vif_mark::kNumber);
            put<uint32_t>(kList, at + 16);
            put<uint32_t>(kList + 8, 0);
            g_waiting.push_back(std::move(drawing));
            return true;
        }

        uint32_t forImage(uint32_t color) // 0x80 leaves a picture as it is
        {
            uint32_t out = 0;
            for (int c = 0; c < 4; ++c)
                out |= ((color >> (8 * c) & 255) * 128 + 127) / 255 << (8 * c);
            return out;
        }
        uint32_t withoutImage(uint32_t color) { return (color & 0xFFFFFFu) | ((color >> 24) * 128 + 127) / 255 << 24; }

        // ---- Models ----
        // How a bone is turned while the fighter stands as in his file. Without that a hat would lie on its side.
        bool restOf(uint32_t skeleton, int bone, Matrix &out)
        {
            const uint32_t bones = get<uint32_t>(skeleton + 0x18);
            const int count = get<int>(skeleton + 0x1C);
            if (!bones || bone < 0 || bone >= count)
                return false;
            out = get<Matrix>(bones + 0x90 * static_cast<uint32_t>(bone) + 0x10);
            for (int left = count; left > 0; --left)
            {
                const int parent = get<int>(bones + 0x90 * static_cast<uint32_t>(bone) + 8);
                if (parent == bone || parent < 0 || parent >= count)
                    return true;
                bone = parent;
                out = multiply(out, get<Matrix>(bones + 0x90 * static_cast<uint32_t>(bone) + 0x10));
            }
            return true;
        }

        // From the model's file to where it stands now. The game counts in centimeters and up is -Y.
        bool whereIs(const Model &model, Matrix &out)
        {
            const br3_model_place &p = model.place;
            constexpr float kDegree = 3.14159265f / 180.0f;
            const float sx = std::sin(p.turn_x * kDegree), cx = std::cos(p.turn_x * kDegree), sy = std::sin(p.turn_y * kDegree), cy = std::cos(p.turn_y * kDegree),
                        sz = std::sin(p.turn_z * kDegree), cz = std::cos(p.turn_z * kDegree), size = p.size * 100;
            const Matrix nod{1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1}, around{cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1},
                lean{cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            Matrix own = multiply(multiply(lean, nod), around);
            own = multiply(own, Matrix{size, 0, 0, 0, 0, -size, 0, 0, 0, 0, -size, 0, 0, 0, 0, 1});
            if (model.player < 0)
            {
                own[12] = p.x * 100, own[13] = -p.y * 100, own[14] = p.z * 100;
                out = own;
                return true;
            }
            const uint32_t fighter = fighterAddress(model.player), body = fighter ? get<uint32_t>(fighter + kModelOf) & 0x1FFFFFFFu : 0;
            if (!body || !g_drawn.contains(body))
                return false;
            if (p.not_beast && (get<uint16_t>(fighter + 0x12) >> 4 & 0xF)) // his form
                return false;
            const uint32_t skeleton = get<uint32_t>(get<uint32_t>(body + 0x10) + 0x1C), names = get<uint32_t>(skeleton + 0x28);
            if (!names || model.bone < 0 || model.bone >= get<int>(skeleton + 0x2C))
                return false;
            const int bone = get<int16_t>(names + 2 * static_cast<uint32_t>(model.bone));
            Matrix rest;
            if (!restOf(skeleton, bone, rest))
                return false;
            own[12] = -p.x * 100, own[13] = -p.y * 100, own[14] = -p.z * 100;
            Matrix back{};
            for (size_t r = 0; r < 3; ++r)
                for (size_t c = 0; c < 3; ++c)
                    back[r * 4 + c] = rest[c * 4 + r];
            back[15] = 1;
            out = multiply(multiply(own, back), get<Matrix>(get<uint32_t>(body + 0x1C) + 0x40 * static_cast<uint32_t>(bone)));
            return true;
        }

        void drawModel(const Model &model, Drawing &to)
        {
            Matrix where;
            if (!model.mod->running || model.place.hidden || !whereIs(model, where))
                return;
            const Matrix all = multiply(where, get<Matrix>(kView)), lights = get<Matrix>(kLights), colors = get<Matrix>(kLightColors);
            const float fogAdd = get<float>(kFog), fogTimes = get<float>(kFog + 4);
            const float length = std::sqrt(where[0] * where[0] + where[1] * where[1] + where[2] * where[2]);
            if (!(length > 0))
                return;
            for (const ModelPart &part : *model.shape)
            {
                if (to.batches.empty() || to.batches.back().image != part.image)
                    to.batches.push_back({part.image});
                std::vector<Corner> &corners = to.batches.back().corners;
                const float full = part.image ? 128.0f : 255.0f;
                float own[4];
                for (int c = 0; c < 4; ++c)
                    own[c] = static_cast<float>(part.color >> (8 * c) & 255) / 255.0f * static_cast<float>(model.place.color >> (8 * c) & 255) / 255.0f;
                for (size_t i = 0; i + 3 <= part.points.size(); i += 3)
                {
                    Corner three[3];
                    bool seen = true;
                    for (size_t k = 0; k < 3 && seen; ++k)
                    {
                        const Point &p = part.points[i + k];
                        float at[4], normal[3];
                        for (size_t c = 0; c < 4; ++c)
                            at[c] = p.place[0] * all[c] + p.place[1] * all[4 + c] + p.place[2] * all[8 + c] + all[12 + c];
                        for (size_t c = 0; c < 3; ++c)
                            normal[c] = (p.normal[0] * where[c] + p.normal[1] * where[4 + c] + p.normal[2] * where[8 + c]) / length;
                        const float q = 1 / at[3], x = at[0] * q, y = at[1] * q, z = at[2] * q;
                        seen = at[3] > 1 && x > 1 && x < 4095 && y > 1 && y < 4095 && z >= 0 && z < 16777216.0f;
                        if (!seen)
                            break;
                        uint32_t color = static_cast<uint32_t>(own[3] * 128 + 0.5f) << 24;
                        for (size_t c = 0; c < 3; ++c)
                        {
                            float light = colors[12 + c];
                            for (size_t l = 0; l < 3; ++l)
                                light += colors[4 * l + c] * std::max(0.0f, normal[0] * lights[l] + normal[1] * lights[4 + l] + normal[2] * lights[8 + l]);
                            color |= static_cast<uint32_t>(std::clamp(light * own[c] * full * 1.0f, 0.0f, 255.0f)) << (8 * c);
                        }
                        const float fog = std::clamp(fogAdd + fogTimes * q, 0.0f, 255.0f);
                        three[k] = {x, y, static_cast<uint32_t>(z), color, p.texture[0] * q, p.texture[1] * q, q, static_cast<uint8_t>(fog)};
                    }
                    if (seen)
                        corners.insert(corners.end(), std::begin(three), std::end(three));
                }
            }
        }

        void drawShapes(bool glow, Drawing &to)
        {
            const Matrix view = get<Matrix>(kView);
            for (const Shining &shape : g_shapes)
            {
                if (shape.glow != glow || !shape.mod->running)
                    continue;
                to.batches.push_back({shape.image, {}, glow});
                std::vector<Corner> &corners = to.batches.back().corners;
                for (size_t i = 0; i + 3 <= shape.corners.size(); i += 3)
                {
                    Corner three[3];
                    bool seen = true;
                    for (size_t k = 0; k < 3 && seen; ++k)
                    {
                        const br3_scene_corner &c = shape.corners[i + k];
                        float at[4];
                        for (size_t r = 0; r < 4; ++r)
                            at[r] = c.x * 100 * view[r] - c.y * 100 * view[4 + r] + c.z * 100 * view[8 + r] + view[12 + r];
                        const float q = 1 / at[3], x = at[0] * q, y = at[1] * q, z = at[2] * q;
                        seen = at[3] > 1 && x > 1 && x < 4095 && y > 1 && y < 4095 && z >= 0 && z < 16777216.0f;
                        if (seen)
                            three[k] = {x, y, static_cast<uint32_t>(z), shape.image ? forImage(c.color) : withoutImage(c.color), c.u * q, c.v * q, q, 255};
                    }
                    if (seen)
                        corners.insert(corners.end(), std::begin(three), std::end(three));
                }
                if (corners.empty())
                    to.batches.pop_back();
            }
        }

        void drawScene()
        {
            if (g_sceneDone || (g_models.empty() && g_shapes.empty()) || !fightIsOn())
                return;
            g_sceneDone = true;
            Drawing drawing{true};
            for (const auto &[number, model] : g_models)
                drawModel(model, drawing);
            drawShapes(false, drawing);
            drawShapes(true, drawing);
            if (!drawing.batches.empty())
                addToList(std::move(drawing));
        }

        // ---- Flat things ----
        // The game's own letters, out of its file.
        void loadLetters()
        {
            g_lettersTried = true;
            std::vector<uint8_t> file(readGameFile("isshiki/cmn.ti", nullptr, 0));
            if (file.size() < 0x40 || readGameFile("isshiki/cmn.ti", file.data(), static_cast<uint32_t>(file.size())) != file.size())
                return addLog("[mods] the game's letters were not found");
            const auto two = [&](size_t at) { return at + 2 <= file.size() ? static_cast<size_t>(file[at] | file[at + 1] << 8) : 0; };
            const auto four = [&](size_t at) { return two(at) | two(at + 2) << 16; };
            const size_t tables = two(4), begin = four(8);
            for (size_t number = 0; number < 2; ++number)
            {
                const size_t entry = 16 + 16 * (tables + number), width = two(entry + 2), high = two(entry + 4), table = two(entry + 12);
                const size_t height = number ? 192 : 160; // the lines with letters that we have
                const size_t from = begin + four(entry + 8), colors = begin + four(16 + 16 * table + 8);
                if (width != (number ? 512u : 384u) || height > high || table >= tables || from + width * height > file.size() || colors + 1024 > file.size())
                    return addLog("[mods] the game's letters are not as expected");
                Image made{static_cast<int>(width), static_cast<int>(height)};
                made.pixels.resize(width * height * 4);
                for (size_t i = 0; i < width * height; ++i)
                {
                    const size_t c = file[from + i], place = (c & ~size_t{0x18}) | (c & 8) << 1 | (c & 16) >> 1;
                    std::copy_n(file.begin() + static_cast<std::ptrdiff_t>(colors + 4 * place), 4, made.pixels.begin() + static_cast<std::ptrdiff_t>(4 * i));
                }
                (number ? g_big : g_small) = addImage(std::move(made));
            }
        }

        Batch &batchFor(int image)
        {
            if (g_picture->batches.empty() || g_picture->batches.back().image != image)
                g_picture->batches.push_back({image});
            return g_picture->batches.back();
        }

        int triangles(const br3_corner *corners, int count, int image)
        {
            if (!g_picture || !corners || count < 3 || count > 30000 || (image && !game::image(image)))
                return 0;
            Batch &batch = batchFor(image);
            for (int i = 0; i < count - count % 3; ++i)
            {
                const br3_corner &c = corners[i];
                batch.corners.push_back({c.x, c.y, 0, image ? forImage(c.color) : withoutImage(c.color), c.u, c.v, 1, 0});
            }
            return 1;
        }

        int letterOf(char letter)
        {
            for (int i = 0; i < 96; ++i)
                if (const char one = get<char>(kLetterOrder + static_cast<uint32_t>(i)); !one)
                    break;
                else if (one == letter)
                    return i;
            return 0;
        }

        template <class Fn>
        float everyLetter(const char *text, float size, const Fn &fn)
        {
            const bool big = size > 28;
            const float cell = big ? 32.0f : 24.0f, times = size / cell;
            float x = 0, widest = 0;
            int line = 0;
            for (; text && *text; ++text)
            {
                if (*text == '\n')
                {
                    x = 0, ++line;
                    continue;
                }
                const int number = letterOf(*text);
                const float width = get<float>((big ? kBigWidths : kSmallWidths) + 4 * static_cast<uint32_t>(number));
                fn(x - (cell - width) / 2 * times, line, number, big, cell);
                x += width * times;
                widest = std::max(widest, x);
            }
            return widest;
        }

        float textWidth(const char *text, float size)
        {
            return size > 0 ? everyLetter(text, size, [](float, int, int, bool, float) {}) : 0;
        }

        float text(float x, float y, const char *what, uint32_t color, float size, int align)
        {
            if (!g_picture || !what || !(size > 0))
                return 0;
            if (!g_lettersTried)
                loadLetters();
            const float width = textWidth(what, size);
            x -= align == 1 ? width / 2 : align == 2 ? width : 0;
            everyLetter(what, size, [&](float at, int line, int number, bool big, float cell)
            {
                const int image = big ? g_big : g_small;
                const Image *const letters = game::image(image);
                if (!letters || !number) // 0 is the space
                    return;
                const float wide = static_cast<float>(1 << power(letters->width)), high = static_cast<float>(1 << power(letters->height));
                const float u = static_cast<float>(number % 16) * cell, v = static_cast<float>(number / 16) * cell;
                const float left = x + at, top = y + static_cast<float>(line) * size;
                const br3_corner a{left, top, color, (u + 0.5f) / wide, (v + 0.5f) / high}, b{left + size, top, color, (u + cell - 0.5f) / wide, a.v},
                    c{left, top + size, color, a.u, (v + cell - 0.5f) / high}, d{b.x, c.y, color, b.u, c.v};
                const br3_corner six[]{a, b, c, b, d, c};
                triangles(six, 6, image);
            });
            return width;
        }

        void drawPicture()
        {
            if (!(selectionToDraw() | menusToDraw() | namesToDraw() | wantsPicture()))
                return;
            Drawing drawing;
            g_picture = &drawing;
            drawNames();
            drawMenus();
            drawSelection();
            runPicture();
            g_picture = nullptr;
            if (!drawing.batches.empty())
                addToList(std::move(drawing));
        }

        // ---- Hooks ----
        bool beforePicture(br3_call &)
        {
            drawScene();
            return true;
        }

        bool beforeSending(br3_call &)
        {
            drawScene();
            drawPicture();
            g_sceneDone = false;
            g_shapes.clear(), g_shapeCorners = 0;
            g_drawn.clear();
            if (const bool fight = fightIsOn(); fight != g_hadFight)
            {
                g_hadFight = fight;
                if (!fight)
                    g_models.clear();
                for (uint32_t &page : g_pages) // other screens may load something there
                {
                    if (Image *const one = game::image(static_cast<int>(page)))
                        one->page = 0;
                    page = 0;
                }
            }
            return true;
        }

        void afterModel(br3_call &call) { g_drawn.insert(argument(call, 0) & 0x1FFFFFFFu); }

        // ---- For the mods ----
        std::filesystem::path inFolder(const char *file) // empty: not in the mod's own folder
        {
            const std::filesystem::path path = fromUtf8(file ? file : "").lexically_normal();
            return path.empty() || path.is_absolute() || path.has_root_name() || *path.begin() == ".." ? std::filesystem::path() : current().mod->path / path;
        }

        void complain(const std::string &problem)
        {
            if (!problem.empty())
                addLog("[mods] " + current().mod->name + ": " + problem);
        }

        int loadImageOf(const char *file)
        {
            if (current().side != Side::Game && current().side != Side::Init)
                return 0;
            const auto path = inFolder(file);
            std::string problem = path.empty() ? "a picture has to be in the mod's own folder" : "";
            const int made = path.empty() ? 0 : loadImage(path, problem);
            complain(problem);
            return made;
        }

        int addModel(int player, int bone, const char *file)
        {
            if (current().side != Side::Game || player < -1 || player > 1 || !fightIsOn())
                return 0;
            static std::map<std::filesystem::path, std::shared_ptr<const Shape>> known;
            const auto path = inFolder(file);
            std::string problem = path.empty() ? "a model has to be in the mod's own folder" : "";
            if (!path.empty() && !known.contains(path))
                known[path] = loadShape(path, problem);
            complain(problem);
            if (path.empty() || !known[path] || g_models.size() >= 256)
                return 0;
            Model model{current().mod, player, bone, known[path]};
            g_models.emplace(g_nextModel, std::move(model));
            return g_nextModel++;
        }

        Model *ownModel(int number)
        {
            const auto found = g_models.find(number);
            return current().side == Side::Game && found != g_models.end() && found->second.mod == current().mod ? &found->second : nullptr;
        }

        int setModel(int number, const br3_model_place *where, uint32_t size)
        {
            Model *const model = ownModel(number);
            if (!model || !where)
                return 0;
            br3_model_place wanted = model->place;
            std::memcpy(&wanted, where, std::min<size_t>(size, sizeof(wanted)));
            for (const float f : {wanted.x, wanted.y, wanted.z, wanted.turn_x, wanted.turn_y, wanted.turn_z, wanted.size})
                if (!std::isfinite(f))
                    return 0;
            model->place = wanted;
            return 1;
        }

        int sceneTriangles(const br3_scene_corner *corners, int count, int image, int glow)
        {
            if (current().side != Side::Game || !corners || count < 3 || g_shapeCorners + static_cast<size_t>(count) > 30000 || (image && !game::image(image)) || !fightIsOn())
                return 0;
            count -= count % 3;
            for (int i = 0; i < count; ++i)
                if (!std::isfinite(corners[i].x) || !std::isfinite(corners[i].y) || !std::isfinite(corners[i].z))
                    return 0;
            g_shapes.push_back({current().mod, image, glow != 0, {corners, corners + count}});
            g_shapeCorners += static_cast<size_t>(count);
            return 1;
        }

        int removeModel(int number) { return ownModel(number) ? static_cast<int>(g_models.erase(number)) : 0; }
    }

    void drawBox(float x, float y, float wide, float high, uint32_t color)
    {
        const br3_corner six[]{{x, y, color, 0, 0}, {x + wide, y, color, 0, 0}, {x, y + high, color, 0, 0}, {x + wide, y, color, 0, 0}, {x + wide, y + high, color, 0, 0}, {x, y + high, color, 0, 0}};
        triangles(six, 6, 0);
    }
    float writeText(float x, float y, const char *what, uint32_t color, float size, int align) { return text(x, y, what, color, size, align); }

    void fillScene(br3_mod_api &api)
    {
        api.picture_triangles = &triangles;
        api.picture_text = &text;
        api.picture_text_width = &textWidth;
        api.load_image = &loadImageOf;
        api.model_add = &addModel;
        api.model_set = &setModel;
        api.model_remove = &removeModel;
        api.scene_triangles = &sceneTriangles;
    }

    void installScene()
    {
        ps2_vif_mark::onMark = &onMark;
        if (!addHook(kDrawModel, nullptr, &afterModel) || !addHook(kDrawPicture, &beforePicture, nullptr) || !addHook(kSendLists, &beforeSending, nullptr))
            addLog("[mods] the functions for drawing were not found");
    }
}
