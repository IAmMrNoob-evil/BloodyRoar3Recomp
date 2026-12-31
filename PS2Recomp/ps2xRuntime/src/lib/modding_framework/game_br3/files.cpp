// Files of mods in the place of the game's. Everything but music and movies goes through a few functions of the game: some
// tell the size, so that memory can be got, and one loads. They ask by name, so files that the game does not have work too.
#include "places.h"
#include "../loader/game.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <mutex>
#include <set>

namespace fs = std::filesystem;

namespace br3_mods::game
{
    namespace
    {
        constexpr uint32_t kPiece = 2048; // of the disc
        using Bytes = std::shared_ptr<const std::vector<char>>;

        struct Change
        {
            Mod *mod = nullptr;
            fs::path file;       // or
            Bytes data;
            bool folder = false; // it comes from the folder "files"
        };
        struct Found
        {
            fs::path file;
            Bytes data;
            uint32_t size = 0;
        };
        std::mutex g_lock;
        std::map<std::string, std::vector<Change>> g_changes; // by the game's name. A later mod wins, and code over a folder
        std::map<std::string, Found> g_told;                  // game thread: what the game has got memory for
        std::set<std::string> g_logged;
        struct Copy { std::string from, to; Mod *mod; };
        std::vector<Copy> g_copies; // under g_lock

        std::string plain(std::string name)
        {
            for (char &c : name)
                c = c == '\\' ? '/' : c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
            while (!name.empty() && name[0] == '/')
                name.erase(0, 1);
            return name;
        }

        std::string text(uint32_t address)
        {
            address &= 0x1FFFFFFFu;
            std::string out;
            while (address < PS2_RAM_SIZE && ram()[address] && out.size() < 256)
                out += static_cast<char>(ram()[address++]);
            return plain(out);
        }

        uint32_t whole(uint32_t size) { return (size + kPiece - 1) / kPiece * kPiece; }

        // ---- The game's own files: IMAGE00.TBL says where they are in IMAGE00.DAT ----
        struct Place { uint32_t begin, size; };

        fs::path image(const char *ending) { return PS2Runtime::getIoPaths().elfDirectory / (std::string("IMAGE00.") + ending); }

        const std::map<std::string, Place> &disc()
        {
            static const std::map<std::string, Place> all = []
            {
                std::map<std::string, Place> out;
                std::ifstream in(image("TBL"), std::ios::binary);
                const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                const auto number = [&](size_t at)
                {
                    uint32_t value = 0;
                    if (at + 4 <= bytes.size())
                        std::memcpy(&value, bytes.data() + at, 4);
                    return value;
                };
                const uint32_t count = number(4) & 0xFFFFu, list = number(8);
                for (uint32_t i = 0; i < count; ++i)
                {
                    const uint32_t name = number(list + i * 12u), size = number(list + i * 12u + 8u);
                    std::string read;
                    for (size_t at = name; at < bytes.size() && bytes[at]; ++at)
                        read += bytes[at];
                    if (size)
                        out[plain(read)] = {number(list + i * 12u + 4u), size};
                }
                return out;
            }();
            return all;
        }

        uint32_t readFile(const char *gameName, void *to, uint32_t size)
        {
            const auto found = gameName ? disc().find(plain(gameName)) : disc().end();
            if (found == disc().end())
                return 0;
            if (to && size)
            {
                std::ifstream in(image("DAT"), std::ios::binary);
                in.seekg(found->second.begin);
                in.read(static_cast<char *>(to), std::min(size, found->second.size));
                if (in.gcount() != static_cast<std::streamsize>(std::min(size, found->second.size)))
                    return 0;
            }
            return found->second.size;
        }

        // ---- What mods have changed ----
        uint32_t limit(const std::string &name)
        {
            // Sounds go into two places of a fixed size.
            if (name.ends_with(".cfg"))
                return 0x19000;
            return name.ends_with(".wfp") ? 0xFA000 : memorySize() / 2;
        }

        size_t order(const Mod *mod)
        {
            size_t at = 0;
            for (const auto &one : all())
                if (one.get() == mod)
                    break;
                else
                    ++at;
            return at;
        }

        void refuse(const Change &change, const std::string &name, const std::string &why) // under g_lock
        {
            if (g_logged.insert(change.mod->folder + "|" + name + "|" + why).second)
                addLog("[mods] " + change.mod->name + ": " + name + " is not replaced, " + why);
        }

        bool findOwn(const std::string &name, Found &out) // under g_lock
        {
            const auto found = g_changes.find(name);
            if (found == g_changes.end())
                return false;
            for (auto it = found->second.rbegin(); it != found->second.rend(); ++it)
            {
                if (!it->mod->running)
                    continue;
                std::error_code error;
                const uintmax_t size = it->data ? it->data->size() : fs::file_size(it->file, error);
                if (error || size == 0)
                    refuse(*it, name, "the file is empty or cannot be read");
                else if (whole(static_cast<uint32_t>(std::min<uintmax_t>(size, PS2_RAM_SIZE))) > limit(name))
                    refuse(*it, name, "the file is too big, at most " + std::to_string(limit(name)) + " bytes fit");
                else
                {
                    out = {it->file, it->data, static_cast<uint32_t>(size)};
                    return true;
                }
            }
            return false;
        }

        // The scripts of a fighter name his effects in full, like chr/yug/1750. An added fighter has a script of the same content, so where he
        // has a file of his own, his script has to name that one. Both folders have three letters.
        void useOwnEffects(const std::string &name, Found &what) // under g_lock
        {
            const size_t folder = name.find('/', 4);
            if (name.rfind("chr/", 0) != 0 || folder == std::string::npos || !name.ends_with(".seq"))
                return;
            const std::string to = name.substr(0, folder + 1);
            const auto copy = std::find_if(g_copies.begin(), g_copies.end(), [&](const Copy &one) { return one.to == to && one.from.size() == to.size() && one.mod->running; });
            if (copy == g_copies.end())
                return;
            std::vector<std::string> own; // "chr/yug/1750"
            for (const auto &[changed, list] : g_changes)
                if (changed.rfind(to, 0) == 0 && (changed.ends_with(".ttm") || changed.ends_with(".ti")) && !list.empty())
                    own.push_back(copy->from + changed.substr(to.size(), changed.rfind('.') - to.size()));
            if (own.empty())
                return;
            std::vector<char> bytes;
            if (what.data)
                bytes = *what.data;
            else
            {
                std::ifstream in(what.file, std::ios::binary);
                bytes.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            }
            const auto same = [](char a, char b) { return (a >= 'A' && a <= 'Z' ? a + 32 : a) == b; };
            bool changed = false;
            for (const std::string &one : own)
                for (auto at = bytes.begin(); (at = std::search(at, bytes.end(), one.begin(), one.end(), same)) != bytes.end(); ++at)
                    std::copy(to.begin() + 4, to.begin() + 7, at + 4), changed = true;
            if (changed)
                what = {{}, std::make_shared<const std::vector<char>>(std::move(bytes)), what.size};
        }

        bool findAny(const std::string &name, Found &out);
        bool find(const std::string &name, Found &out)
        {
            if (!findAny(name, out))
                return false;
            std::lock_guard lock(g_lock);
            useOwnEffects(name, out);
            return true;
        }
        bool findAny(const std::string &name, Found &out)
        {
            std::lock_guard lock(g_lock);
            if (findOwn(name, out))
                return true;
            for (const Copy &copy : g_copies)
            {
                if (!copy.mod->running || name.rfind(copy.to, 0) != 0)
                    continue;
                const std::string from = copy.from + name.substr(copy.to.size());
                if (findOwn(from, out)) // what another mod has made of it
                    return true;
                const uint32_t size = readFile(from.c_str(), nullptr, 0);
                std::vector<char> bytes(size);
                if (!size || !readFile(from.c_str(), bytes.data(), size))
                    continue;
                out = {{}, std::make_shared<const std::vector<char>>(std::move(bytes)), size};
                return true;
            }
            return false;
        }

        int copyFiles(const char *from, const char *to)
        {
            if (!from || !to || !*to || !current().mod || (current().side != Side::Game && current().side != Side::Init) || plain(from) == plain(to))
                return 0;
            std::lock_guard lock(g_lock);
            g_copies.push_back({plain(from), plain(to), current().mod});
            return 1;
        }

        void put(const std::string &name, Change change)
        {
            std::lock_guard lock(g_lock);
            auto &list = g_changes[name];
            std::erase_if(list, [&](const Change &one) { return one.mod == change.mod && one.folder == change.folder; });
            if (!change.data && change.file.empty())
                return;
            const auto rank = [](const Change &one) { return order(one.mod) * 2 + (one.folder ? 0 : 1); };
            const size_t mine = rank(change);
            list.insert(std::find_if(list.begin(), list.end(), [&](const Change &one) { return rank(one) > mine; }), std::move(change));
        }

        bool mayReplace(const char *gameName)
        {
            return gameName && *gameName && current().mod && (current().side == Side::Game || current().side == Side::Init) &&
                   plain(gameName).rfind("str/", 0) != 0; // music is played from the disc, not loaded
        }

        int replaceFile(const char *gameName, const char *path)
        {
            if (!mayReplace(gameName))
                return 0;
            Change change{current().mod};
            std::error_code error;
            if (path)
            {
                change.file = change.mod->path / fromUtf8(path);
                if (!fs::is_regular_file(change.file, error))
                    return 0;
            }
            put(plain(gameName), std::move(change));
            return 1;
        }

        int replaceFileData(const char *gameName, const void *data, uint32_t size)
        {
            if (!mayReplace(gameName) || (data && (size == 0 || whole(std::min<uint32_t>(size, PS2_RAM_SIZE)) > limit(plain(gameName)))))
                return 0;
            Change change{current().mod};
            if (data)
                change.data = std::make_shared<const std::vector<char>>(static_cast<const char *>(data), static_cast<const char *>(data) + size);
            put(plain(gameName), std::move(change));
            return 1;
        }

        // ---- The game's functions ----
        bool tellSize(br3_call &call)
        {
            const std::string name = text(argument(call, 0));
            Found found;
            if (!find(name, found))
            {
                g_told.erase(name);
                return true;
            }
            setResult(call, whole(found.size));
            g_told[name] = std::move(found);
            return false;
        }

        bool tellExactSize(br3_call &call)
        {
            const auto told = g_told.find(text(argument(call, 0)));
            if (told == g_told.end())
                return true;
            setResult(call, told->second.size);
            return false;
        }

        bool isThere(br3_call &call)
        {
            Found found;
            if (!argument(call, 0) || !find(text(argument(call, 0)), found))
                return true;
            setResult(call, 0);
            return false;
        }

        // What the size was told of is loaded, whatever has changed since: the memory was got for that one.
        bool load(br3_call &call)
        {
            const std::string name = text(argument(call, 0));
            const uint32_t to = argument(call, 1) & 0x1FFFFFFFu;
            Found what;
            if (const auto told = g_told.find(name); told != g_told.end())
                what = told->second;
            else
            {
                // Nobody asked for the size, so there is room for the game's own file.
                const auto own = disc().find(name);
                if (own == disc().end() || !find(name, what) || whole(what.size) > whole(own->second.size))
                    return true;
            }
            const uint32_t room = whole(what.size);
            std::vector<char> bytes(room, 0);
            if (what.data)
                std::memcpy(bytes.data(), what.data->data(), what.size);
            else
            {
                std::ifstream in(what.file, std::ios::binary);
                in.read(bytes.data(), what.size);
                if (in.gcount() <= 0)
                    addLog("[mods] could not read " + utf8(what.file));
            }
            if (to >= PS2_RAM_SIZE || room > PS2_RAM_SIZE - to)
                return true;
            std::memcpy(ram() + to, bytes.data(), room);
            addLog("[mods] replaced " + name + (what.data ? "" : " with " + utf8(what.file)));
            setResult(call, room);
            const br3_file file{name.c_str(), to, what.size, 1};
            runFile(file);
            return false;
        }

        void afterLoad(br3_call &call)
        {
            if (static_cast<int32_t>(result(call)) < 0)
                return;
            const std::string name = text(argument(call, 0));
            const auto own = disc().find(name);
            const br3_file file{name.c_str(), argument(call, 1) & 0x1FFFFFFFu, own == disc().end() ? 0 : own->second.size, 0};
            runFile(file);
        }
    }

    size_t addFolder(Mod &mod)
    {
        const fs::path folder = mod.path / "files";
        std::error_code error;
        size_t count = addFolders(mod);
        for (fs::recursive_directory_iterator it(folder, error), end; !error && it != end; it.increment(error))
        {
            std::error_code ignored;
            const std::string name = plain(utf8(it->path().lexically_relative(folder)));
            if (!it->is_regular_file(ignored) || name.ends_with(".txt") || name.rfind("str/", 0) == 0)
                continue;
            Change change{&mod, it->path()};
            change.folder = true;
            std::lock_guard lock(g_lock);
            g_changes[name].push_back(std::move(change)); // the mods come in their order
            ++count;
        }
        return count;
    }

    void installFiles()
    {
        if (!addHook(kFileSize, &tellSize, nullptr) || !addHook(kFileExactSize, &tellExactSize, nullptr) ||
            !addHook(kFileIsThere, &isThere, nullptr) || !addHook(kFileLoad, &load, &afterLoad))
            addLog("[mods] the functions for files were not found");
    }

    int copyGameFiles(const char *from, const char *to) { return copyFiles(from, to); }
    void replaceFromFolder(Mod &mod, const std::string &name, const fs::path &file)
    {
        Change change{&mod, file};
        change.folder = true;
        std::lock_guard lock(g_lock);
        g_changes[plain(name)].push_back(std::move(change));
    }
    uint32_t readGameFile(const char *name, void *to, uint32_t size) { return readFile(name, to, size); }

    void fillFiles(br3_mod_api &api)
    {
        api.replace_file = &replaceFile;
        api.replace_file_data = &replaceFileData;
        api.read_file = &readFile;
        api.copy_files = &copyFiles;
    }
}
