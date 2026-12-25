// Small WAV reader/writer for the tests and the renderer: 16/24/32-bit PCM and 32-bit float in, float out.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct Wav
{
    double sampleRate = 0;
    std::vector<std::vector<float>> ch;

    bool read (const std::string& path)
    {
        std::vector<unsigned char> d;
        if (FILE* f = std::fopen (path.c_str(), "rb"))
        {
            unsigned char buf[65536];
            size_t n;
            while ((n = std::fread (buf, 1, sizeof buf, f)) > 0) d.insert (d.end(), buf, buf + n);
            std::fclose (f);
        }
        if (d.size() < 44 || std::memcmp (&d[0], "RIFF", 4) != 0 || std::memcmp (&d[8], "WAVE", 4) != 0) return false;
        auto u16 = [&] (size_t o) { return static_cast<uint32_t> (d[o] | (d[o + 1] << 8)); };
        auto u32 = [&] (size_t o) { return u16 (o) | (u16 (o + 2) << 16); };
        uint32_t format = 0, channels = 0, bits = 0;
        for (size_t p = 12; p + 8 <= d.size();)
        {
            const size_t size = u32 (p + 4), body = p + 8;
            if (std::memcmp (&d[p], "fmt ", 4) == 0 && size >= 16 && body + size <= d.size())
            {
                format = u16 (body); channels = u16 (body + 2); sampleRate = u32 (body + 4); bits = u16 (body + 14);
                if (format == 0xfffe && size >= 26) format = u16 (body + 24);
            }
            else if (std::memcmp (&d[p], "data", 4) == 0)
            {
                const size_t bytes = bits / 8;
                if (channels == 0 || channels > 8 || bytes < 2 || bytes > 4 || (format != 1 && format != 3)) return false;
                if (format == 3 && bits != 32) return false;
                const size_t frames = std::min (size, d.size() - body) / (bytes * channels);
                ch.assign (channels, std::vector<float> (frames));
                for (size_t i = 0; i < frames; ++i)
                    for (size_t c = 0; c < channels; ++c)
                    {
                        const size_t o = body + (i * channels + c) * bytes;
                        if (format == 3) { const uint32_t v = u32 (o); std::memcpy (&ch[c][i], &v, 4); }
                        else
                        {
                            uint32_t v = 0;
                            for (size_t b = 0; b < bytes; ++b) v |= static_cast<uint32_t> (d[o + b]) << (8 * (b + 4 - bytes));
                            ch[c][i] = static_cast<float> (static_cast<int32_t> (v) / 2147483648.0);
                        }
                    }
                return frames > 0;
            }
            p = body + size + (size & 1);
        }
        return false;
    }

    bool write (const std::string& path) const
    {
        FILE* f = std::fopen (path.c_str(), "wb");
        if (f == nullptr) return false;
        const uint32_t c = static_cast<uint32_t> (ch.size()), n = static_cast<uint32_t> (ch[0].size()), r = static_cast<uint32_t> (sampleRate);
        auto w32 = [f] (uint32_t v) { for (int i = 0; i < 4; ++i) std::fputc (static_cast<int> ((v >> (8 * i)) & 255), f); };
        auto w16 = [f] (uint32_t v) { for (int i = 0; i < 2; ++i) std::fputc (static_cast<int> ((v >> (8 * i)) & 255), f); };
        std::fwrite ("RIFF", 1, 4, f); w32 (36 + n * c * 4); std::fwrite ("WAVEfmt ", 1, 8, f);
        w32 (16); w16 (3); w16 (c); w32 (r); w32 (r * c * 4); w16 (c * 4); w16 (32);
        std::fwrite ("data", 1, 4, f); w32 (n * c * 4);
        for (uint32_t i = 0; i < n; ++i) for (auto& x : ch) { uint32_t v; std::memcpy (&v, &x[i], 4); w32 (v); }
        return std::fclose (f) == 0;
    }
};
