// Pictures (.png) and models (.obj) that mods bring along, made ready for drawing.
#include "places.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_surface.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <fstream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace br3_mods::game
{
    namespace
    {
        constexpr int kBiggest = 256;          // of an image, in the video memory
        constexpr size_t kMostTriangles = 4000; // of a model
        std::deque<Image> g_images;            // number 1 is the first
        std::map<fs::path, int> g_known;

        int powerOfTwo(int size)
        {
            int out = 8;
            while (out < size && out < kBiggest)
                out *= 2;
            return out;
        }

        // Each new point is the middle of the area that it stands for.
        std::vector<uint8_t> resized(const uint8_t *from, int width, int height, int stride, int newWidth, int newHeight)
        {
            std::vector<uint8_t> out(static_cast<size_t>(newWidth) * static_cast<size_t>(newHeight) * 4);
            const float stepX = static_cast<float>(width) / static_cast<float>(newWidth), stepY = static_cast<float>(height) / static_cast<float>(newHeight);
            for (int y = 0; y < newHeight; ++y)
                for (int x = 0; x < newWidth; ++x)
                {
                    const int left = static_cast<int>(static_cast<float>(x) * stepX), top = static_cast<int>(static_cast<float>(y) * stepY);
                    const int right = std::clamp(static_cast<int>(static_cast<float>(x + 1) * stepX), left + 1, std::max(width, left + 1));
                    const int bottom = std::clamp(static_cast<int>(static_cast<float>(y + 1) * stepY), top + 1, std::max(height, top + 1));
                    uint64_t color[3]{}, solid = 0, count = 0;
                    for (int j = top; j < bottom && j < height; ++j)
                        for (int i = left; i < right && i < width; ++i, ++count)
                        {
                            const uint8_t *const p = from + j * stride + i * 4;
                            for (int c = 0; c < 3; ++c)
                                color[c] += static_cast<uint64_t>(p[c]) * p[3];
                            solid += p[3];
                        }
                    uint8_t *const to = out.data() + (static_cast<size_t>(y) * static_cast<size_t>(newWidth) + static_cast<size_t>(x)) * 4;
                    for (int c = 0; c < 3; ++c)
                        to[c] = solid ? static_cast<uint8_t>(color[c] / solid) : 0;
                    to[3] = count ? static_cast<uint8_t>((solid / count * 128 + 127) / 255) : 0;
                }
            return out;
        }

        struct Look
        {
            uint32_t color = 0xFFFFFFFFu;
            int image = 0;
        };

        std::string rest(std::istringstream &line)
        {
            std::string text;
            std::getline(line, text);
            const size_t begin = text.find_first_not_of(" \t"), end = text.find_last_not_of(" \t\r");
            return begin == std::string::npos ? std::string() : text.substr(begin, end - begin + 1);
        }

        // Pictures lie next to the model, whatever folder the program wrote into the file. Nothing outside the mod's folder is opened.
        std::map<std::string, Look> readLooks(const fs::path &file, std::string &problem)
        {
            std::map<std::string, Look> looks;
            std::ifstream in(file);
            std::string text, key, name;
            while (std::getline(in, text))
            {
                std::istringstream line(text);
                if (!(line >> key))
                    continue;
                if (key == "newmtl")
                    looks[name = rest(line)] = {};
                else if (key == "Kd")
                {
                    float part[3]{1, 1, 1};
                    line >> part[0] >> part[1] >> part[2];
                    uint32_t color = 0xFF000000u;
                    for (int i = 0; i < 3; ++i) // a file has them linear
                        color |= static_cast<uint32_t>(std::lround(std::pow(std::clamp(part[i], 0.0f, 1.0f), 1 / 2.2f) * 255)) << (8 * i);
                    looks[name].color = color;
                }
                else if (key == "map_Kd")
                {
                    std::string path = rest(line);
                    std::replace(path.begin(), path.end(), '\\', '/');
                    looks[name].image = loadImage(file.parent_path() / fromUtf8(path.c_str()).filename(), problem);
                }
            }
            for (auto &[ignored, look] : looks)
                if (look.image)
                    look.color = 0xFFFFFFFFu;
            return looks;
        }

        // "3/1/2": place, place in the picture, normal. They count from 1, or from the end below 0.
        int numbered(const std::string &text, int which, size_t count)
        {
            size_t at = 0;
            for (int i = 0; i < which; ++i)
                if ((at = text.find('/', at)) == std::string::npos || ++at >= text.size())
                    return -1;
            const long number = std::strtol(text.c_str() + at, nullptr, 10);
            const long place = number > 0 ? number - 1 : number < 0 ? static_cast<long>(count) + number : -1;
            return place >= 0 && place < static_cast<long>(count) ? static_cast<int>(place) : -1;
        }
    }

    int addImage(Image image)
    {
        g_images.push_back(std::move(image));
        return static_cast<int>(g_images.size());
    }

    Image *image(int number) { return number > 0 && static_cast<size_t>(number) <= g_images.size() ? &g_images[static_cast<size_t>(number) - 1] : nullptr; }

    int loadImage(const fs::path &file, std::string &problem)
    {
        if (const auto known = g_known.find(file); known != g_known.end())
            return known->second;
        SDL_Surface *const loaded = SDL_LoadPNG(utf8(file).c_str());
        SDL_Surface *const picture = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32) : nullptr;
        SDL_DestroySurface(loaded);
        if (!picture)
        {
            problem = utf8(file.filename()) + " is not a .png that can be read";
            return 0;
        }
        Image made{powerOfTwo(picture->w), powerOfTwo(picture->h)};
        made.pixels = resized(static_cast<const uint8_t *>(picture->pixels), picture->w, picture->h, picture->pitch, made.width, made.height);
        SDL_DestroySurface(picture);
        return g_known[file] = addImage(std::move(made));
    }

    std::shared_ptr<const Shape> loadShape(const fs::path &file, std::string &problem)
    {
        std::ifstream in(file);
        if (!in)
        {
            problem = "there is no " + utf8(file.filename());
            return nullptr;
        }
        std::vector<std::array<float, 3>> places, normals;
        std::vector<std::array<float, 2>> textures;
        std::map<std::string, Look> looks;
        std::map<std::string, size_t> parts;
        auto shape = std::make_shared<Shape>();
        size_t part = SIZE_MAX, triangles = 0;
        std::string text, key;
        const auto use = [&](const std::string &material)
        {
            const auto [found, added] = parts.emplace(material, shape->size());
            if (added)
            {
                const auto look = looks.find(material);
                shape->push_back(look == looks.end() ? ModelPart{} : ModelPart{look->second.image, look->second.color});
            }
            part = found->second;
        };
        while (std::getline(in, text))
        {
            std::istringstream line(text);
            if (!(line >> key))
                continue;
            if (key == "v" || key == "vn")
            {
                std::array<float, 3> one{};
                line >> one[0] >> one[1] >> one[2];
                (key == "v" ? places : normals).push_back(one);
            }
            else if (key == "vt")
            {
                std::array<float, 2> one{};
                line >> one[0] >> one[1];
                textures.push_back(one);
            }
            else if (key == "mtllib")
                looks = readLooks(file.parent_path() / fromUtf8(rest(line).c_str()).filename(), problem);
            else if (key == "usemtl")
                use(rest(line));
            else if (key == "f")
            {
                if (part == SIZE_MAX)
                    use("");
                std::vector<Point> corners;
                bool hasNormals = true;
                for (std::string corner; line >> corner;)
                {
                    const int place = numbered(corner, 0, places.size());
                    if (place < 0)
                    {
                        problem = utf8(file.filename()) + " names a point that it does not have";
                        return nullptr;
                    }
                    Point one;
                    std::copy_n(places[static_cast<size_t>(place)].begin(), 3, one.place);
                    if (const int texture = numbered(corner, 1, textures.size()); texture >= 0)
                        one.texture[0] = textures[static_cast<size_t>(texture)][0], one.texture[1] = 1 - textures[static_cast<size_t>(texture)][1];
                    if (const int normal = numbered(corner, 2, normals.size()); normal >= 0)
                        std::copy_n(normals[static_cast<size_t>(normal)].begin(), 3, one.normal);
                    else
                        hasNormals = false;
                    corners.push_back(one);
                }
                for (size_t i = 2; i < corners.size(); ++i)
                {
                    Point three[3]{corners[0], corners[i - 1], corners[i]};
                    if (!hasNormals)
                    {
                        float a[3], b[3];
                        for (int c = 0; c < 3; ++c)
                            a[c] = three[1].place[c] - three[0].place[c], b[c] = three[2].place[c] - three[0].place[c];
                        const float n[3]{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
                        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                        for (Point &one : three)
                            for (int c = 0; c < 3; ++c)
                                one.normal[c] = length > 0 ? n[c] / length : 0;
                    }
                    if (++triangles > kMostTriangles)
                    {
                        problem = utf8(file.filename()) + " has more than " + std::to_string(kMostTriangles) + " triangles";
                        return nullptr;
                    }
                    (*shape)[part].points.insert((*shape)[part].points.end(), std::begin(three), std::end(three));
                }
            }
        }
        if (!triangles)
        {
            problem = utf8(file.filename()) + " has no faces";
            return nullptr;
        }
        return shape;
    }
}
