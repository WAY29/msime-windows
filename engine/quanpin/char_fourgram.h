#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace quanpin
{
struct CharacterModel
{
    static constexpr const char *relative_path = "models/char4/zh-chat.fast";
    static bool installed(const std::filesystem::path &root)
    {
        std::error_code error;
        return std::filesystem::file_size(root / relative_path, error) == 91638922;
    }

    // 状态 0 是无上文的单字表，1 是句首。其余状态表示至多三个汉字，缺项时回退到较短后缀。
    struct State
    {
        uint32_t first = 0, count = 0, suffix = 0;
        float bo = 0, end = 0;
    };
    struct Edge
    {
        uint32_t to = 0;
        float score = -11.25f;
    };
    std::vector<State> states;
    std::vector<Edge> edges;
    std::vector<uint16_t> symbols;
    void load(const std::filesystem::path &file)
    {
        static_assert(sizeof(State) == 20 && sizeof(Edge) == 8);
        std::ifstream f(file, std::ios::binary | std::ios::ate);
        const std::streamoff bytes = f.tellg();
        f.seekg(0);
        uint32_t lens[3]{};
        f.read((char *)lens, sizeof lens);
        const auto expected =
            sizeof lens + uint64_t(lens[1]) * sizeof(State) + uint64_t(lens[2]) * (sizeof(Edge) + sizeof(uint16_t));
        if (!f || lens[0] != 0x4d534d31 || lens[1] < 2 || lens[1] > 5000000 || lens[2] < 65536 || lens[2] > 16000000 ||
            bytes != static_cast<std::streamoff>(expected))
            throw std::runtime_error("bad model");
        states.resize(lens[1]);
        edges.resize(lens[2]);
        symbols.resize(lens[2]);
        f.read((char *)states.data(), states.size() * sizeof(State));
        f.read((char *)edges.data(), edges.size() * sizeof(Edge));
        f.read((char *)symbols.data(), symbols.size() * sizeof(uint16_t));
        if (!f)
            throw std::runtime_error("truncated");
        for (size_t i = 0; i < states.size(); ++i)
        {
            const auto &s = states[i];
            if ((i && s.suffix >= i) || uint64_t(s.first) + s.count > edges.size() || !std::isfinite(s.bo) ||
                !std::isfinite(s.end))
                throw std::runtime_error("bad state");
            if (s.count > 8 && !std::is_sorted(symbols.begin() + s.first, symbols.begin() + s.first + s.count))
                throw std::runtime_error("unordered transitions");
        }
        for (const auto &e : edges)
            if (e.to >= states.size() || !std::isfinite(e.score))
                throw std::runtime_error("bad transition");
    }
    float step(uint32_t &state, uint16_t c) const
    {
        float v = 0;
        while (state)
        {
            const auto &s = states[state];
            const uint16_t *row = symbols.data() + s.first, *end = row + s.count;
            const uint16_t *it = s.count <= 8 ? std::find(row, end, c) : std::lower_bound(row, end, c);
            if (it != end && *it == c)
            {
                const auto &e = edges[s.first + (it - row)];
                state = e.to;
                return v + e.score;
            }
            v += s.bo;
            state = s.suffix;
        }
        const auto &e = edges[c];
        state = e.to;
        return v + e.score;
    }
};
} // namespace quanpin
