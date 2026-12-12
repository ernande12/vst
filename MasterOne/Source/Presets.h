#pragma once
#include <vector>
#include <string>
#include <algorithm>

// 20 estilos x 3 intensidades (Suave / Equilibrado / Forte) = 60 presets
struct PresetData { std::string name; float graves, brilho, punch, largura, volume; };

inline const std::vector<PresetData>& getPresets()
{
    struct Base { const char* n; float g, b, p, w, v; };
    static const Base bases[] = {
        { "Pop",        55, 62, 55, 60, 62 },
        { "Rock",       58, 56, 68, 55, 66 },
        { "Metal",      52, 64, 76, 58, 72 },
        { "EDM",        66, 66, 72, 74, 78 },
        { "House",      62, 58, 66, 68, 72 },
        { "Techno",     64, 54, 70, 62, 74 },
        { "Trap",       76, 60, 70, 62, 74 },
        { "Hip-Hop",    68, 55, 64, 52, 68 },
        { "Funk",       78, 56, 74, 54, 76 },
        { "Sertanejo",  50, 64, 55, 62, 64 },
        { "Forro",      52, 60, 58, 58, 64 },
        { "Pagode",     54, 58, 52, 56, 60 },
        { "Samba",      52, 56, 50, 58, 58 },
        { "MPB",        46, 52, 40, 58, 48 },
        { "Jazz",       44, 48, 34, 56, 42 },
        { "Classica",   40, 46, 26, 66, 34 },
        { "Lo-fi",      58, 34, 42, 46, 50 },
        { "Gospel",     50, 58, 52, 62, 60 },
        { "R&B",        62, 56, 48, 60, 58 },
        { "Reggae",     66, 48, 50, 54, 56 }
    };

    static const std::vector<PresetData> all = []
    {
        auto cl = [](float x) { return std::min(100.f, std::max(0.f, x)); };
        const char* nomes[3] = { "Suave", "Equilibrado", "Forte" };
        std::vector<PresetData> r;
        for (auto& b : bases)
            for (int i = 0; i < 3; ++i)
            {
                const float k = (float) (i - 1);
                r.push_back({ std::string(b.n) + " - " + nomes[i],
                              cl(b.g + k * 2.f), cl(b.b + k * 3.f), cl(b.p + k * 10.f),
                              cl(b.w + k * 2.f), cl(b.v + k * 8.f) });
            }
        return r;
    }();
    return all;
}
