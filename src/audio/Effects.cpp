#include "audio/Effects.h"
#include "audio/Circuit.h"
#include "audio/CircuitLibrary.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ft
{

namespace
{
    constexpr double pi = std::numbers::pi;

    float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

    Biquad normalised (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        Biquad c;
        c.b0 = static_cast<float> (b0 / a0);
        c.b1 = static_cast<float> (b1 / a0);
        c.b2 = static_cast<float> (b2 / a0);
        c.a1 = static_cast<float> (a1 / a0);
        c.a2 = static_cast<float> (a2 / a0);
        return c;
    }

    double limitHz (double sampleRate, double hz) { return std::clamp (hz, 10.0, sampleRate * 0.45); }

    // Freeverb (Jezar at Dreampoint, gemeinfrei): Laengen bei 44,1 kHz
    constexpr std::array<int, 8> combTuning { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    constexpr std::array<int, 4> allpassTuning { 556, 441, 341, 225 };
    constexpr int stereoSpread = 23;

    constexpr double chorusBaseMs = 12.0;
    constexpr double chorusMaxMs = 40.0;
    constexpr double delayMaxMs = 2100.0;

    /** Lineare Interpolation in einem Ringpuffer: Wert `delay` Samples vor `pos`. */
    float readDelayed (const std::vector<float>& buf, int pos, float delay) noexcept
    {
        const auto size = static_cast<int> (buf.size());
        auto read = static_cast<float> (pos) - delay;
        while (read < 0.0f)
            read += static_cast<float> (size);
        const auto i = static_cast<int> (read);
        const auto frac = read - static_cast<float> (i);
        const auto a = buf[static_cast<size_t> (i % size)];
        const auto b = buf[static_cast<size_t> ((i + 1) % size)];
        return a + (b - a) * frac;
    }

    using P = EffectParamSpec;
    constexpr P none { "", 0.0f, 0.0f, 0.0f };

    // Overdrive/Distortion/Fuzz teilen sich die Regler, nur Startwerte und Kennlinie unterscheiden sich
    EffectTypeSpec driveSpec (EffectType t, const char* id, float gain, float tone, float level)
    {
        return { t, id, 4, { P { "gainDb", 0.0f, 40.0f, gain }, P { "tone", 0.0f, 1.0f, tone },
                             P { "levelDb", -24.0f, 6.0f, level }, P { "blend", 0.0f, 1.0f, 0.0f }, none } };
    }
}

// ---------- Modultypen

const std::vector<EffectTypeSpec>& effectTypes()
{
    static const std::vector<EffectTypeSpec> types {
        { EffectType::compressor, "compressor", 5,
          { P { "thresholdDb", -60.0f, 0.0f, -24.0f }, P { "ratio", 1.0f, 20.0f, 4.0f }, P { "attackMs", 0.1f, 100.0f, 5.0f },
            P { "releaseMs", 10.0f, 1000.0f, 150.0f }, P { "makeupDb", 0.0f, 24.0f, 6.0f } } },
        driveSpec (EffectType::overdrive, "overdrive", 18.0f, 0.5f, -6.0f),
        driveSpec (EffectType::distortion, "distortion", 26.0f, 0.55f, -10.0f),
        driveSpec (EffectType::fuzz, "fuzz", 30.0f, 0.5f, -12.0f),
        { EffectType::eq, "eq", 4,
          { P { "bassDb", -12.0f, 12.0f, 0.0f }, P { "midDb", -12.0f, 12.0f, 0.0f }, P { "midHz", 200.0f, 4000.0f, 800.0f },
            P { "trebleDb", -12.0f, 12.0f, 0.0f }, none } },
        { EffectType::chorus, "chorus", 3,
          { P { "rateHz", 0.1f, 5.0f, 0.8f }, P { "depthMs", 0.0f, 10.0f, 3.0f }, P { "mix", 0.0f, 1.0f, 0.5f }, none, none } },
        { EffectType::delay, "delay", 3,
          { P { "timeMs", 20.0f, 2000.0f, 350.0f }, P { "feedback", 0.0f, 0.95f, 0.35f }, P { "mix", 0.0f, 1.0f, 0.3f }, none, none } },
        { EffectType::reverb, "reverb", 3,
          { P { "size", 0.0f, 1.0f, 0.6f }, P { "damping", 0.0f, 1.0f, 0.4f }, P { "mix", 0.0f, 1.0f, 0.25f }, none, none } },
        { EffectType::phaser, "phaser", 4,
          { P { "rateHz", 0.05f, 5.0f, 0.5f }, P { "depth", 0.0f, 1.0f, 0.7f }, P { "feedback", 0.0f, 0.9f, 0.4f },
            P { "mix", 0.0f, 1.0f, 0.5f }, none } },
        { EffectType::flanger, "flanger", 5,
          { P { "rateHz", 0.05f, 5.0f, 0.25f }, P { "depthMs", 0.0f, 5.0f, 2.0f }, P { "delayMs", 0.2f, 10.0f, 1.0f },
            P { "feedback", -0.95f, 0.95f, 0.5f }, P { "mix", 0.0f, 1.0f, 0.5f } } },
        { EffectType::octaver, "octaver", 5,
          { P { "dry", 0.0f, 1.0f, 1.0f }, P { "down1", 0.0f, 1.0f, 0.7f }, P { "down2", 0.0f, 1.0f, 0.0f },
            P { "up", 0.0f, 1.0f, 0.0f }, P { "tone", 0.0f, 1.0f, 0.5f } } },
        { EffectType::wah, "wah", 5,
          { P { "position", 0.0f, 1.0f, 0.5f }, P { "resonance", 0.5f, 10.0f, 4.0f }, P { "auto", 0.0f, 1.0f, 0.0f },
            P { "sensitivity", 0.0f, 1.0f, 0.5f }, P { "levelDb", -12.0f, 12.0f, 0.0f } } },
        { EffectType::feedback, "feedback", 5,
          { P { "distanceM", 0.2f, 5.0f, 1.0f }, P { "amount", 0.0f, 1.0f, 0.7f }, P { "harmonic", 1.0f, 4.0f, 2.0f },
            P { "bloomS", 0.1f, 5.0f, 1.2f }, P { "tone", 0.0f, 1.0f, 0.4f } } },
        // Pedalschaltung (bauteilgenau): p1..p12 = Potis des Geraets (0..1), dazu Pegelkorrektur
        { EffectType::circuit, "circuit", 13,
          { P { "p1", 0.0f, 1.0f, 0.5f }, P { "p2", 0.0f, 1.0f, 0.5f }, P { "p3", 0.0f, 1.0f, 0.5f }, P { "p4", 0.0f, 1.0f, 0.5f },
            P { "p5", 0.0f, 1.0f, 0.5f }, P { "p6", 0.0f, 1.0f, 0.5f }, P { "p7", 0.0f, 1.0f, 0.5f }, P { "p8", 0.0f, 1.0f, 0.5f },
            P { "p9", 0.0f, 1.0f, 0.5f }, P { "p10", 0.0f, 1.0f, 0.5f }, P { "p11", 0.0f, 1.0f, 0.5f }, P { "p12", 0.0f, 1.0f, 0.5f },
            P { "levelDb", -24.0f, 12.0f, 0.0f } } },
    };
    return types;
}

const EffectTypeSpec& specFor (EffectType type)
{
    for (const auto& s : effectTypes())
        if (s.type == type)
            return s;
    return effectTypes().front();
}

std::optional<EffectType> effectTypeFromId (std::string_view id)
{
    for (const auto& s : effectTypes())
        if (id == s.id)
            return s.type;
    return std::nullopt;
}

EffectSlot EffectSlot::withDefaults (EffectType type, std::string id)
{
    EffectSlot s;
    s.id = std::move (id);
    s.type = type;
    const auto& spec = specFor (type);
    for (int i = 0; i < spec.numParams; ++i)
        s.values[static_cast<size_t> (i)] = spec.params[static_cast<size_t> (i)].def;
    return s;
}

EffectSlot EffectSlot::clamped() const
{
    auto s = *this;
    const auto& spec = specFor (type);
    for (size_t i = 0; i < s.values.size(); ++i)
    {
        if (static_cast<int> (i) >= spec.numParams)
            s.values[i] = 0.0f;
        else if (! std::isfinite (s.values[i]))
            s.values[i] = spec.params[i].def;
        else
            s.values[i] = std::clamp (s.values[i], spec.params[i].min, spec.params[i].max);
    }
    return s;
}

// ---------- Biquad

Biquad Biquad::lowShelf (double sampleRate, double hz, double gainDb)
{
    const auto a = std::pow (10.0, gainDb / 40.0);
    const auto w = 2.0 * pi * limitHz (sampleRate, hz) / sampleRate;
    const auto c = std::cos (w), s = std::sin (w);
    const auto alpha = s / 2.0 * std::sqrt (2.0); // Steilheit S = 1
    const auto sq = 2.0 * std::sqrt (a) * alpha;
    return normalised (a * ((a + 1) - (a - 1) * c + sq), 2 * a * ((a - 1) - (a + 1) * c), a * ((a + 1) - (a - 1) * c - sq),
                       (a + 1) + (a - 1) * c + sq, -2 * ((a - 1) + (a + 1) * c), (a + 1) + (a - 1) * c - sq);
}

Biquad Biquad::highShelf (double sampleRate, double hz, double gainDb)
{
    const auto a = std::pow (10.0, gainDb / 40.0);
    const auto w = 2.0 * pi * limitHz (sampleRate, hz) / sampleRate;
    const auto c = std::cos (w), s = std::sin (w);
    const auto alpha = s / 2.0 * std::sqrt (2.0);
    const auto sq = 2.0 * std::sqrt (a) * alpha;
    return normalised (a * ((a + 1) + (a - 1) * c + sq), -2 * a * ((a - 1) + (a + 1) * c), a * ((a + 1) + (a - 1) * c - sq),
                       (a + 1) - (a - 1) * c + sq, 2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - sq);
}

Biquad Biquad::peak (double sampleRate, double hz, double gainDb, double q)
{
    const auto a = std::pow (10.0, gainDb / 40.0);
    const auto w = 2.0 * pi * limitHz (sampleRate, hz) / sampleRate;
    const auto c = std::cos (w);
    const auto alpha = std::sin (w) / (2.0 * q);
    return normalised (1 + alpha * a, -2 * c, 1 - alpha * a, 1 + alpha / a, -2 * c, 1 - alpha / a);
}

Biquad Biquad::lowPass (double sampleRate, double hz, double q)
{
    const auto w = 2.0 * pi * limitHz (sampleRate, hz) / sampleRate;
    const auto c = std::cos (w);
    const auto alpha = std::sin (w) / (2.0 * q);
    return normalised ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + alpha, -2 * c, 1 - alpha);
}

Biquad Biquad::highPass (double sampleRate, double hz, double q)
{
    const auto w = 2.0 * pi * limitHz (sampleRate, hz) / sampleRate;
    const auto c = std::cos (w);
    const auto alpha = std::sin (w) / (2.0 * q);
    return normalised ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + alpha, -2 * c, 1 - alpha);
}

void Smoothed::prepare (double sampleRate, float value) noexcept
{
    coeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sampleRate)));
    current = target = value;
}

// ---------- Modul (Basis)

void EffectUnit::prepare (double sampleRate, int maxBlockSize)
{
    sr = std::max (8000.0, sampleRate);
    const auto size = static_cast<size_t> (std::max (1, maxBlockSize));
    env.assign (size, 0.0f);
    dryL.assign (size, 0.0f);
    dryR.assign (size, 0.0f);
    seen = 0; // Werte neu berechnen (Rate kann sich geaendert haben), dann Puffer mit den Zielwerten anlegen
    applyPending();
    onPrepare();
    onAmount.prepare (sr, pendingOn.load() ? 1.0f : 0.0f);
    prepared = true;
}

void EffectUnit::setTarget (bool on, const std::array<float, maxEffectParams>& values) noexcept
{
    for (size_t i = 0; i < values.size(); ++i)
        pendingValues[i].store (values[i], std::memory_order_relaxed);
    pendingOn.store (on, std::memory_order_relaxed);
    version.fetch_add (1, std::memory_order_release);
}

void EffectUnit::applyPending() noexcept
{
    const auto v = version.load (std::memory_order_acquire);
    if (v == seen)
        return;
    seen = v;
    EffectSlot s;
    s.type = type;
    for (size_t i = 0; i < s.values.size(); ++i)
        s.values[i] = pendingValues[i].load (std::memory_order_relaxed);
    onParameters (s.clamped().values);
    onAmount.target = pendingOn.load (std::memory_order_relaxed) ? 1.0f : 0.0f;
}

void EffectUnit::process (float* left, float* right, int n) noexcept
{
    if (! prepared || n <= 0)
        return;
    n = std::min (n, static_cast<int> (env.size()));
    applyPending();

    // Ein/Aus weich ueberblenden; ganz aus und eingeschwungen: nichts tun
    if (! isSend() && onAmount.target == 0.0f && onAmount.current < 1e-4f)
    {
        onAmount.current = 0.0f;
        return;
    }
    for (int i = 0; i < n; ++i)
        env[static_cast<size_t> (i)] = onAmount.next();

    if (isSend())
    {
        renderSend (left, right, env.data(), n);
        return;
    }

    std::copy (left, left + n, dryL.begin());
    std::copy (right, right + n, dryR.begin());
    render (left, right, n);
    for (int i = 0; i < n; ++i)
    {
        const auto e = env[static_cast<size_t> (i)];
        left[i] = dryL[static_cast<size_t> (i)] + (left[i] - dryL[static_cast<size_t> (i)]) * e;
        right[i] = dryR[static_cast<size_t> (i)] + (right[i] - dryR[static_cast<size_t> (i)]) * e;
    }
}

// ---------- Module

namespace
{
    class Compressor final : public EffectUnit
    {
    public:
        Compressor() : EffectUnit (EffectType::compressor) {}

    private:
        void onPrepare() override { envDb = 0.0f; }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            threshold = v[0];
            ratio = v[1];
            attack = static_cast<float> (std::exp (-1.0 / (v[2] / 1000.0 * sr)));
            release = static_cast<float> (std::exp (-1.0 / (v[3] / 1000.0 * sr)));
            makeup = dbToGain (v[4]);
        }

        void render (float* l, float* r, int n) noexcept override
        {
            // Pegel beider Kanaele gemeinsam (Stereobild bleibt), Absenkung mit Attack/Release geglaettet
            for (int i = 0; i < n; ++i)
            {
                const auto peak = std::max (std::abs (l[i]), std::abs (r[i]));
                const auto levelDb = 20.0f * std::log10 (std::max (peak, 1e-6f));
                const auto over = levelDb - threshold;
                const auto reduction = over > 0.0f ? over * (1.0f - 1.0f / ratio) : 0.0f;
                const auto coeff = reduction > envDb ? attack : release;
                envDb = reduction + coeff * (envDb - reduction);
                const auto g = makeup * dbToGain (-envDb);
                l[i] *= g;
                r[i] *= g;
            }
        }

        float threshold = -24.0f, ratio = 4.0f, attack = 0.0f, release = 0.0f, makeup = 1.0f, envDb = 0.0f;
    };

    /** Verzerrer mit je eigener Schaltungsidee (eigene Umsetzungen, keine Nachbildung bestimmter Geraete):
        Overdrive: Begrenzung nur auf dem hochpassgefilterten Signal, Tiefen laufen sauber daneben (Mitten-Buckel);
        Distortion: asymmetrische, haertere Begrenzung, Filter-Regler von dunkel bis offen;
        Fuzz: zwei Begrenzerstufen, Klangregelung als Ueberblendung Tiefpass/Hochpass (Mittensenke). */
    class Drive final : public EffectUnit
    {
    public:
        explicit Drive (EffectType t) : EffectUnit (t) {}

    private:
        void onPrepare() override
        {
            for (int ch = 0; ch < 2; ++ch)
                for (auto* b : { &pre[ch], &toneLp[ch], &fuzzLp[ch], &fuzzHp[ch] })
                    b->reset();
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            gain = dbToGain (v[0]);
            tone = v[1];
            level = dbToGain (v[2]);
            blend = v[3];
            for (int ch = 0; ch < 2; ++ch)
                switch (type)
                {
                    case EffectType::distortion:
                        pre[ch].setFrom (Biquad::highPass (sr, 60.0));
                        toneLp[ch].setFrom (Biquad::lowPass (sr, 500.0 * std::pow (2.0, tone * 4.3))); // 500 Hz .. 10 kHz
                        break;
                    case EffectType::fuzz:
                        pre[ch].setFrom (Biquad::highPass (sr, 40.0));
                        fuzzLp[ch].setFrom (Biquad::lowPass (sr, 1000.0, 0.5));
                        fuzzHp[ch].setFrom (Biquad::highPass (sr, 1000.0, 0.5));
                        break;
                    default:
                        pre[ch].setFrom (Biquad::highPass (sr, 400.0, 0.5)); // sanfte Flanke: Tiefen weniger verzerrt
                        toneLp[ch].setFrom (Biquad::lowPass (sr, 700.0 * std::pow (2.0, tone * 3.0))); // 700 Hz .. 5,6 kHz
                        break;
                }
        }

        float drive (int ch, float x) noexcept
        {
            switch (type)
            {
                case EffectType::distortion:
                {
                    const auto v = pre[ch].process (x) * gain;
                    const auto s = std::tanh (v + 0.25f) - std::tanh (0.25f); // asymmetrisch: gerade Obertoene
                    return toneLp[ch].process (std::clamp (s * 1.3f, -1.0f, 1.0f));
                }
                case EffectType::fuzz:
                {
                    const auto g = std::sqrt (gain);
                    const auto s1 = std::tanh (pre[ch].process (x) * g * 2.0f);
                    const auto s2 = std::clamp (s1 * g * 1.5f, -1.0f, 1.0f);
                    return fuzzLp[ch].process (s2) * (1.0f - tone) + fuzzHp[ch].process (s2) * tone;
                }
                default:
                {
                    const auto clipped = std::tanh (pre[ch].process (x) * gain);
                    return toneLp[ch].process (x * 0.5f + clipped);
                }
            }
        }

        void render (float* l, float* r, int n) noexcept override
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* x = ch == 0 ? l : r;
                for (int i = 0; i < n; ++i)
                    x[i] = drive (ch, x[i]) * level * (1.0f - blend) + x[i] * blend;
            }
        }

        std::array<Biquad, 2> pre, toneLp, fuzzLp, fuzzHp;
        float gain = 1.0f, tone = 0.5f, level = 1.0f, blend = 0.0f;
    };

    class Equalizer final : public EffectUnit
    {
    public:
        Equalizer() : EffectUnit (EffectType::eq) {}

    private:
        void onPrepare() override
        {
            for (auto& ch : bands)
                for (auto& b : ch)
                    b.reset();
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            for (auto& ch : bands)
            {
                ch[0].setFrom (Biquad::lowShelf (sr, 100.0, v[0]));
                ch[1].setFrom (Biquad::peak (sr, v[2], v[1], 0.8));
                ch[2].setFrom (Biquad::highShelf (sr, 3000.0, v[3]));
            }
        }

        void render (float* l, float* r, int n) noexcept override
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* x = ch == 0 ? l : r;
                auto& b = bands[static_cast<size_t> (ch)];
                for (int i = 0; i < n; ++i)
                    x[i] = b[2].process (b[1].process (b[0].process (x[i])));
            }
        }

        std::array<std::array<Biquad, 3>, 2> bands;
    };

    class Chorus final : public EffectUnit
    {
    public:
        Chorus() : EffectUnit (EffectType::chorus) {}

    private:
        void onPrepare() override
        {
            for (auto& b : buf)
                b.assign (static_cast<size_t> (chorusMaxMs / 1000.0 * sr) + 4, 0.0f);
            pos = 0;
            phase = 0.0;
            mix.prepare (sr, mix.target);
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            rateHz = v[0];
            depthMs = v[1];
            mix.target = v[2];
        }

        void render (float* l, float* r, int n) noexcept override
        {
            // Zwei modulierte Abgriffe, rechts um 90 Grad versetzt
            const auto size = static_cast<int> (buf[0].size());
            const auto step = 2.0 * pi * rateHz / sr;
            const auto base = static_cast<float> (chorusBaseMs / 1000.0 * sr);
            const auto depth = static_cast<float> (depthMs / 1000.0 * sr);
            for (int i = 0; i < n; ++i)
            {
                const auto m = mix.next();
                buf[0][static_cast<size_t> (pos)] = l[i];
                buf[1][static_cast<size_t> (pos)] = r[i];
                const auto dl = base + depth * 0.5f * (1.0f + static_cast<float> (std::sin (phase)));
                const auto dr = base + depth * 0.5f * (1.0f + static_cast<float> (std::sin (phase + pi / 2.0)));
                const auto wl = readDelayed (buf[0], pos, dl);
                const auto wr = readDelayed (buf[1], pos, dr);
                l[i] = l[i] * (1.0f - 0.5f * m) + wl * 0.7f * m;
                r[i] = r[i] * (1.0f - 0.5f * m) + wr * 0.7f * m;
                phase += step;
                if (phase > 2.0 * pi)
                    phase -= 2.0 * pi;
                pos = (pos + 1) % size;
            }
        }

        std::array<std::vector<float>, 2> buf;
        int pos = 0;
        double phase = 0.0;
        float rateHz = 0.8f, depthMs = 3.0f;
        Smoothed mix;
    };

    class Delay final : public EffectUnit
    {
    public:
        Delay() : EffectUnit (EffectType::delay) {}

    private:
        bool isSend() const noexcept override { return true; }

        void onPrepare() override
        {
            for (auto& b : buf)
                b.assign (static_cast<size_t> (delayMaxMs / 1000.0 * sr) + 4, 0.0f);
            pos = 0;
            damp = { 0.0f, 0.0f };
            samples.prepare (sr, samples.target);
            feedback.prepare (sr, feedback.target);
            mix.prepare (sr, mix.target);
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            samples.target = static_cast<float> (v[0] / 1000.0 * sr);
            feedback.target = v[1];
            mix.target = v[2];
        }

        void render (float*, float*, int) noexcept override {}

        void renderSend (float* l, float* r, const float* send, int n) noexcept override
        {
            // Send in die Leitung, Rueckkopplung mit leichter Hoehendaempfung
            const auto size = static_cast<int> (buf[0].size());
            for (int i = 0; i < n; ++i)
            {
                const auto d = samples.next();
                const auto fb = feedback.next();
                const auto m = mix.next();
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    auto* x = ch == 0 ? l : r;
                    auto& b = buf[ch];
                    const auto wet = readDelayed (b, pos, d);
                    damp[ch] += (wet - damp[ch]) * 0.45f;
                    b[static_cast<size_t> (pos)] = x[i] * send[i] + damp[ch] * fb;
                    x[i] += wet * m;
                }
                pos = (pos + 1) % size;
            }
        }

        std::array<std::vector<float>, 2> buf;
        int pos = 0;
        std::array<float, 2> damp { 0.0f, 0.0f };
        Smoothed samples, feedback, mix;
    };

    class Reverb final : public EffectUnit
    {
    public:
        Reverb() : EffectUnit (EffectType::reverb) {}

    private:
        bool isSend() const noexcept override { return true; }

        void onPrepare() override
        {
            const auto scale = sr / 44100.0;
            for (size_t ch = 0; ch < 2; ++ch)
            {
                for (size_t i = 0; i < combs[0].size(); ++i)
                    combs[ch][i] = { std::vector<float> (static_cast<size_t> ((combTuning[i] + static_cast<int> (ch) * stereoSpread) * scale), 0.0f), 0, 0.0f };
                for (size_t i = 0; i < allpasses[0].size(); ++i)
                    allpasses[ch][i] = { std::vector<float> (static_cast<size_t> ((allpassTuning[i] + static_cast<int> (ch) * stereoSpread) * scale), 0.0f), 0 };
            }
            mix.prepare (sr, mix.target);
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            roomFeedback = 0.7f + 0.28f * v[0];
            roomDamp = 0.4f * v[1];
            mix.target = v[2];
        }

        void render (float*, float*, int) noexcept override {}

        void renderSend (float* l, float* r, const float* send, int n) noexcept override
        {
            // Freeverb: Summe beider Kanaele als Send, Ausgang stereo
            constexpr float fixedGain = 0.015f;
            for (int i = 0; i < n; ++i)
            {
                const auto in = (l[i] + r[i]) * 0.5f * send[i] * fixedGain;
                const auto m = mix.next();
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    float out = 0.0f;
                    for (auto& c : combs[ch])
                    {
                        const auto y = c.buf[static_cast<size_t> (c.pos)];
                        c.store = y * (1.0f - roomDamp) + c.store * roomDamp;
                        c.buf[static_cast<size_t> (c.pos)] = in + c.store * roomFeedback;
                        c.pos = (c.pos + 1) % static_cast<int> (c.buf.size());
                        out += y;
                    }
                    for (auto& a : allpasses[ch])
                    {
                        const auto y = a.buf[static_cast<size_t> (a.pos)];
                        a.buf[static_cast<size_t> (a.pos)] = out + y * 0.5f;
                        a.pos = (a.pos + 1) % static_cast<int> (a.buf.size());
                        out = y - out;
                    }
                    (ch == 0 ? l : r)[i] += out * m * 3.0f;
                }
            }
        }

        struct Comb { std::vector<float> buf; int pos = 0; float store = 0.0f; };
        struct Allpass { std::vector<float> buf; int pos = 0; };
        std::array<std::array<Comb, 8>, 2> combs;
        std::array<std::array<Allpass, 4>, 2> allpasses;
        float roomFeedback = 0.84f, roomDamp = 0.2f;
        Smoothed mix;
    };
    /** Phaser: vier Allpaesse erster Ordnung je Kanal, Frequenz per LFO (rechts um 90 Grad versetzt), Rueckkopplung. */
    class Phaser final : public EffectUnit
    {
    public:
        Phaser() : EffectUnit (EffectType::phaser) {}

    private:
        void onPrepare() override
        {
            state = {};
            feedbackState = { 0.0f, 0.0f };
            coeff = { 0.0f, 0.0f };
            phase = 0.0;
            counter = 0;
            mix.prepare (sr, mix.target);
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            rateHz = v[0];
            depth = v[1];
            feedback = v[2];
            mix.target = v[3];
        }

        void render (float* l, float* r, int n) noexcept override
        {
            const auto step = 2.0 * pi * rateHz / sr;
            for (int i = 0; i < n; ++i)
            {
                if (counter++ % 16 == 0) // Koeffizienten alle 16 Samples (tan ist teuer)
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const auto lfo = 0.5 + 0.5 * std::sin (phase + ch * pi / 2.0);
                        const auto hz = std::min (200.0 * std::pow (2.0, depth * 4.0 * lfo), sr * 0.45);
                        const auto t = std::tan (pi * hz / sr);
                        coeff[static_cast<size_t> (ch)] = static_cast<float> ((t - 1.0) / (t + 1.0));
                    }
                const auto m = mix.next();
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    auto& x = (ch == 0 ? l : r)[i];
                    auto y = x + feedbackState[ch] * feedback;
                    for (auto& z : state[ch])
                    {
                        const auto out = coeff[ch] * y + z;
                        z = y - coeff[ch] * out;
                        y = out;
                    }
                    feedbackState[ch] = y;
                    x = x * (1.0f - 0.5f * m) + y * 0.5f * m;
                }
                phase += step;
                if (phase > 2.0 * pi)
                    phase -= 2.0 * pi;
            }
        }

        std::array<std::array<float, 4>, 2> state {};
        std::array<float, 2> feedbackState { 0.0f, 0.0f }, coeff { 0.0f, 0.0f };
        double phase = 0.0;
        unsigned counter = 0;
        float rateHz = 0.5f, depth = 0.7f, feedback = 0.4f;
        Smoothed mix;
    };

    /** Flanger: kurze, per LFO modulierte Verzoegerung mit Rueckkopplung (auch negativ), rechts um 90 Grad versetzt. */
    class Flanger final : public EffectUnit
    {
    public:
        Flanger() : EffectUnit (EffectType::flanger) {}

    private:
        void onPrepare() override
        {
            for (auto& b : buf)
                b.assign (static_cast<size_t> (0.02 * sr) + 4, 0.0f);
            pos = 0;
            phase = 0.0;
            mix.prepare (sr, mix.target);
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            rateHz = v[0];
            depthMs = v[1];
            delayMs = v[2];
            feedback = v[3];
            mix.target = v[4];
        }

        void render (float* l, float* r, int n) noexcept override
        {
            const auto size = static_cast<int> (buf[0].size());
            const auto step = 2.0 * pi * rateHz / sr;
            const auto msToSamples = static_cast<float> (sr / 1000.0);
            for (int i = 0; i < n; ++i)
            {
                const auto m = mix.next();
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    auto& x = (ch == 0 ? l : r)[i];
                    const auto lfo = 0.5f + 0.5f * static_cast<float> (std::sin (phase + static_cast<double> (ch) * pi / 2.0));
                    const auto d = std::max (1.0f, (delayMs + depthMs * lfo) * msToSamples);
                    const auto wet = readDelayed (buf[ch], pos, d);
                    buf[ch][static_cast<size_t> (pos)] = x + wet * feedback;
                    x = x * (1.0f - 0.5f * m) + wet * 0.5f * m;
                }
                pos = (pos + 1) % size;
                phase += step;
                if (phase > 2.0 * pi)
                    phase -= 2.0 * pi;
            }
        }

        std::array<std::vector<float>, 2> buf;
        int pos = 0;
        double phase = 0.0;
        float rateHz = 0.25f, depthMs = 2.0f, delayMs = 1.0f, feedback = 0.5f;
        Smoothed mix;
    };

    /** Octaver (einstimmig): Frequenzteiler wie bei analogen Octavern. Ein Flipflop schaltet bei jedem positiven
        Nulldurchgang des tiefpassgefilterten Signals um (halbe Frequenz = eine Oktave tiefer), ein zweites bei jedem
        Umschalten des ersten (zwei Oktaven tiefer); beide folgen der Huellkurve. Eine Oktave hoeher entsteht durch
        Gleichrichten. */
    class Octaver final : public EffectUnit
    {
    public:
        Octaver() : EffectUnit (EffectType::octaver) {}

    private:
        struct Channel
        {
            Biquad lp1, lp2, subLp, upHp;
            float env = 0.0f, ff1 = 1.0f, ff2 = 1.0f;
            bool armed = true; // nach einem negativen Wert bereit fuer den naechsten positiven Durchgang
        };

        void onPrepare() override
        {
            for (auto& c : ch)
                c = Channel {};
            onParameters (lastValues);
            attack = static_cast<float> (std::exp (-1.0 / (0.004 * sr)));
            release = static_cast<float> (std::exp (-1.0 / (0.06 * sr)));
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            lastValues = v;
            dry = v[0];
            down1 = v[1];
            down2 = v[2];
            up = v[3];
            for (auto& c : ch)
            {
                c.lp1.setFrom (Biquad::lowPass (sr, 500.0));
                c.lp2.setFrom (Biquad::lowPass (sr, 500.0));
                c.subLp.setFrom (Biquad::lowPass (sr, 200.0 * std::pow (2.0, v[4] * 3.5))); // 200 Hz .. 2,3 kHz
                c.upHp.setFrom (Biquad::highPass (sr, 60.0));
            }
        }

        void render (float* l, float* r, int n) noexcept override
        {
            for (size_t k = 0; k < 2; ++k)
            {
                auto& c = ch[k];
                auto* x = k == 0 ? l : r;
                for (int i = 0; i < n; ++i)
                {
                    const auto in = x[i];
                    const auto mag = std::abs (in);
                    c.env = mag + (mag > c.env ? attack : release) * (c.env - mag);
                    const auto fundamental = c.lp2.process (c.lp1.process (in));
                    const auto threshold = 0.05f * c.env + 1e-4f; // Hysterese gegen Flattern im Rauschen
                    if (fundamental < -threshold)
                        c.armed = true;
                    else if (c.armed && fundamental > threshold)
                    {
                        c.armed = false;
                        c.ff1 = -c.ff1;
                        if (c.ff1 > 0.0f)
                            c.ff2 = -c.ff2;
                    }
                    const auto sub = c.subLp.process ((c.ff1 * down1 + c.ff2 * down2) * c.env * 1.5f);
                    const auto octUp = c.upHp.process (mag) * up * 2.0f;
                    x[i] = in * dry + sub + octUp;
                }
            }
        }

        std::array<Channel, 2> ch;
        std::array<float, maxEffectParams> lastValues {};
        float dry = 1.0f, down1 = 0.7f, down2 = 0.0f, up = 0.0f, attack = 0.0f, release = 0.0f;
    };

    /** Wah-Wah: resonanter Bandpass (Zustandsvariablenfilter), Mittenfrequenz 350 Hz .. 2,2 kHz nach Pedalstellung;
        mit „Auto“ folgt die Stellung der Anschlagstaerke (Auto-Wah). */
    class Wah final : public EffectUnit
    {
    public:
        Wah() : EffectUnit (EffectType::wah) {}

    private:
        void onPrepare() override
        {
            s1 = { 0.0f, 0.0f };
            s2 = { 0.0f, 0.0f };
            env = 0.0f;
            counter = 0;
            attack = static_cast<float> (std::exp (-1.0 / (0.003 * sr)));
            release = static_cast<float> (std::exp (-1.0 / (0.12 * sr)));
            position.prepare (sr, position.target);
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            position.target = v[0];
            k = 1.0f / v[1];
            autoAmount = v[2];
            sensitivity = v[3];
            level = dbToGain (v[4]);
        }

        void render (float* l, float* r, int n) noexcept override
        {
            for (int i = 0; i < n; ++i)
            {
                const auto mag = std::max (std::abs (l[i]), std::abs (r[i]));
                env = mag + (mag > env ? attack : release) * (env - mag);
                const auto pedal = position.next();
                if (counter++ % 8 == 0)
                {
                    const auto follow = std::clamp (env * (1.0f + sensitivity * 30.0f), 0.0f, 1.0f);
                    const auto pos = pedal * (1.0f - autoAmount) + follow * autoAmount;
                    const auto hz = 350.0 * std::pow (2.0, static_cast<double> (pos) * 2.65);
                    g = static_cast<float> (std::tan (pi * std::min (hz, sr * 0.45) / sr));
                }
                for (size_t ch = 0; ch < 2; ++ch)
                {
                    auto& x = (ch == 0 ? l : r)[i];
                    // TPT-Zustandsvariablenfilter (Zavalishin)
                    const auto hp = (x - (k + g) * s1[ch] - s2[ch]) / (1.0f + g * (k + g));
                    const auto bp = g * hp + s1[ch];
                    s1[ch] = g * hp + bp;
                    const auto lp = g * bp + s2[ch];
                    s2[ch] = g * bp + lp;
                    // Bandpass auf gleichen Spitzenpegel normiert (Resonanz macht schmaler, nicht lauter), etwas Tiefpass dazu
                    x = (bp * k * 2.0f + lp * 0.3f) * level;
                }
            }
        }

        std::array<float, 2> s1 { 0.0f, 0.0f }, s2 { 0.0f, 0.0f };
        float env = 0.0f, attack = 0.0f, release = 0.0f, g = 0.1f, k = 0.25f, autoAmount = 0.0f, sensitivity = 0.5f, level = 1.0f;
        unsigned counter = 0;
        Smoothed position;
    };
    /** Feedback zwischen Lautsprecher und Instrument (Simulation): Der Schall regt die Saite wieder an, meist auf
        einem Oberton des gespielten Tons. Solange der Anschlag dominiert, ist davon wenig zu hoeren; klingt der Ton
        ab, blueht das Feedback auf (Einsatz-Zeit) und haelt den Ton. Naeher am Lautsprecher = staerker und schneller;
        die Raumlaufzeit laesst den Pegel leicht schweben. Ein neuer Anschlag setzt das Feedback zurueck, schnelles
        Abdaempfen der Saiten laesst es abreissen. Die Tonhoehe misst das Modul kurz nach dem Anschlag selbst (YIN auf
        dem tiefpassgefilterten, ausgeduennten Signal) und haelt sie dann fest - wie echtes Feedback, das an der Saite
        einrastet. So springt es beim Ausklingen nicht auf Obertoene, die die Messung sonst fuer den Grundton haelt. */
    class Feedback final : public EffectUnit
    {
    public:
        Feedback() : EffectUnit (EffectType::feedback) {}

    private:
        void onPrepare() override
        {
            lp1.reset();
            lp2.reset();
            fast = slow = peak = bloom = level = 0.0f;
            alive = pitchReady = false;
            decimation = std::max (1, static_cast<int> (std::lround (sr / 12000.0)));
            decRate = sr / decimation;
            history.assign (historySize, 0.0f);
            window.assign (historySize, 0.0f);
            diff.assign (historySize, 0.0f);
            historyPos = decPhase = sinceOnset = 0;
            estimateCount = 0;
            f0 = targetHz = 0.0;
            phase = wobblePhase = 0.0;
            onParameters (lastValues);
            fastAttack = coeff (0.001);
            fastRelease = coeff (0.03);
            slowAttack = coeff (0.05);
            slowRelease = coeff (0.4);
            levelCoeff = coeff (0.02);
            muteCoeff = coeff (0.05);
            glide = static_cast<float> (1.0 - std::exp (-1.0 / (0.02 * sr)));
        }

        float coeff (double seconds) const { return static_cast<float> (std::exp (-1.0 / (seconds * sr))); }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            lastValues = v;
            distance = std::max (0.2f, v[0]);
            amount = v[1];
            harmonic = std::clamp (static_cast<int> (std::lround (v[2])), 1, 4);
            // Naeher = schnelleres Aufbluehen; 1 m entspricht der eingestellten Einsatz-Zeit
            const auto bloomSec = std::max (0.05, static_cast<double> (v[3]) * (0.5 + 0.5 * distance));
            bloomStep = static_cast<float> (1.0 - std::exp (-1.0 / (bloomSec * sr)));
            drive = 1.0f + v[4] * 5.0f;
            // Staerke nach Abstand: bei 1 m die eingestellte Staerke, naeher mehr, weiter weg weniger
            distanceGain = std::clamp (1.5f / (0.5f + distance), 0.25f, 2.0f);
            wobbleHz = 0.15 + 0.35 / distance;
            lp1.setFrom (Biquad::lowPass (sr, 900.0));
            lp2.setFrom (Biquad::lowPass (sr, 900.0));
        }

        /** Tiefpass, ausduennen (ca. 12 kHz), nach dem Anschlag zu festen Zeiten messen; danach bleibt die Tonhoehe fest. */
        void trackPitch (float x) noexcept
        {
            const auto fundamental = lp2.process (lp1.process (x));
            if (++decPhase < decimation)
                return;
            decPhase = 0;
            history[static_cast<size_t> (historyPos)] = fundamental;
            historyPos = (historyPos + 1) % historySize;
            if (! alive || estimateCount >= static_cast<int> (estimates.size()))
                return;

            // Messzeitpunkte nach dem Anschlag: genug Signal im Fenster, Einschwingen vorbei, Ton noch kraeftig
            ++sinceOnset;
            const auto due = (0.10 + 0.06 * estimateCount) * decRate;
            if (sinceOnset < static_cast<int> (due))
                return;
            if (const auto hz = estimate(); hz > 0.0)
            {
                estimates[static_cast<size_t> (estimateCount++)] = static_cast<float> (hz);
                // Median der bisherigen Messungen (unempfindlich gegen einen Ausreisser)
                std::array<float, 4> sorted {};
                std::copy_n (estimates.begin(), estimateCount, sorted.begin());
                std::sort (sorted.begin(), sorted.begin() + estimateCount);
                targetHz = sorted[static_cast<size_t> (estimateCount / 2)];
                if (! pitchReady)
                    f0 = targetHz; // neuer Ton: springen statt hinuebergleiten
                pitchReady = true;
            }
            else
                ++estimateCount; // Messung verworfen, naechster Zeitpunkt
        }

        /** YIN (de Cheveigne/Kawahara): normierte Differenzfunktion, erster Taler unter der Schwelle. 0 = keine Tonhoehe. */
        double estimate() noexcept
        {
            for (int i = 0; i < historySize; ++i)
                window[static_cast<size_t> (i)] = history[static_cast<size_t> ((historyPos + i) % historySize)];
            const auto maxLag = std::min (historySize / 2 - 1, static_cast<int> (decRate / 25.0));
            const auto minLag = std::max (2, static_cast<int> (decRate / 1500.0));
            const auto w = historySize - maxLag - 1;

            double energy = 0.0;
            for (int j = 0; j < w; ++j)
                energy += static_cast<double> (window[static_cast<size_t> (j)]) * window[static_cast<size_t> (j)];
            if (energy / w < 1e-8)
                return 0.0;

            double running = 0.0;
            diff[0] = 1.0f;
            for (int tau = 1; tau <= maxLag + 1; ++tau)
            {
                double d = 0.0;
                for (int j = 0; j < w; ++j)
                {
                    const auto delta = window[static_cast<size_t> (j)] - window[static_cast<size_t> (j + tau)];
                    d += static_cast<double> (delta) * delta;
                }
                running += d;
                diff[static_cast<size_t> (tau)] = running > 0.0 ? static_cast<float> (d * tau / running) : 1.0f;
            }

            int best = -1;
            for (int tau = minLag; tau <= maxLag; ++tau)
                if (diff[static_cast<size_t> (tau)] < 0.15f)
                {
                    while (tau < maxLag && diff[static_cast<size_t> (tau + 1)] < diff[static_cast<size_t> (tau)])
                        ++tau;
                    best = tau;
                    break;
                }
            if (best < 0)
                return 0.0;

            // Parabel durch die Nachbarn: Periode genauer als ein Sample
            const auto a = diff[static_cast<size_t> (best - 1)], b = diff[static_cast<size_t> (best)], c = diff[static_cast<size_t> (best + 1)];
            const auto denom = a - 2.0f * b + c;
            const auto shift = std::abs (denom) > 1e-9f ? 0.5f * (a - c) / denom : 0.0f;
            return decRate / (best + std::clamp (shift, -0.5f, 0.5f));
        }

        void render (float* l, float* r, int n) noexcept override
        {
            for (int i = 0; i < n; ++i)
            {
                const auto x = 0.5f * (l[i] + r[i]);
                const auto mag = std::abs (x);
                fast = mag + (mag > fast ? fastAttack : fastRelease) * (fast - mag);
                slow = mag + (mag > slow ? slowAttack : slowRelease) * (slow - mag);
                trackPitch (x);

                // Neuer Anschlag: deutlich lauter als der langsame Pegel -> Feedback beginnt von vorn
                if (fast > 1e-3f && fast > 1.8f * slow + 1e-4f)
                {
                    alive = true;
                    bloom = 0.0f;
                    peak = fast;
                    pitchReady = false; // neue Tonhoehe messen, bis dahin kein Feedback
                    estimateCount = 0;
                    sinceOnset = 0;
                }
                peak = std::max (peak, fast);

                // Abdaempfen: der schnelle Pegel faellt weit unter den langsamen
                if (alive && slow > 4.0f * fast && slow > 0.05f * peak)
                    alive = false;

                float target = 0.0f;
                if (alive && pitchReady)
                {
                    bloom += (1.0f - bloom) * bloomStep;
                    const auto decayed = std::clamp (1.0f - fast / std::max (peak, 1e-6f), 0.0f, 1.0f);
                    target = std::min (0.9f, amount * distanceGain * peak * bloom * decayed);
                }
                level = target + (alive ? levelCoeff : muteCoeff) * (level - target); // abgedaempft: schneller weg

                // Ton: Oberton des gespielten Tons (fest nach der Messung); Raumlaufzeit laesst den Pegel schweben
                f0 += (targetHz - f0) * glide;
                phase += 2.0 * pi * f0 * harmonic / sr;
                if (phase > 2.0 * pi)
                    phase -= 2.0 * pi;
                wobblePhase += 2.0 * pi * wobbleHz / sr;
                if (wobblePhase > 2.0 * pi)
                    wobblePhase -= 2.0 * pi;
                const auto wobble = 1.0f + 0.12f * static_cast<float> (std::sin (wobblePhase));
                const auto tone = std::tanh (drive * static_cast<float> (std::sin (phase))) / std::tanh (drive);
                const auto y = level * wobble * tone;
                l[i] += y;
                r[i] += y;
            }
        }

        static constexpr int historySize = 1024; // ~85 ms bei 12 kHz: reicht fuer Perioden bis 25 Hz
        Biquad lp1, lp2;
        std::vector<float> history, window, diff;
        std::array<float, 4> estimates {};
        std::array<float, maxEffectParams> lastValues {};
        int historyPos = 0, decPhase = 0, decimation = 4, sinceOnset = 0, estimateCount = 0, harmonic = 2;
        double decRate = 12000.0;
        bool alive = false, pitchReady = false;
        float fast = 0.0f, slow = 0.0f, peak = 0.0f, bloom = 0.0f, level = 0.0f;
        float fastAttack = 0.0f, fastRelease = 0.0f, slowAttack = 0.0f, slowRelease = 0.0f, levelCoeff = 0.0f, muteCoeff = 0.0f;
        float glide = 0.0f, bloomStep = 0.0f, drive = 3.0f, amount = 0.7f, distance = 1.0f, distanceGain = 1.0f;
        double f0 = 0.0, targetHz = 0.0, phase = 0.0, wobblePhase = 0.0, wobbleHz = 0.5;
    };
}

namespace
{
    /** Pedalschaltung aus der CircuitLibrary, bauteilgenau simuliert (Circuit.h), mit Ueberabtastung.
        Mono wie ein echtes Pedal (Summe beider Kanaele), Ausgang auf beide Kanaele. Unbekannte Schaltung: Durchgang. */
    class CircuitPedal final : public EffectUnit
    {
    public:
        explicit CircuitPedal (std::string circuitId) : EffectUnit (EffectType::circuit), circuit (std::move (circuitId))
        {
            std::string error;
            if (const auto text = circuit::builtinNetlist (circuit); ! text.empty())
                net = circuit::parseNetlist (text, error);
        }

        const std::string circuit;

    protected:
        void onPrepare() override
        {
            ready = false;
            if (! net)
                return;
            os = net->oversample;
            if (! solver.build (*net, sr * os))
                return;
            current = controls;
            solver.setControls (current);
            solver.settle (net->settleSeconds); // Arbeitspunkt (Koppelkondensatoren laden)
            // Potis weich nachfahren wie von Hand gedreht: ganzer Weg in 100 ms, Schritt alle smoothChunk Samples
            controlStep = static_cast<double> (smoothChunk) / (0.1 * sr);
            levelCoeff = 1.0 - std::exp (-1.0 / (0.015 * sr));
            levelNow = level;
            dcCoeff = std::exp (-2.0 * pi * 5.0 / sr); // Gleichanteil sperren wie der Eingang eines Verstaerkers
            dcX = dcY = 0.0;
            // Butterworth 8. Ordnung als Halbband-Ersatz fuer Hoch- und Runtertasten
            constexpr std::array<double, 4> qs { 0.5098, 0.6013, 0.9000, 2.5629 };
            const auto cutoff = std::min (20000.0, sr * 0.45);
            for (size_t k = 0; k < qs.size(); ++k)
                up[k] = down[k] = Biquad::lowPass (sr * os, cutoff, qs[k]);
            ready = true;
        }

        void onParameters (const std::array<float, maxEffectParams>& v) noexcept override
        {
            for (size_t k = 0; k < controls.size(); ++k)
                controls[k] = v[k];
            level = dbToGain (v[circuit::maxControls]);
        }

        // Ein Schritt der Poti-Glaettung; rechnet die Matrizen neu (ohne Speicheranforderung).
        // Ein Sprung im Widerstand wuerde sonst knacken, bei Potis im Arbeitspunkt besonders laut.
        // Nahe den Anschlaegen werden die Schritte kleiner: Dort aendert schon ein winziger Drehweg
        // den Widerstand um ein Vielfaches (z. B. 800 Ohm -> 1 Ohm), das knackt sonst im letzten Schritt.
        void stepControls() noexcept
        {
            if (current == controls)
                return;
            for (size_t k = 0; k < current.size(); ++k)
            {
                const auto d = controls[k] - current[k];
                const auto edge = std::min (current[k], 1.0 - current[k]);
                const auto step = controlStep * std::clamp (edge * 10.0, 0.001, 1.0);
                current[k] = std::abs (d) <= step ? controls[k] : current[k] + std::copysign (step, d);
            }
            solver.setControls (current);
        }

        void render (float* left, float* right, int n) noexcept override
        {
            if (! ready)
                return;
            const auto inScale = net->inputVolts;
            const auto outScale = static_cast<double> (dbToGain (static_cast<float> (net->gainDb))) / net->inputVolts;
            for (int k = 0; k < n; ++k)
            {
                if (++chunkPos >= smoothChunk)
                {
                    chunkPos = 0;
                    stepControls();
                }
                levelNow += (level - levelNow) * levelCoeff;
                const auto x = 0.5 * (static_cast<double> (left[k]) + right[k]) * inScale;
                double y = 0.0;
                for (int j = 0; j < os; ++j)
                {
                    auto s = static_cast<float> (j == 0 ? x * os : 0.0);
                    if (os > 1)
                        for (auto& f : up)
                            s = f.process (s);
                    auto o = static_cast<float> (solver.tick (s));
                    if (os > 1)
                        for (auto& f : down)
                            o = f.process (o);
                    y = o;
                }
                // Hochpass 5 Hz: Ausgangskondensatoren laden sich nach dem Einschalten langsam um
                const auto hp = y - dcX + dcCoeff * dcY;
                dcX = y;
                dcY = hp;
                left[k] = right[k] = static_cast<float> (hp * outScale * levelNow);
            }
        }

    private:
        std::optional<circuit::Netlist> net;
        circuit::Solver solver;
        static constexpr int smoothChunk = 16;
        circuit::Controls controls = [] { circuit::Controls c; c.fill (0.5); return c; }();
        circuit::Controls current = controls; // gerade wirksame, geglaettete Stellung
        double controlStep = 1.0, levelCoeff = 1.0, levelNow = 1.0;
        int chunkPos = 0;
        double level = 1.0;
        int os = 1;
        bool ready = false;
        double dcCoeff = 0.0, dcX = 0.0, dcY = 0.0;
        std::array<Biquad, 4> up, down;
    };

    bool unitMatches (const EffectUnit& unit, const EffectSlot& slot)
    {
        if (unit.type != slot.type)
            return false;
        const auto* c = dynamic_cast<const CircuitPedal*> (&unit);
        return c == nullptr || c->circuit == slot.circuit;
    }
}

std::unique_ptr<EffectUnit> createEffectUnit (EffectType type, const std::string& circuitId)
{
    switch (type)
    {
        case EffectType::compressor: return std::make_unique<Compressor>();
        case EffectType::overdrive:
        case EffectType::distortion:
        case EffectType::fuzz:       return std::make_unique<Drive> (type);
        case EffectType::eq:         return std::make_unique<Equalizer>();
        case EffectType::chorus:     return std::make_unique<Chorus>();
        case EffectType::delay:      return std::make_unique<Delay>();
        case EffectType::reverb:     return std::make_unique<Reverb>();
        case EffectType::phaser:     return std::make_unique<Phaser>();
        case EffectType::flanger:    return std::make_unique<Flanger>();
        case EffectType::octaver:    return std::make_unique<Octaver>();
        case EffectType::wah:        return std::make_unique<Wah>();
        case EffectType::feedback:   return std::make_unique<Feedback>();
        case EffectType::circuit:    return std::make_unique<CircuitPedal> (circuitId);
    }
    return std::make_unique<Compressor>();
}

// ---------- Kette

EffectChain::EffectChain()
{
    setConfig ({});
}

EffectChain::~EffectChain() = default;

void EffectChain::prepare (double sampleRate, int maxBlockSize)
{
    sr = std::max (8000.0, sampleRate);
    maxBlock = std::max (1, maxBlockSize);
    for (auto& [id, unit] : unitsById)
        unit->prepare (sr, maxBlock);

    // Audio steht: die neueste Zusammenstellung gleich uebernehmen
    if (auto* p = pending.exchange (nullptr))
    {
        active = p;
        inUse.store (p);
    }
    retireSnapshots();
}

void EffectChain::setConfig (const EffectChainConfig& newConfig)
{
    config.clear();
    std::vector<std::pair<std::string, std::shared_ptr<EffectUnit>>> next;
    auto snapshot = std::make_shared<Snapshot>();

    for (const auto& raw : newConfig)
    {
        if (static_cast<int> (config.size()) >= maxEffectSlots)
            break;
        const auto slot = raw.clamped();
        if (slot.id.empty() || std::any_of (next.begin(), next.end(), [&] (const auto& e) { return e.first == slot.id; }))
            continue; // ohne bzw. mit doppelter id

        std::shared_ptr<EffectUnit> unit;
        for (const auto& [id, u] : unitsById)
            if (id == slot.id && unitMatches (*u, slot))
                unit = u;
        if (unit == nullptr)
        {
            unit = createEffectUnit (slot.type, slot.circuit);
            unit->setTarget (slot.on, slot.values);
            unit->prepare (sr, maxBlock);
        }
        unit->setTarget (slot.on, slot.values);

        next.emplace_back (slot.id, unit);
        snapshot->owned.push_back (unit);
        snapshot->units.push_back (unit.get());
        config.push_back (slot);
    }

    unitsById = std::move (next);
    snapshots.push_back (snapshot);
    pending.store (snapshot.get());
    retireSnapshots();
}

bool EffectChain::setParam (const std::string& id, int index, float value)
{
    for (auto& slot : config)
        if (slot.id == id)
        {
            if (index < 0 || index >= specFor (slot.type).numParams)
                return false;
            slot.values[static_cast<size_t> (index)] = value;
            slot = slot.clamped();
            for (const auto& [unitId, unit] : unitsById)
                if (unitId == id)
                    unit->setTarget (slot.on, slot.values);
            return true;
        }
    return false;
}

bool EffectChain::setOn (const std::string& id, bool on)
{
    for (auto& slot : config)
        if (slot.id == id)
        {
            slot.on = on;
            for (const auto& [unitId, unit] : unitsById)
                if (unitId == id)
                    unit->setTarget (slot.on, slot.values);
            return true;
        }
    return false;
}

void EffectChain::retireSnapshots()
{
    // Erst pending, dann inUse lesen: Der Audio-Thread setzt inUse, bevor er pending leert
    const auto* p = pending.load();
    const auto* u = inUse.load();
    snapshots.erase (std::remove_if (snapshots.begin(), snapshots.end(),
                                     [&] (const auto& s) { return s.get() != p && s.get() != u; }),
                     snapshots.end());
}

void EffectChain::process (const float* in, float* left, float* right, int n) noexcept
{
    if (auto* p = pending.load())
    {
        inUse.store (p);
        active = p;
        pending.compare_exchange_strong (p, nullptr);
    }

    std::copy (in, in + n, left);
    std::copy (in, in + n, right);
    if (active == nullptr)
        return;
    for (auto* unit : active->units)
        unit->process (left, right, n);
}

} // namespace ft
