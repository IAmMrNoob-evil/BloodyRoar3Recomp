// Drawing over the game and the page "Mods" of the F2 menu. Window thread.
#include "internal.h"
#include "mods.h"
#include "ui.h"

#include "imgui.h"

#include <mutex>

namespace br3_mods
{
    std::mutex &modsLock();
    void saveEnabled();
    std::filesystem::path modsFolder();

    namespace
    {
        struct Entry { br3_draw_fn fn; void *user; Mod *mod; };
        std::vector<Entry> g_draw, g_menu;
        thread_local bool t_inMenu = false;

        bool drawing() { return current().side == Side::Window; }
        ImVec2 origin() { return ImGui::GetMainViewport()->Pos; }
        ImDrawList *list() { return t_inMenu ? ImGui::GetForegroundDrawList() : ImGui::GetBackgroundDrawList(); }

        int add(std::vector<Entry> &to, br3_draw_fn fn, void *user)
        {
            if (!fn || current().side != Side::Init)
                return 0;
            to.push_back({fn, user, current().mod});
            return 1;
        }

        bool anyRunning(const std::vector<Entry> &entries, const Mod *mod = nullptr)
        {
            for (const Entry &entry : entries)
                if (entry.mod->running && (!mod || entry.mod == mod))
                    return true;
            return false;
        }
    }

    bool wantsToDraw() { return anyRunning(g_draw); }

    void drawOverlays()
    {
        for (const Entry entry : g_draw)
            runMod(*entry.mod, Side::Window, "on_draw", [entry] { entry.fn(entry.user); });
    }

    void drawTab()
    {
        ImGui::TextDisabled("Folder: %s", utf8(modsFolder()).c_str());
        if (all().empty())
            ImGui::TextWrapped("There are no mods. Put each one into a folder of its own in there and start the game again.");
        for (const auto &pointer : all())
        {
            Mod &mod = *pointer;
            ImGui::PushID(&mod);
            ImGui::Separator();
            bool enabled = mod.enabled;
            if (ImGui::Checkbox(mod.name.c_str(), &enabled))
            {
                mod.enabled = enabled;
                if (mod.dll.empty() && mod.files)
                    mod.running = enabled; // the game asks for it each time it loads a file
                saveEnabled();
            }
            if (!mod.version.empty() || !mod.author.empty())
            {
                ImGui::SameLine();
                ImGui::TextDisabled("%s%s%s", mod.version.c_str(), mod.author.empty() ? "" : " by ", mod.author.c_str());
            }
            std::string problem;
            {
                std::lock_guard lock(modsLock());
                problem = mod.problem;
            }
            if (!problem.empty())
                ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.45f, 1.0f), "%s", problem.c_str());
            else if (enabled != mod.running)
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "%s", enabled ? "starts with the next start of the game" : "still running until the game is closed");
            else
                ImGui::TextDisabled("%s", enabled ? "running" : "off");
            if (mod.files)
                ImGui::TextDisabled("%zu file%s, used from the next time the game loads %s", mod.files, mod.files == 1 ? "" : "s", mod.files == 1 ? "it" : "them");
            if (!mod.description.empty())
                ImGui::TextWrapped("%s", mod.description.c_str());
            if (anyRunning(g_menu, &mod) && ImGui::TreeNode("Settings"))
            {
                t_inMenu = true;
                for (const Entry entry : g_menu)
                    if (entry.mod == &mod)
                        runMod(mod, Side::Window, "on_menu", [entry] { entry.fn(entry.user); });
                t_inMenu = false;
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::CollapsingHeader("Log"))
            for (const std::string &line : logLines())
                ImGui::TextUnformatted(line.c_str());
    }

    void fillUi(br3_mod_api &api)
    {
        api.on_draw = [](br3_draw_fn fn, void *user) { return add(g_draw, fn, user); };
        api.on_menu = [](br3_draw_fn fn, void *user) { return add(g_menu, fn, user); };
        api.screen_size = [](float *width, float *height)
        {
            const ImVec2 size = drawing() ? ImGui::GetMainViewport()->Size : ImVec2(0, 0);
            if (width)
                *width = size.x;
            if (height)
                *height = size.y;
        };
        api.draw_rect = [](float x, float y, float width, float height, uint32_t color, float thickness)
        {
            if (!drawing())
                return;
            const ImVec2 o = origin(), a(o.x + x, o.y + y), b(a.x + width, a.y + height);
            if (thickness > 0.0f)
                list()->AddRect(a, b, color, 0.0f, 0, thickness);
            else
                list()->AddRectFilled(a, b, color);
        };
        api.draw_line = [](float x1, float y1, float x2, float y2, uint32_t color, float thickness)
        {
            const ImVec2 o = drawing() ? origin() : ImVec2(0, 0);
            if (drawing())
                list()->AddLine({o.x + x1, o.y + y1}, {o.x + x2, o.y + y2}, color, thickness > 0.0f ? thickness : 1.0f);
        };
        api.draw_text = [](float x, float y, uint32_t color, float size, const char *text)
        {
            if (!drawing() || !text)
                return;
            const ImVec2 o = origin();
            list()->AddText(ImGui::GetFont(), size > 0.0f ? size : ImGui::GetFontSize(), {o.x + x, o.y + y}, color, text);
        };
        api.ui_text = [](const char *text)
        {
            if (t_inMenu && text)
                ImGui::TextWrapped("%s", text);
        };
        api.ui_button = [](const char *label) { return t_inMenu && label && ImGui::Button(label) ? 1 : 0; };
        api.ui_checkbox = [](const char *label, int *value)
        {
            if (!t_inMenu || !label || !value)
                return 0;
            bool on = *value != 0;
            const bool changed = ImGui::Checkbox(label, &on);
            *value = on;
            return changed ? 1 : 0;
        };
        api.ui_slider_int = [](const char *label, int *value, int min, int max)
        { return t_inMenu && label && value && ImGui::SliderInt(label, value, min, max) ? 1 : 0; };
        api.ui_slider_float = [](const char *label, float *value, float min, float max)
        { return t_inMenu && label && value && ImGui::SliderFloat(label, value, min, max) ? 1 : 0; };
        api.ui_text_box = [](const char *label, char *text, uint32_t size)
        { return t_inMenu && label && text && size && ImGui::InputText(label, text, size) ? 1 : 0; };
        api.ui_panel = [](const char *title, float x, float y, br3_draw_fn fill, void *user)
        {
            Mod *const mod = current().mod;
            if (!drawing() || t_inMenu || !title || !fill || !mod)
                return 0;
            const ImVec2 o = origin();
            ImGui::SetNextWindowPos(ImVec2(o.x + x, o.y + y), ImGuiCond_FirstUseEver);
            const std::string name = std::string(title) + "##" + mod->name;
            const bool open = ImGui::Begin(name.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
            t_inMenu = true;
            if (open)
                runMod(*mod, Side::Window, "ui_panel", [fill, user] { fill(user); });
            t_inMenu = false;
            ImGui::End(); // also when the mod has stopped in there
            return open ? 1 : 0;
        };
        api.ui_dropdown = [](const char *label, const char *const *names, int count, int *value)
        {
            if (!t_inMenu || !label || !names || count <= 0 || !value)
                return 0;
            bool changed = false;
            const char *const now = *value >= 0 && *value < count && names[*value] ? names[*value] : "";
            if (!ImGui::BeginCombo(label, now))
                return 0;
            for (int i = 0; i < count; ++i)
            {
                ImGui::PushID(i);
                if (names[i] && ImGui::Selectable(names[i], i == *value))
                    changed = i != *value, *value = i;
                ImGui::PopID();
            }
            ImGui::EndCombo();
            return changed ? 1 : 0;
        };
        api.ui_tabs = [](const char *id, const char *const *names, int count, int *value)
        {
            if (!t_inMenu || !id || !names || count <= 0 || !value)
                return 0;
            const int before = *value;
            int *const open = ImGui::GetStateStorage()->GetIntRef(ImGui::GetID(id), 0); // the one of the last picture
            if (ImGui::BeginTabBar(id))
            {
                for (int i = 0; i < count; ++i) // when the mod has changed value, that tab opens
                    if (names[i] && ImGui::BeginTabItem(names[i], nullptr, before != *open && i == before ? ImGuiTabItemFlags_SetSelected : 0))
                    {
                        *value = i;
                        ImGui::EndTabItem();
                    }
                ImGui::EndTabBar();
            }
            if (before != *open)
                *value = before; // it only shows in the next picture
            *open = *value;
            return before != *value ? 1 : 0;
        };
        api.ui_copy = [](const char *text)
        {
            if (t_inMenu && text)
                ImGui::SetClipboardText(text);
        };
        api.mouse = [](float *right, float *down, float *wheel)
        {
            const ImGuiIO *const io = drawing() && !ImGui::GetIO().WantCaptureMouse ? &ImGui::GetIO() : nullptr;
            if (right)
                *right = io ? io->MouseDelta.x : 0.0f;
            if (down)
                *down = io ? io->MouseDelta.y : 0.0f;
            if (wheel)
                *wheel = io ? io->MouseWheel : 0.0f;
            return io ? (io->MouseDown[0] ? 1 : 0) | (io->MouseDown[1] ? 2 : 0) | (io->MouseDown[2] ? 4 : 0) | 8 : 0;
        };
        api.ui_same_line = []
        {
            if (t_inMenu)
                ImGui::SameLine();
        };
    }
}
