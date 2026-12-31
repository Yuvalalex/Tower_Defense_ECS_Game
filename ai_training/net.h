// A small actor-critic network (two hidden layers, no libraries) with its own gradients and Adam.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
#include "sim.h"

namespace gd {
struct Net {
    static constexpr int H = 128;
    int in = 0, out = 0;
    std::vector<float> p;               // W1, b1, W2, b2, Wp, bp, Wv, bv

    Net() = default;
    Net(int in_, int out_, std::uint64_t seed) : in(in_), out(out_), p(static_cast<std::size_t>(size())) {
        Rng rng(seed);
        const auto fill = [&](int at, int n, float bound) { for (int i = 0; i < n; ++i) p[at + i] = (2 * rng.uniform() - 1) * bound; };
        fill(w1(), in * H, std::sqrt(6.f / (in + H)) * 1.5f);
        fill(w2(), H * H, std::sqrt(6.f / (H + H)));
        fill(wp(), H * out, 0.01f);
        fill(wv(), H, 0.05f);
    }
    int w1() const { return 0; }
    int b1() const { return in * H; }
    int w2() const { return b1() + H; }
    int b2() const { return w2() + H * H; }
    int wp() const { return b2() + H; }
    int bp() const { return wp() + H * out; }
    int wv() const { return bp() + out; }
    int bv() const { return wv() + H; }
    int size() const { return bv() + 1; }

    struct Pass { float h1[H], h2[H], logits[DefActions], value; };

    void forward(const float* x, Pass& s) const {
        const float* q = p.data();
        for (int j = 0; j < H; ++j) s.h1[j] = q[b1() + j];
        for (int i = 0; i < in; ++i) if (const float v = x[i]; v != 0.f) { const float* w = q + i * H; for (int j = 0; j < H; ++j) s.h1[j] += v * w[j]; }
        for (int j = 0; j < H; ++j) s.h1[j] = std::max(0.f, s.h1[j]);
        for (int j = 0; j < H; ++j) s.h2[j] = q[b2() + j];
        for (int i = 0; i < H; ++i) if (const float v = s.h1[i]; v != 0.f) { const float* w = q + w2() + i * H; for (int j = 0; j < H; ++j) s.h2[j] += v * w[j]; }
        for (int j = 0; j < H; ++j) s.h2[j] = std::max(0.f, s.h2[j]);
        for (int k = 0; k < out; ++k) s.logits[k] = q[bp() + k];
        for (int i = 0; i < H; ++i) if (const float v = s.h2[i]; v != 0.f) { const float* w = q + wp() + i * out; for (int k = 0; k < out; ++k) s.logits[k] += v * w[k]; }
        s.value = q[bv()];
        for (int i = 0; i < H; ++i) s.value += s.h2[i] * q[wv() + i];
    }

    // Adds d(loss)/d(parameters) to g, given d(loss)/d(logits) and d(loss)/d(value).
    void backward(const float* x, const Pass& s, const float* dLogits, float dValue, float* g) const {
        const float* q = p.data();
        float d2[H], d1[H];
        for (int i = 0; i < H; ++i) {
            d2[i] = 0;
            if (s.h2[i] <= 0) continue;
            float sum = dValue * q[wv() + i];
            const float* w = q + wp() + i * out;
            float* gw = g + wp() + i * out;
            const float h = s.h2[i];
#ifdef _OPENMP
#pragma omp simd reduction(+ : sum)
#endif
            for (int k = 0; k < out; ++k) { sum += dLogits[k] * w[k]; gw[k] += h * dLogits[k]; }
            g[wv() + i] += h * dValue;
            d2[i] = sum;
        }
        for (int k = 0; k < out; ++k) g[bp() + k] += dLogits[k];
        g[bv()] += dValue;
        for (int i = 0; i < H; ++i) {
            d1[i] = 0;
            if (s.h1[i] <= 0) continue;
            float sum = 0;
            const float* w = q + w2() + i * H;
            float* gw = g + w2() + i * H;
            const float h = s.h1[i];
#ifdef _OPENMP
#pragma omp simd reduction(+ : sum)
#endif
            for (int j = 0; j < H; ++j) { sum += d2[j] * w[j]; gw[j] += h * d2[j]; }
            d1[i] = sum;
        }
        for (int j = 0; j < H; ++j) { g[b2() + j] += d2[j]; g[b1() + j] += d1[j]; }
        for (int i = 0; i < in; ++i) if (const float v = x[i]; v != 0.f) { float* gw = g + i * H; for (int j = 0; j < H; ++j) gw[j] += v * d1[j]; }
    }

    void save(const std::string& path) const {
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) throw std::runtime_error("cannot write " + path);
        const int head[3]{0x47444E31, in, out};
        const bool ok = std::fwrite(head, sizeof head, 1, f) == 1 && std::fwrite(p.data(), sizeof(float), p.size(), f) == p.size();
        if (std::fclose(f) != 0 || !ok) throw std::runtime_error("cannot write " + path);
    }
    static Net load(const std::string& path) {
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) throw std::runtime_error("cannot read " + path);
        int head[3]{};
        Net n;
        bool ok = std::fread(head, sizeof head, 1, f) == 1 && head[0] == 0x47444E31 && head[1] == ObsSize && head[2] > 0 && head[2] <= DefActions;
        if (ok) { n = Net(head[1], head[2], 1); ok = std::fread(n.p.data(), sizeof(float), n.p.size(), f) == n.p.size(); }
        std::fclose(f);
        if (!ok) throw std::runtime_error("not a network for this observation: " + path);
        return n;
    }
};

// Turns logits into probabilities over the legal actions only.
inline void softmax(const float* logits, const std::uint8_t* mask, int n, float* prob) {
    float top = -1e30f, sum = 0;
    for (int i = 0; i < n; ++i) if (mask[i]) top = std::max(top, logits[i]);
    for (int i = 0; i < n; ++i) sum += prob[i] = mask[i] ? std::exp(logits[i] - top) : 0.f;
    for (int i = 0; i < n; ++i) prob[i] /= sum;
}
inline int sample(const float* prob, int n, Rng& rng) {
    float u = rng.uniform();
    int last = 0;
    for (int i = 0; i < n; ++i) if (prob[i] > 0) { last = i; if ((u -= prob[i]) < 0) return i; }
    return last;
}
} // namespace gd
