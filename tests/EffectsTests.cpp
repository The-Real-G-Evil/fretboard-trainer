#include "audio/Effects.h"
#include "audio/Circuit.h"
#include "audio/CircuitLibrary.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <initializer_list>
#include <map>
#include <numbers>
#include <random>
#include <string>

using Catch::Matchers::WithinAbs;
using namespace ft;

namespace
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    std::vector<float> sine (double hz, double sec, double amplitude)
    {
        std::vector<float> s (static_cast<size_t> (sec * sr));
        for (size_t i = 0; i < s.size(); ++i)
            s[i] = static_cast<float> (amplitude * std::sin (2.0 * std::numbers::pi * hz * static_cast<double> (i) / sr));
        return s;
    }

    /** Modul mit Startwerten, einzelne Regler nach Namen gesetzt. */
    EffectSlot slot (EffectType type, const std::map<std::string, float>& values = {}, std::string id = {}, bool on = true)
    {
        const auto& spec = specFor (type);
        auto s = EffectSlot::withDefaults (type, id.empty() ? std::string (spec.id) : id);
        s.on = on;
        for (const auto& [name, v] : values)
            for (int i = 0; i < spec.numParams; ++i)
                if (name == spec.params[static_cast<size_t> (i)].name)
                    s.values[static_cast<size_t> (i)] = v;
        return s;
    }

    struct Stereo { std::vector<float> l, r; };

    void runInto (EffectChain& chain, const std::vector<float>& in, Stereo& out, size_t from, size_t to)
    {
        for (auto pos = from; pos < to; pos += block) // in Bloecken wie im Audio-Thread
        {
            const auto n = static_cast<int> (std::min<size_t> (block, to - pos));
            chain.process (in.data() + pos, out.l.data() + pos, out.r.data() + pos, n);
        }
    }

    Stereo run (const EffectChainConfig& config, const std::vector<float>& in)
    {
        EffectChain chain;
        chain.setConfig (config);
        chain.prepare (sr, block);
        Stereo out { std::vector<float> (in.size()), std::vector<float> (in.size()) };
        runInto (chain, in, out, 0, in.size());
        return out;
    }

    /** Pegel (dB) einer Frequenz im Abschnitt [from, to) (Goertzel, Hann). */
    double levelDb (const std::vector<float>& x, double hz, size_t from, size_t to)
    {
        const auto n = to - from;
        const auto w = 2.0 * std::numbers::pi * hz / sr;
        const auto coeff = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0, win = 0.0;
        for (size_t i = 0; i < n; ++i)
        {
            const auto h = 0.5 - 0.5 * std::cos (2.0 * std::numbers::pi * static_cast<double> (i) / static_cast<double> (n));
            win += h;
            const auto s0 = x[from + i] * h + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const auto mag = std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) * 2.0 / win;
        return 20.0 * std::log10 (std::max (mag, 1e-12));
    }

    double peakDb (const std::vector<float>& x, size_t from, size_t to)
    {
        float p = 0.0f;
        for (auto i = from; i < to; ++i)
            p = std::max (p, std::abs (x[i]));
        return 20.0 * std::log10 (std::max (p, 1e-9f));
    }
}

TEST_CASE ("Effekte: ohne Effekte kommt das Signal unveraendert an")
{
    const auto in = sine (220.0, 0.5, 0.5);
    for (const auto& config : { EffectChainConfig {}, EffectChainConfig { slot (EffectType::overdrive, {}, "od", false),
                                                                           slot (EffectType::eq, {}, "eq", false) } })
    {
        const auto out = run (config, in);
        for (size_t i = 0; i < in.size(); ++i)
        {
            REQUIRE (out.l[i] == in[i]);
            REQUIRE (out.r[i] == in[i]);
        }
    }
}

TEST_CASE ("Effekte: Equalizer hebt und senkt die eingestellten Bereiche")
{
    const EffectChainConfig c { slot (EffectType::eq, { { "midDb", 6.0f }, { "midHz", 800.0f }, { "bassDb", -6.0f } }) };
    const auto mid = run (c, sine (800.0, 1.0, 0.25));
    CHECK_THAT (levelDb (mid.l, 800.0, 24000, 48000) - 20.0 * std::log10 (0.25), WithinAbs (6.0, 0.6));
    const auto bass = run (c, sine (40.0, 1.0, 0.25));
    CHECK_THAT (levelDb (bass.l, 40.0, 24000, 48000) - 20.0 * std::log10 (0.25), WithinAbs (-6.0, 0.8));
    const auto other = run (c, sine (8000.0, 1.0, 0.25)); // weit weg von beiden Baendern
    CHECK_THAT (levelDb (other.l, 8000.0, 24000, 48000) - 20.0 * std::log10 (0.25), WithinAbs (0.0, 0.5));
}

TEST_CASE ("Effekte: Kompressor senkt laute Signale gemaess Schwelle und Verhaeltnis")
{
    const EffectChainConfig c { slot (EffectType::compressor, { { "thresholdDb", -20.0f }, { "ratio", 4.0f }, { "makeupDb", 0.0f } }) };
    // Spitze -6 dB: 14 dB ueber der Schwelle -> 3,5 dB darueber bleiben -> etwa -16,5 dB
    const auto loud = run (c, sine (200.0, 1.5, 0.5));
    CHECK_THAT (peakDb (loud.l, 48000, 72000), WithinAbs (-16.5, 1.5));
    // Unter der Schwelle bleibt der Pegel
    const auto quiet = run (c, sine (200.0, 1.5, 0.05));
    CHECK_THAT (peakDb (quiet.l, 48000, 72000), WithinAbs (20.0 * std::log10 (0.05), 0.3));
}

TEST_CASE ("Effekte: Overdrive, Distortion und Fuzz erzeugen Obertoene und bleiben begrenzt")
{
    for (const auto type : { EffectType::overdrive, EffectType::distortion, EffectType::fuzz })
    {
        INFO ("Modul " << specFor (type).id);
        const auto out = run ({ slot (type, { { "gainDb", 24.0f }, { "tone", 1.0f }, { "levelDb", 0.0f } }) }, sine (220.0, 1.0, 0.3));
        const auto fundamental = levelDb (out.l, 220.0, 12000, 36000);
        CHECK (levelDb (out.l, 660.0, 12000, 36000) > fundamental - 25.0); // deutlicher 3. Oberton
        CHECK (peakDb (out.l, 12000, 36000) < 3.0);                         // keine Pegelexplosion
        if (type == EffectType::distortion)
            CHECK (levelDb (out.l, 440.0, 12000, 36000) > fundamental - 40.0); // asymmetrisch: auch 2. Oberton
    }

    SECTION ("Clean-Anteil erhaelt das Originalsignal")
    {
        const auto out = run ({ slot (EffectType::overdrive, { { "blend", 1.0f } }) }, sine (55.0, 0.5, 0.3));
        CHECK_THAT (levelDb (out.l, 55.0, 12000, 24000), WithinAbs (20.0 * std::log10 (0.3), 0.3));
    }
}

TEST_CASE ("Effekte: Delay wiederholt nach der eingestellten Zeit")
{
    std::vector<float> in (static_cast<size_t> (sr), 0.0f);
    in[100] = 1.0f;
    const auto out = run ({ slot (EffectType::delay, { { "timeMs", 250.0f }, { "feedback", 0.5f }, { "mix", 1.0f } }) }, in);
    const auto echo = static_cast<size_t> (100 + 0.25 * sr);
    auto loudestNear = [&] (size_t at)
    {
        size_t best = at - 50;
        for (auto i = at - 50; i < at + 50; ++i)
            if (std::abs (out.l[i]) > std::abs (out.l[best]))
                best = i;
        return best;
    };
    CHECK (loudestNear (echo) == echo);
    CHECK (std::abs (out.l[loudestNear (echo + 12000)]) < std::abs (out.l[echo])); // zweites Echo leiser
    CHECK (std::abs (out.l[loudestNear (echo + 12000)]) > 0.1f);
}

TEST_CASE ("Effekte: Hall und Chorus bleiben stabil und klingen aus")
{
    std::vector<float> in (static_cast<size_t> (4 * sr), 0.0f);
    std::mt19937 rng (3);
    std::normal_distribution<float> noise (0.0f, 0.2f);
    for (size_t i = 0; i < static_cast<size_t> (0.3 * sr); ++i)
        in[i] = noise (rng);
    const auto out = run ({ slot (EffectType::chorus), slot (EffectType::reverb, { { "size", 0.9f }, { "mix", 0.5f } }) }, in);
    for (size_t i = 0; i < out.l.size(); ++i)
        REQUIRE (std::isfinite (out.l[i]));
    const auto early = peakDb (out.l, static_cast<size_t> (0.4 * sr), static_cast<size_t> (0.6 * sr));
    const auto late = peakDb (out.l, static_cast<size_t> (3.5 * sr), static_cast<size_t> (4 * sr));
    CHECK (early > -40.0);       // Hallfahne nach dem Signal
    CHECK (late < early - 20.0); // klingt aus
    CHECK (out.l != out.r);      // stereo
}

TEST_CASE ("Effekte: Flanger verzoegert um die eingestellte Zeit, Phaser bleibt stabil und klingt anders")
{
    std::vector<float> impulse (static_cast<size_t> (0.2 * sr), 0.0f);
    impulse[100] = 1.0f;
    const auto fl = run ({ slot (EffectType::flanger, { { "depthMs", 0.0f }, { "delayMs", 5.0f }, { "feedback", 0.0f }, { "mix", 1.0f } }) }, impulse);
    const auto echo = static_cast<size_t> (100 + 0.005 * sr);
    CHECK_THAT (fl.l[echo], WithinAbs (0.5, 0.05));
    CHECK_THAT (fl.l[100], WithinAbs (0.5, 0.01));

    std::vector<float> noise (static_cast<size_t> (sr), 0.0f);
    std::mt19937 rng (5);
    std::normal_distribution<float> nd (0.0f, 0.2f);
    for (auto& v : noise)
        v = nd (rng);
    const auto ph = run ({ slot (EffectType::phaser, { { "feedback", 0.9f }, { "mix", 1.0f } }) }, noise);
    bool differs = false;
    for (size_t i = 0; i < noise.size(); ++i)
    {
        REQUIRE (std::isfinite (ph.l[i]));
        REQUIRE (std::abs (ph.l[i]) < 4.0f);
        differs = differs || std::abs (ph.l[i] - noise[i]) > 0.01f;
    }
    CHECK (differs);
    CHECK (ph.l != ph.r); // Stereo durch versetzten LFO
}

TEST_CASE ("Effekte: Octaver erzeugt eine und zwei Oktaven tiefer und eine hoeher")
{
    const auto in = sine (110.0, 1.0, 0.5);
    const auto one = run ({ slot (EffectType::octaver, { { "dry", 0.0f }, { "down1", 1.0f }, { "down2", 0.0f }, { "up", 0.0f }, { "tone", 0.3f } }) }, in);
    CHECK (levelDb (one.l, 55.0, 12000, 48000) > levelDb (one.l, 110.0, 12000, 48000) + 6.0);
    CHECK (levelDb (one.l, 55.0, 12000, 48000) > -20.0);
    const auto two = run ({ slot (EffectType::octaver, { { "dry", 0.0f }, { "down1", 0.0f }, { "down2", 1.0f }, { "tone", 0.3f } }) }, in);
    CHECK (levelDb (two.l, 27.5, 12000, 48000) > levelDb (two.l, 55.0, 12000, 48000) + 6.0);
    const auto up = run ({ slot (EffectType::octaver, { { "dry", 0.0f }, { "down1", 0.0f }, { "up", 1.0f } }) }, in);
    CHECK (levelDb (up.l, 220.0, 12000, 48000) > levelDb (up.l, 110.0, 12000, 48000) + 10.0);
    // Stille bleibt still (kein Flattern im Rauschen)
    const auto quiet = run ({ slot (EffectType::octaver, { { "down1", 1.0f } }) }, std::vector<float> (24000, 0.0f));
    CHECK (peakDb (quiet.l, 0, 24000) < -100.0);
}

TEST_CASE ("Effekte: Wah betont je nach Pedalstellung tiefe oder hohe Frequenzen, Auto-Wah folgt dem Anschlag")
{
    const auto at = [] (double hz, float pos, float autoAmount = 0.0f)
    {
        const auto out = run ({ slot (EffectType::wah, { { "position", pos }, { "auto", autoAmount } }) }, sine (hz, 0.5, 0.05));
        return levelDb (out.l, hz, 12000, 24000);
    };
    CHECK (at (400.0, 0.0f) > at (400.0, 1.0f) + 6.0);   // Ferse: Tiefen
    CHECK (at (2000.0, 1.0f) > at (2000.0, 0.0f) + 6.0); // Spitze: Hoehen
    // Auto-Wah: lauter Anschlag oeffnet das Filter (wie Pedal nach vorn), leiser kaum
    const auto loud = run ({ slot (EffectType::wah, { { "position", 0.0f }, { "auto", 1.0f }, { "sensitivity", 1.0f } }) }, sine (2000.0, 0.5, 0.5));
    const auto soft = run ({ slot (EffectType::wah, { { "position", 0.0f }, { "auto", 1.0f }, { "sensitivity", 1.0f } }) }, sine (2000.0, 0.5, 0.001));
    CHECK (levelDb (loud.l, 2000.0, 12000, 24000) - 20.0 * std::log10 (0.5) > levelDb (soft.l, 2000.0, 12000, 24000) - 20.0 * std::log10 (0.001) + 6.0);
}

namespace
{
    /** Gezupfter Ton: schneller Anschlag, exponentielles Abklingen (tau in s); cutAt > 0 = ab da abgedaempft. */
    std::vector<float> pluck (double hz, double sec, double amp, double tau, double cutAt = 0.0)
    {
        std::vector<float> s (static_cast<size_t> (sec * sr));
        for (size_t i = 0; i < s.size(); ++i)
        {
            const auto t = static_cast<double> (i) / sr;
            if (cutAt > 0.0 && t >= cutAt)
                break;
            s[i] = static_cast<float> (amp * std::exp (-t / tau) * std::sin (2.0 * std::numbers::pi * hz * t));
        }
        return s;
    }

    size_t at (double sec) { return static_cast<size_t> (sec * sr); }
}

TEST_CASE ("Effekte: Feedback blueht nach dem Abklingen auf dem gewaehlten Oberton auf")
{
    const auto in = pluck (110.0, 4.0, 0.5, 0.4);
    const auto fb = [] (std::map<std::string, float> v) { return slot (EffectType::feedback, v); };
    const auto out = run ({ fb ({ { "harmonic", 2.0f }, { "bloomS", 0.5f } }) }, in);

    // Anfang: der Anschlag dominiert, vom Feedback ist kaum etwas zu hoeren
    CHECK (levelDb (out.l, 220.0, at (0.02), at (0.2)) < levelDb (out.l, 110.0, at (0.02), at (0.2)) - 15.0);
    // spaeter: der Ton ist abgeklungen, das Feedback steht auf der Oktave
    CHECK (levelDb (out.l, 220.0, at (2.5), at (3.5)) > -25.0);
    CHECK (levelDb (out.l, 220.0, at (2.5), at (3.5)) > levelDb (out.l, 110.0, at (2.5), at (3.5)) + 15.0);
    for (const auto v : out.l)
        REQUIRE (std::abs (v) < 1.5f);

    SECTION ("Oberton 3: Oktave plus Quinte")
    {
        const auto o3 = run ({ fb ({ { "harmonic", 3.0f }, { "bloomS", 0.5f } }) }, in);
        CHECK (levelDb (o3.l, 330.0, at (2.5), at (3.5)) > levelDb (o3.l, 220.0, at (2.5), at (3.5)) + 15.0);
    }

    SECTION ("naeher am Lautsprecher: staerker")
    {
        const auto close = run ({ fb ({ { "distanceM", 0.3f }, { "amount", 0.3f }, { "bloomS", 0.5f } }) }, in);
        const auto far = run ({ fb ({ { "distanceM", 4.0f }, { "amount", 0.3f }, { "bloomS", 0.5f } }) }, in);
        CHECK (levelDb (close.l, 220.0, at (2.5), at (3.5)) > levelDb (far.l, 220.0, at (2.5), at (3.5)) + 6.0);
    }
}

TEST_CASE ("Effekte: Feedback bleibt beim Ausklingen auf seinem Ton (Basston mit starken Obertoenen)")
{
    // Wie ein tiefes A auf dem Bass: Oktave lauter als der Grundton, Obertoene klingen schneller ab
    std::vector<float> in (at (12.0));
    for (size_t i = 0; i < in.size(); ++i)
    {
        const auto t = static_cast<double> (i) / sr;
        const auto w = 2.0 * std::numbers::pi * 55.0 * t;
        in[i] = static_cast<float> (0.25 * std::exp (-t / 4.0) * std::sin (w) + 0.4 * std::exp (-t / 2.0) * std::sin (2.0 * w)
                                    + 0.25 * std::exp (-t / 1.2) * std::sin (3.0 * w) + 0.1 * std::exp (-t / 0.8) * std::sin (4.0 * w));
    }
    const auto out = run ({ slot (EffectType::feedback, { { "harmonic", 3.0f }, { "bloomS", 0.5f } }) }, in);
    std::vector<float> fb (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        fb[i] = out.l[i] - in[i]; // nur der Feedback-Anteil

    // Oberton 3 von 55 Hz = 165 Hz, ueber die ganze Zeit; keine Spruenge auf andere Obertoene
    for (double from = 1.0; from < 11.5; from += 0.5)
    {
        INFO ("ab " << from << " s");
        const auto a0 = at (from), a1 = at (from + 0.5);
        const auto main = levelDb (fb, 165.0, a0, a1);
        CHECK (main > -40.0);
        for (const auto wrong : { 110.0, 220.0, 247.5, 330.0 }) // 495 Hz = Oberton des Feedback-Tons selbst (Regler Klang)
            CHECK (levelDb (fb, wrong, a0, a1) < main - 20.0);
    }
}

TEST_CASE ("Effekte: Feedback reisst beim Abdaempfen ab und beginnt mit jedem Anschlag neu")
{
    const auto fb = slot (EffectType::feedback, { { "bloomS", 0.3f } });
    // Ton klingt 1,5 s, dann Saite abgedaempft
    const auto muted = run ({ fb }, pluck (110.0, 3.0, 0.5, 0.6, 1.5));
    CHECK (levelDb (muted.l, 220.0, at (1.2), at (1.5)) > -30.0); // vorher lief das Feedback
    CHECK (peakDb (muted.l, at (2.2), at (3.0)) < -50.0);         // danach still

    // zweiter Anschlag bei 2 s: kurz danach ist das Feedback wieder leise
    auto twice = pluck (110.0, 3.0, 0.5, 0.4);
    const auto second = pluck (110.0, 1.0, 0.5, 0.4);
    for (size_t i = 0; i < second.size(); ++i)
        twice[at (2.0) + i] += second[i];
    const auto out = run ({ fb }, twice);
    CHECK (levelDb (out.l, 220.0, at (2.03), at (2.13)) < levelDb (out.l, 220.0, at (1.8), at (1.98)) - 10.0);

    const auto silent = run ({ fb }, std::vector<float> (at (1.0), 0.0f));
    CHECK (peakDb (silent.l, 0, silent.l.size()) < -100.0);
}

TEST_CASE ("Effekte: die Reihenfolge der Module wirkt")
{
    // Verzerrung vor bzw. nach einer starken Mittenanhebung: andere Obertoene
    const auto drive = slot (EffectType::overdrive, { { "gainDb", 20.0f }, { "tone", 1.0f } }, "drive");
    const auto eq = slot (EffectType::eq, { { "midDb", 12.0f }, { "midHz", 660.0f } }, "eq");
    const auto in = sine (220.0, 1.0, 0.2);
    const auto a = run ({ drive, eq }, in);
    const auto b = run ({ eq, drive }, in);
    CHECK (std::abs (levelDb (a.l, 660.0, 12000, 36000) - levelDb (b.l, 660.0, 12000, 36000)) > 3.0);
}

TEST_CASE ("Effekte: dasselbe Modul mehrfach, doppelte Kennungen und Hoechstzahl")
{
    EffectChain chain;
    chain.setConfig ({ slot (EffectType::eq, {}, "a"), slot (EffectType::eq, {}, "b"), slot (EffectType::delay, {}, "a") });
    REQUIRE (chain.getConfig().size() == 2); // "a" doppelt: das zweite entfaellt
    CHECK (chain.getConfig()[1].id == "b");

    EffectChainConfig many;
    for (int i = 0; i < 30; ++i)
        many.push_back (slot (EffectType::chorus, {}, "c" + std::to_string (i)));
    chain.setConfig (many);
    CHECK (static_cast<int> (chain.getConfig().size()) == maxEffectSlots);
}

TEST_CASE ("Effekte: Umstellen der Kette laesst die Delay-Fahne weiterklingen")
{
    // Delay laeuft, dann wird ein Equalizer davor eingefuegt und die Kette umsortiert: das Echo kommt trotzdem
    EffectChain chain;
    const auto delay = slot (EffectType::delay, { { "timeMs", 300.0f }, { "feedback", 0.0f }, { "mix", 1.0f } }, "dly");
    chain.setConfig ({ delay });
    chain.prepare (sr, block);
    std::vector<float> in (static_cast<size_t> (sr), 0.0f);
    in[10] = 1.0f;
    Stereo out { std::vector<float> (in.size()), std::vector<float> (in.size()) };
    runInto (chain, in, out, 0, 2560);
    chain.setConfig ({ slot (EffectType::eq, {}, "eq", false), delay });
    runInto (chain, in, out, 2560, in.size());
    const auto echo = static_cast<size_t> (10 + 0.3 * sr);
    CHECK (std::abs (out.l[echo]) > 0.5f);
}

TEST_CASE ("Effekte: einzelne Reglerwerte und An/Aus ohne Neuaufbau (MIDI, Joystick)")
{
    EffectChain chain;
    chain.setConfig ({ slot (EffectType::eq, { { "midDb", 0.0f }, { "midHz", 800.0f } }, "eq") });
    chain.prepare (sr, block);
    const auto in = sine (800.0, 1.0, 0.25);
    Stereo out { std::vector<float> (in.size()), std::vector<float> (in.size()) };

    CHECK (chain.setParam ("eq", 1, 12.0f)); // midDb
    runInto (chain, in, out, 0, at (0.5));
    CHECK_THAT (levelDb (out.l, 800.0, at (0.25), at (0.5)) - 20.0 * std::log10 (0.25), WithinAbs (12.0, 0.6));
    CHECK (chain.getConfig()[0].values[1] == 12.0f);

    CHECK (chain.setOn ("eq", false));
    runInto (chain, in, out, at (0.5), in.size());
    CHECK_THAT (levelDb (out.l, 800.0, at (0.75), at (1.0)) - 20.0 * std::log10 (0.25), WithinAbs (0.0, 0.3));

    CHECK (chain.setParam ("eq", 1, 99.0f));
    CHECK (chain.getConfig()[0].values[1] == 12.0f); // begrenzt
    CHECK_FALSE (chain.setParam ("gibtsnicht", 0, 1.0f));
    CHECK_FALSE (chain.setParam ("eq", 4, 1.0f)); // Equalizer hat nur 4 Regler
    CHECK_FALSE (chain.setOn ("gibtsnicht", true));
}

TEST_CASE ("Effekte: Reglerwerte ausserhalb der Bereiche werden begrenzt")
{
    auto s = EffectSlot::withDefaults (EffectType::delay, "d");
    s.values = { 99999.0f, 3.0f, -1.0f, 7.0f, 7.0f };
    const auto c = s.clamped();
    CHECK (c.values[0] == 2000.0f);
    CHECK (c.values[1] == 0.95f);
    CHECK (c.values[2] == 0.0f);
    CHECK (c.values[3] == 0.0f); // gibt es beim Delay nicht
    CHECK (effectTypeFromId ("fuzz") == EffectType::fuzz);
    CHECK_FALSE (effectTypeFromId ("unbekannt").has_value());
}

TEST_CASE ("Effekte: Pedalschaltung in der Kette (bauteilgenau)")
{
    const auto pedal = [] (const std::string& circuit, std::map<std::string, float> values, std::string id = "ped")
    {
        auto s = slot (EffectType::circuit, values, std::move (id));
        s.circuit = circuit;
        return s;
    };
    const auto in = sine (110.0, 1.0, 0.25);

    // jede eingebaute Schaltung: hoerbar anders, endlich, Pegel in vernuenftigem Rahmen, kein Gleichanteil
    for (const auto* id : { "od-mitte", "dist-filter", "fuzz-ge" })
    {
        INFO (id);
        const auto out = run ({ pedal (id, {}) }, in);
        double sum = 0.0, sq = 0.0, diff = 0.0;
        for (size_t i = at (0.5); i < in.size(); ++i)
        {
            REQUIRE (std::isfinite (out.l[i]));
            CHECK (out.l[i] == out.r[i]);
            sum += out.l[i];
            sq += out.l[i] * out.l[i];
            diff += std::abs (out.l[i] - in[i]);
        }
        const auto n = static_cast<double> (in.size() - at (0.5));
        const auto rmsDb = 10.0 * std::log10 (sq / n) - 20.0 * std::log10 (0.25 / std::sqrt (2.0));
        CHECK (std::abs (sum / n) < 0.01);
        CHECK (rmsDb > -15.0);
        CHECK (rmsDb < 15.0);
        CHECK (diff / n > 0.01);
    }

    // Poti per Einzelwert (MIDI/Joystick): Distortion zu = deutlich leiser verzerrt als ganz auf
    EffectChain chain;
    chain.setConfig ({ pedal ("dist-filter", { { "p1", 0.0f }, { "p3", 0.6f } }) });
    chain.prepare (sr, block);
    Stereo out { std::vector<float> (in.size()), std::vector<float> (in.size()) };
    runInto (chain, in, out, 0, at (0.5));
    const auto clean = levelDb (out.l, 330.0, at (0.25), at (0.5)) - levelDb (out.l, 110.0, at (0.25), at (0.5));
    CHECK (chain.setParam ("ped", 0, 1.0f));
    runInto (chain, in, out, at (0.5), in.size());
    const auto dirty = levelDb (out.l, 330.0, at (0.75), at (1.0)) - levelDb (out.l, 110.0, at (0.75), at (1.0));
    CHECK (dirty > clean + 10.0);

    // unbekannte Schaltung: Signal laeuft unveraendert durch; anderer Schaltkreis bei gleicher id = neues Modul
    const auto through = run ({ pedal ("gibtsnicht", {}) }, in);
    CHECK_THAT (through.l[at (0.5)], WithinAbs (in[at (0.5)], 1e-6));
    EffectChain swap;
    swap.setConfig ({ pedal ("od-mitte", {}) });
    swap.prepare (sr, block);
    swap.setConfig ({ pedal ("fuzz-ge", {}) });
    CHECK (swap.getConfig()[0].circuit == "fuzz-ge");
}

TEST_CASE ("Effekte: Pedalschaltung knackt nicht beim Poti-Sprung")
{
    // Bei laufendem Ton springen alle Potis von 0 auf 1. Verglichen wird mit derselben Bewegung,
    // langsam von Hand gedreht (eine Sekunde): Ohne Glaettung springt der Ausgang von einem Sample
    // aufs naechste (Knacks), mit Glaettung bleibt der groesste Sample-Schritt im Rahmen.
    const auto in = sine (110.0, 1.8, 0.25);
    const auto start = static_cast<size_t> (0.4 * sr) / block * block;
    const auto turn = static_cast<size_t> (1.0 * sr);
    const auto maxStep = [] (const std::vector<float>& y, size_t from, size_t to)
    {
        float m = 0.0f;
        for (auto i = std::max<size_t> (from, 1); i < to; ++i)
            m = std::max (m, std::abs (y[i] - y[i - 1]));
        return m;
    };
    for (const auto id : circuit::builtinCircuitIds())
    {
        INFO (std::string (id));
        auto s = EffectSlot::withDefaults (EffectType::circuit, "ped");
        s.circuit = std::string (id);
        s.on = true;
        for (int k = 0; k < circuit::maxControls; ++k)
            s.values[static_cast<size_t> (k)] = 0.0f;
        const auto play = [&] (bool slowly)
        {
            EffectChain chain;
            chain.setConfig ({ s });
            chain.prepare (sr, block);
            Stereo out { std::vector<float> (in.size()), std::vector<float> (in.size()) };
            runInto (chain, in, out, 0, start);
            for (auto pos = start; pos < in.size(); pos += block)
            {
                const auto f = slowly ? std::min (1.0f, static_cast<float> (pos - start) / static_cast<float> (turn)) : 1.0f;
                for (int k = 0; k < circuit::maxControls; ++k)
                    chain.setParam ("ped", k, f);
                runInto (chain, in, out, pos, std::min (in.size(), pos + block));
            }
            return maxStep (out.l, start, in.size());
        };
        const auto slow = play (true);
        const auto fast = play (false);
        // Tremolos schalten die Lautstaerke mit ihrem eigenen Oszillator um: Ihr groesster Schritt haengt davon ab, wo
        // der Oszillator im Messfenster steht (auf anderen Rechnern durch Rundung leicht anders) - mehr Spielraum
        const auto tolerance = std::string (id).rfind ("trem-", 0) == 0 ? 3.0f : 1.5f;
        CHECK (fast <= tolerance * slow + 1e-4f);
    }
}
