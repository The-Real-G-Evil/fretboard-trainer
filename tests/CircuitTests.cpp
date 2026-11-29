#include "audio/Circuit.h"
#include "audio/CircuitLibrary.h"

#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using Catch::Matchers::WithinAbs;
using namespace ft::circuit;

namespace
{
    Netlist parse (std::string_view text)
    {
        std::string error;
        auto net = parseNetlist (text, error);
        INFO (error);
        REQUIRE (net.has_value());
        return *net;
    }

    /** Sinus durch die Schaltung; liefert die Ausgangsspannung nach dem Einschwingen (letzte `measure` Sekunden). */
    std::vector<double> run (Solver& s, double fs, double hz, double volts, double seconds = 0.3, double measure = 0.1)
    {
        const auto n = static_cast<int> (seconds * fs), keep = static_cast<int> (measure * fs);
        std::vector<double> out;
        for (int k = 0; k < n; ++k)
        {
            const auto y = s.tick (volts * std::sin (2.0 * std::numbers::pi * hz * k / fs));
            if (k >= n - keep)
                out.push_back (y);
        }
        return out;
    }

    double rms (const std::vector<double>& x)
    {
        double mean = 0.0;
        for (auto v : x)
            mean += v;
        mean /= static_cast<double> (x.size());
        double s = 0.0;
        for (auto v : x)
            s += (v - mean) * (v - mean);
        return std::sqrt (s / static_cast<double> (x.size()));
    }

    double mean (const std::vector<double>& x)
    {
        double m = 0.0;
        for (auto v : x)
            m += v;
        return m / static_cast<double> (x.size());
    }

    /** Betrag der k-ten Harmonischen (Goertzel ueber ganze Perioden). */
    double harmonic (const std::vector<double>& x, double fs, double f0, int k)
    {
        const auto w = 2.0 * std::numbers::pi * f0 * k / fs;
        double re = 0.0, im = 0.0;
        for (size_t n = 0; n < x.size(); ++n)
        {
            re += x[n] * std::cos (w * static_cast<double> (n));
            im += x[n] * std::sin (w * static_cast<double> (n));
        }
        return 2.0 * std::sqrt (re * re + im * im) / static_cast<double> (x.size());
    }

    double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

    /** Alle Regler gleich bzw. die ersten wie angegeben (Rest Mitte). */
    Controls knobs (std::initializer_list<double> first)
    {
        Controls c;
        c.fill (0.5);
        size_t k = 0;
        for (auto v : first)
            c[k++] = v;
        return c;
    }
    Controls all (double pos)
    {
        Controls c;
        c.fill (pos);
        return c;
    }

    Solver builtin (std::string_view id, double fs, Controls controls, const Netlist* given = nullptr)
    {
        Solver s;
        const auto net = given != nullptr ? *given : parse (builtinNetlist (id));
        REQUIRE (s.build (net, fs));
        s.setControls (controls);
        s.settle (net.settleSeconds);
        return s;
    }
}

TEST_CASE ("Schaltung: Netzliste lesen", "[circuit]")
{
    const auto net = parse (R"(
        name Test
        input in
        output out
        R1 in a 4k7
        C1 a 0 2u2      # Kommentar
        R2 a out 1meg
        P1 out w 0 100k log p2
    )");
    CHECK (net.name == "Test");
    REQUIRE (net.resistors.size() == 4);
    CHECK_THAT (net.resistors[0].r, WithinAbs (4700.0, 1e-9));
    CHECK_THAT (net.capacitors[0].c, WithinAbs (2.2e-6, 1e-15));
    CHECK_THAT (net.resistors[1].r, WithinAbs (1e6, 1e-6));
    CHECK (net.pots.size() == 1);
    CHECK (net.pots[0].param == 1);

    std::string error;
    CHECK_FALSE (parseNetlist ("input in\noutput out\nR1 in out 4x7\n", error));
    CHECK (error.find ("Zeile 3") != std::string::npos);
    CHECK_FALSE (parseNetlist ("input in\noutput out\nQ1 a b c bc999\n", error));
    CHECK (parseNetlist ("input in\noutput out\nR1 in out 1k\nP1 out w 0 10k lin p12\n", error)); // bis zu 12 Potis
    CHECK_FALSE (parseNetlist ("input in\noutput out\nR1 in out 1k\nP1 out w 0 10k lin p13\n", error));
    CHECK_FALSE (parseNetlist ("input in\nR1 in 0 1k\n", error)); // kein Ausgang
    CHECK_FALSE (parseNetlist ("input in\noutput out\nR1 in out 1k\nR1 out 0 1k\n", error)); // doppelt
}

TEST_CASE ("Schaltung: RC-Tiefpass rechnet linear richtig", "[circuit]")
{
    constexpr double fs = 96000.0;
    Solver s;
    REQUIRE (s.build (parse ("input in\noutput out\nR1 in out 1k\nC1 out 0 159.15n\n"), fs));
    const auto low = rms (run (s, fs, 50.0, 1.0)) * std::sqrt (2.0);
    const auto corner = rms (run (s, fs, 1000.0, 1.0)) * std::sqrt (2.0);
    const auto high = rms (run (s, fs, 10000.0, 1.0)) * std::sqrt (2.0);
    CHECK_THAT (low, WithinAbs (1.0, 0.01));
    CHECK_THAT (db (corner), WithinAbs (-3.01, 0.1));
    CHECK_THAT (db (high), WithinAbs (-20.0, 0.5)); // Trapezregel staucht hohe Frequenzen leicht
}

TEST_CASE ("Schaltung: Diodenbegrenzer und OPV", "[circuit]")
{
    constexpr double fs = 96000.0;
    Solver s;
    REQUIRE (s.build (parse ("input in\noutput out\nR1 in out 1k\nD1 out 0 1n4148\nD2 0 out 1n4148\n"), fs));
    const auto y = run (s, fs, 200.0, 5.0);
    const auto peak = *std::max_element (y.begin(), y.end());
    CHECK (peak > 0.55);
    CHECK (peak < 0.85);
    CHECK_THAT (mean (y), WithinAbs (0.0, 0.01));

    // nichtinvertierender Verstaerker, Verstaerkung 11 (ideal und LM308-Makromodell)
    for (const auto* model : { "ideal", "lm308" })
    {
        Solver o;
        REQUIRE (o.build (parse (std::string ("input in\noutput out\nX1 out in m ") + model + " -9 9\nR1 out m 10k\nR2 m 0 1k\n"), fs));
        o.settle (0.1);
        const auto gain = rms (run (o, fs, 200.0, 0.1)) / rms (std::vector<double> { 0.1 / std::sqrt (2.0), -0.1 / std::sqrt (2.0) });
        INFO (model);
        CHECK_THAT (gain, WithinAbs (11.0, 0.1));
    }
}

TEST_CASE ("Schaltung: eingebaute Pedale", "[circuit]")
{
    constexpr double fs = 96000.0;
    for (auto id : builtinCircuitIds())
    {
        INFO (std::string (id));
        const auto net = parse (builtinNetlist (id));
        Solver s;
        REQUIRE (s.build (net, fs * net.oversample / 2.0));
    }

    SECTION ("Overdrive: Mittenbuckel, Ton, Pegel ohne Gleichanteil")
    {
        auto s = builtin ("od-mitte", fs, knobs ({ 0.0, 0.5, 1.0 }));
        const auto g100 = db (rms (run (s, fs, 100.0, 0.005)) / (0.005 / std::sqrt (2.0)));
        const auto g1k = db (rms (run (s, fs, 1000.0, 0.005)) / (0.005 / std::sqrt (2.0)));
        WARN ("od-mitte Kleinsignal 100 Hz " << g100 << " dB, 1 kHz " << g1k << " dB");
        CHECK (g1k - g100 > 6.0);
        auto loud = run (s, fs, 220.0, 0.3);
        CHECK_THAT (mean (loud), WithinAbs (0.0, 0.01));
        WARN ("od-mitte 0,3 V: " << rms (loud) << " V eff");
    }
    SECTION ("Distortion: viel Verzerrung, Filter dunkelt ab")
    {
        auto s = builtin ("dist-filter", fs, knobs ({ 1.0, 0.0, 1.0 }));
        auto y = run (s, fs, 110.0, 0.2);
        const auto h1 = harmonic (y, fs, 110.0, 1), h3 = harmonic (y, fs, 110.0, 3);
        WARN ("dist-filter: " << rms (y) << " V eff, H3/H1 " << h3 / h1);
        CHECK (h3 / h1 > 0.2);
        s.setControls (knobs ({ 1.0, 1.0, 1.0 }));
        auto dark = run (s, fs, 110.0, 0.2);
        CHECK (harmonic (dark, fs, 110.0, 9) < 0.5 * harmonic (y, fs, 110.0, 9));
    }
    SECTION ("Germanium-Fuzz: asymmetrisch (gerade Obertoene)")
    {
        auto s = builtin ("fuzz-ge", fs * 2.0, knobs ({ 1.0, 1.0 }));
        auto y = run (s, fs * 2.0, 110.0, 0.2);
        const auto h1 = harmonic (y, fs * 2.0, 110.0, 1), h2 = harmonic (y, fs * 2.0, 110.0, 2);
        WARN ("fuzz-ge: " << rms (y) << " V eff, H2/H1 " << h2 / h1);
        CHECK (h2 / h1 > 0.05);
    }
}

TEST_CASE ("Schaltung: Rechenzeit", "[circuit]")
{
    for (auto id : builtinCircuitIds())
    {
        const auto net = parse (builtinNetlist (id));
        const auto fs = 48000.0 * net.oversample;
        Solver s;
        REQUIRE (s.build (net, fs));
        s.setControls (knobs ({ 1.0, 0.5, 0.7 }));
        s.settle (0.5);
        const auto t0 = std::chrono::steady_clock::now();
        double sink = 0.0;
        long iters = 0;
        for (int k = 0; k < static_cast<int> (fs); ++k)
        {
            sink += s.tick (0.3 * std::sin (2.0 * std::numbers::pi * 82.4 * k / fs));
            iters += s.lastIterations();
        }
        WARN (std::string (id) << ": im Mittel " << static_cast<double> (iters) / fs << " Newton-Schritte");
        const auto ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        WARN (std::string (id) << ": 1 s Audio in " << ms << " ms (" << ms / 10.0 << " % eines Kerns)");
        CHECK (std::isfinite (sink));
        // Zeitgrenze nur auf echten Rechnern: Geteilte CI-Maschinen (GitHub setzt CI) schwanken mit der Auslastung
        if (std::getenv ("CI") == nullptr)
            CHECK (ms < 300.0);
        else if (ms >= 300.0)
            WARN (std::string (id) << ": langsamer als 300 ms (CI-Maschine, nicht geprueft)");
    }
}


TEST_CASE ("Schaltung: alle eingebauten Pedale stabil, Pegel im Rahmen", "[circuit]")
{
    for (auto id : builtinCircuitIds())
    {
        INFO (std::string (id));
        const auto net = parse (builtinNetlist (id));
        const auto fs = 48000.0 * net.oversample;
        const auto gain = std::pow (10.0, net.gainDb / 20.0);
        for (const auto pos : { 0.0, 0.5, 1.0 })
        {
            INFO ("Regler " << pos);
            auto s = builtin (id, fs, all (pos));
            for (double hz : { 41.2, 220.0, 1000.0 })
            {
                auto y = run (s, fs, hz, 0.25, 0.3, 0.1);
                for (auto v : y)
                    REQUIRE (std::isfinite (v));
                // wie in der App: Hochpass 5 Hz gegen langsam ladende Ausgangskondensatoren
                double x1 = 0.0, y1 = 0.0;
                const auto a = std::exp (-2.0 * std::numbers::pi * 5.0 / fs);
                for (int pass = 0; pass < 2; ++pass)
                    for (auto& v : y)
                    {
                        const auto hp = v - x1 + a * y1;
                        x1 = v;
                        y1 = hp;
                        if (pass == 1)
                            v = hp;
                    }
                for (auto v : y)
                    REQUIRE (std::isfinite (v));
                CHECK (std::abs (mean (y)) < 0.15); // Koppelkondensatoren laden sich bei hartem Clipping kurz auf (wie echt)
                CHECK (*std::max_element (y.begin(), y.end()) < 20.0);
            }
            if (pos == 0.5)
            {
                // lauteres von 110 Hz und 1 kHz (Hoehenbooster schneiden die Tiefen absichtlich ab)
                const auto at = [&] (double hz) { return db (gain * rms (run (s, fs, hz, 0.25, 0.3, 0.1)) / (0.25 / std::sqrt (2.0))); };
                const auto level = std::max (at (110.0), at (1000.0));
                WARN (std::string (id) << ": Pegel bei Mittelstellung " << level << " dB");
                CHECK (level > -18.0);
                CHECK (level < 15.0); // Booster duerfen anheben
            }
        }
    }
}

// Diagnose (nur von Hand): FT_NET=<Datei mit Netzliste> FT_POS=<0..1> FT_HZ=<Hz> FT_SEC=<Dauer> FT_AMP=<Volt>
//   ft_tests "[.circuit-debug]"
TEST_CASE ("Schaltung: Diagnose", "[.circuit-debug]")
{
    const auto* path = std::getenv ("FT_NET");
    REQUIRE (path != nullptr);
    std::ifstream f (path);
    const std::string text ((std::istreambuf_iterator<char> (f)), std::istreambuf_iterator<char>());
    const auto net = parse (text);
    const auto fs = 48000.0 * net.oversample;
    const auto pos = std::getenv ("FT_POS") ? std::atof (std::getenv ("FT_POS")) : 1.0;
    const auto hz = std::getenv ("FT_HZ") ? std::atof (std::getenv ("FT_HZ")) : 110.0;
    const auto sec = std::getenv ("FT_SEC") ? std::atof (std::getenv ("FT_SEC")) : 0.2;
    const auto amp = std::getenv ("FT_AMP") ? std::atof (std::getenv ("FT_AMP")) : 0.25;
    auto s = builtin (std::string_view {}, fs, all (0.5), &net);
    auto controls = all (pos);
    if (const auto* list = std::getenv ("FT_KNOBS")) // z. B. "0.3,0.8,0.2": p1, p2, p3 ...
    {
        std::string text (list);
        size_t k = 0, start = 0;
        while (k < controls.size() && start <= text.size())
        {
            const auto end = text.find (',', start);
            controls[k++] = std::atof (text.substr (start, end - start).c_str());
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
    }
    s.setControls (controls);
    s.settle (std::getenv ("FT_SETTLE") ? std::atof (std::getenv ("FT_SETTLE")) : net.settleSeconds);
    int maxIt = 0, stepAt = 0;
    double peak = 0.0, last = 0.0, step = 0.0;
    const auto n = static_cast<int> (sec * fs);
    for (int k = 0; k < n; ++k)
    {
        const auto y = s.tick (amp * std::sin (2.0 * std::numbers::pi * hz * k / fs));
        maxIt = std::max (maxIt, s.lastIterations());
        peak = std::max (peak, std::abs (y));
        if (k > 0 && std::abs (y - last) > step)
        {
            step = std::abs (y - last);
            stepAt = k;
        }
        last = y;
        if (k % (n / 40) == 0)
            WARN ("k " << k << " y " << y << " it " << s.lastIterations());
    }
    WARN ("Spitze " << peak << ", hoechstens " << maxIt << " Newton-Schritte; groesster Schritt " << step << " bei "
                    << 1000.0 * stepAt / fs << " ms");
}

TEST_CASE ("Schaltung: Spule, Zenerdiode, MOSFET und CMOS-Inverter", "[circuit]")
{
    constexpr double fs = 96000.0;

    // Reihenschwingkreis: Spannung am Widerstand am groessten bei f0 = 1 / (2 pi sqrt(LC)) = 1006 Hz
    {
        Solver s;
        REQUIRE (s.build (parse ("input in\noutput out\nL1 in a 500m\nC1 a out 50n\nR1 out 0 1k\n"), fs));
        double best = 0.0, bestHz = 0.0;
        for (double hz = 700.0; hz <= 1400.0; hz += 25.0)
        {
            s.reset();
            const auto g = rms (run (s, fs, hz, 1.0, 0.2, 0.05)) * std::sqrt (2.0);
            if (g > best)
            {
                best = g;
                bestHz = hz;
            }
        }
        CHECK_THAT (bestHz, WithinAbs (1006.6, 30.0));
        CHECK_THAT (best, WithinAbs (1.0, 0.05)); // in Resonanz heben sich L und C auf
    }

    // Zenerdiode (5,1 V) begrenzt in Sperrrichtung bei etwa 5,1 V, in Durchlassrichtung bei etwa 0,7 V
    {
        Solver s;
        REQUIRE (s.build (parse ("input in\noutput out\nR1 in out 1k\nZ1 0 out 5.1\n"), fs));
        const auto y = run (s, fs, 100.0, 9.0);
        CHECK_THAT (*std::max_element (y.begin(), y.end()), WithinAbs (5.2, 0.3));
        CHECK_THAT (*std::min_element (y.begin(), y.end()), WithinAbs (-0.7, 0.2));
    }

    // MOSFET als Schalter: Gate 9 V leitet (Ausgang nahe 0), Gate 0 V sperrt (Ausgang 9 V)
    {
        Solver on, off;
        REQUIRE (on.build (parse ("input in\noutput out\nV1 v 0 9\nVG g 0 9\nR1 v out 10k\nM1 out g 0 2n7000\nR2 in 0 1k\n"), fs));
        REQUIRE (off.build (parse ("input in\noutput out\nV1 v 0 9\nVG g 0 0\nR1 v out 10k\nM1 out g 0 2n7000\nR2 in 0 1k\n"), fs));
        on.settle (0.01);
        off.settle (0.01);
        CHECK (on.tick (0.0) < 0.5);
        CHECK_THAT (off.tick (0.0), WithinAbs (9.0, 0.05));
    }

    // CMOS-Inverter mit 1M Gegenkopplung und 100k Vorwiderstand: invertierender Verstaerker um die Mittenspannung
    {
        Solver s;
        REQUIRE (s.build (parse ("input in\noutput out\nV9 v 0 9\nC1 in a 1u\nR1 a m 100k\nU1 o m v cd4049\nR2 o m 1M\nC2 o out 1u\nR3 out 0 100k\n"), fs));
        s.settle (0.5);
        const auto y = run (s, fs, 220.0, 0.01, 0.3, 0.1);
        const auto gain = rms (y) / (0.01 / std::sqrt (2.0));
        WARN ("CMOS-Inverter: Verstaerkung " << gain);
        CHECK (gain > 3.0);
        CHECK (gain < 10.5);
        auto loud = run (s, fs, 220.0, 2.0, 0.3, 0.1);
        CHECK (*std::max_element (loud.begin(), loud.end()) < 4.6); // weich begrenzt an den Versorgungsgrenzen
    }
}

TEST_CASE ("Schaltung: Wah-Pedale verschieben die Resonanz", "[circuit]")
{
    for (const auto* id : { "wah-cry", "wah-vox" })
    {
        INFO (id);
        const auto net = parse (builtinNetlist (id));
        const auto fs = 48000.0 * net.oversample;
        std::array<double, 2> peaks {};
        for (int k = 0; k < 2; ++k)
        {
            auto s = builtin (id, fs, all (k == 0 ? 0.1 : 0.9));
            double best = 0.0;
            for (double hz = 200.0; hz <= 3500.0; hz *= 1.06)
            {
                const auto g = rms (run (s, fs, hz, 0.02, 0.12, 0.04));
                if (g > best)
                {
                    best = g;
                    peaks[static_cast<size_t> (k)] = hz;
                }
            }
        }
        WARN (id << ": Resonanz " << peaks[0] << " Hz bzw. " << peaks[1] << " Hz");
        CHECK (peaks[0] != peaks[1]);
        CHECK (std::max (peaks[0], peaks[1]) > 1.8 * std::min (peaks[0], peaks[1])); // mindestens gut eine Oktave
        CHECK (std::min (peaks[0], peaks[1]) > 250.0);
        CHECK (std::max (peaks[0], peaks[1]) < 3000.0);
    }
}

TEST_CASE ("Schaltung: Phaser schwingen und verschieben die Kerbe", "[circuit]")
{
    // Ton von 700 Hz: Wandert die Kerbe darueber, wird er periodisch leise. Gemessen in 20-ms-Fenstern.
    for (const auto* id : { "phase-2", "phase-4" })
    {
        INFO (id);
        const auto net = parse (builtinNetlist (id));
        const auto fs = 48000.0 * net.oversample;
        std::array<int, 2> swings {};
        for (int k = 0; k < 2; ++k)
        {
            auto s = builtin (id, fs, all (k == 0 ? 0.3 : 0.8));
            const auto y = run (s, fs, 700.0, 0.1, 4.0, 4.0);
            const auto win = static_cast<size_t> (0.02 * fs);
            std::vector<double> level;
            for (size_t i = 0; i + win <= y.size(); i += win)
                level.push_back (db (rms ({ y.begin() + static_cast<std::ptrdiff_t> (i), y.begin() + static_cast<std::ptrdiff_t> (i + win) })));
            const auto [lo, hi] = std::minmax_element (level.begin(), level.end());
            WARN (id << " Stellung " << k << ": Pegel " << *lo << " bis " << *hi << " dB");
            CHECK (*hi - *lo > 10.0); // deutliche Kerbe
            // Wie oft kreuzt der Pegel seine Mitte? (= doppelte Zahl der LFO-Perioden)
            const auto mid = 0.5 * (*lo + *hi);
            for (size_t i = 1; i < level.size(); ++i)
                if ((level[i - 1] < mid) != (level[i] < mid))
                    ++swings[static_cast<size_t> (k)];
        }
        WARN (id << ": " << swings[0] << " bzw. " << swings[1] << " Wechsel in 4 s");
        CHECK (swings[0] >= 2);
        CHECK (swings[1] > swings[0]); // Speed dreht schneller
    }
}

TEST_CASE ("Schaltung: Echo (PT2399) kommt nach der eingestellten Zeit", "[circuit]")
{
    // kurzer Ton, dann Stille: das Echo liegt dort, wo die Datenblattformel es erwartet
    // (11,46 ms/kOhm * (Widerstand am VCO-Anschluss + 2,59 kOhm))
    struct Case { const char* id; Controls knobs; double expectMs; };
    const Case cases[] {
        { "delay-blue", knobs ({ 0.0, 0.0, 1.0 }), 11.46 * (2.7 + 2.59) },
        { "delay-blue", knobs ({ 1.0, 0.0, 1.0 }), 11.46 * (2.7 + 50.0 + 2.59) },
        { "delay-faux", knobs ({ 0.0, 0.0, 1.0, 0.5 }), 11.46 * (2.2 + 2.59) },
        { "delay-faux", knobs ({ 1.0, 0.0, 1.0, 0.5 }), 11.46 * (2.2 + 50.0 + 2.59) },
    };
    for (const auto& c : cases)
    {
        INFO (c.id << " erwartet " << c.expectMs << " ms");
        const auto net = parse (builtinNetlist (c.id));
        const auto fs = 48000.0 * net.oversample;
        auto s = builtin (c.id, fs, c.knobs);
        const auto burst = static_cast<int> (0.02 * fs), total = static_cast<int> (1.0 * fs);
        std::vector<double> y;
        for (int k = 0; k < total; ++k)
            y.push_back (s.tick (k < burst ? 0.3 * std::sin (2.0 * std::numbers::pi * 300.0 * k / fs) : 0.0));
        // lautestes 5-ms-Fenster nach dem Ende des trockenen Tons (plus Ausklingen der Filter)
        const auto win = static_cast<int> (0.005 * fs);
        double best = 0.0;
        int bestAt = 0;
        for (int k = burst + static_cast<int> (0.02 * fs); k + win < total; k += win / 2)
        {
            double e = 0.0;
            for (int j = 0; j < win; ++j)
                e += y[static_cast<size_t> (k + j)] * y[static_cast<size_t> (k + j)];
            if (e > best)
            {
                best = e;
                bestAt = k;
            }
        }
        const auto echoMs = 1000.0 * (bestAt + win / 2) / fs - 10.0; // Mitte des Tons liegt bei 10 ms
        WARN (c.id << ": Echo nach " << echoMs << " ms (erwartet " << c.expectMs << ")");
        CHECK (std::abs (echoMs - c.expectMs) < 0.08 * c.expectMs + 5.0);
    }
}

TEST_CASE ("Schaltung: Chorus (PT2399) moduliert die Verzoegerung", "[circuit]")
{
    // Dauerton: trocken und moduliert verzoegert ueberlagert schwankt der Pegel (Kammfilter wandert);
    // mit mehr Depth staerker
    std::array<double, 2> swing {};
    for (int k = 0; k < 2; ++k)
    {
        const auto net = parse (builtinNetlist ("chorus-angel"));
        const auto fs = 48000.0 * net.oversample;
        auto s = builtin ("chorus-angel", fs, knobs ({ 0.5, k == 0 ? 0.0 : 1.0 }));
        const auto y = run (s, fs, 700.0, 0.1, 2.0, 2.0);
        const auto win = static_cast<size_t> (0.02 * fs);
        double lo = 1e9, hi = -1e9;
        for (size_t i = 0; i + win <= y.size(); i += win)
        {
            const auto l = db (rms ({ y.begin() + static_cast<std::ptrdiff_t> (i), y.begin() + static_cast<std::ptrdiff_t> (i + win) }));
            lo = std::min (lo, l);
            hi = std::max (hi, l);
        }
        swing[static_cast<size_t> (k)] = hi - lo;
    }
    WARN ("Chorus: Pegelschwankung " << swing[0] << " dB (Depth 0) bzw. " << swing[1] << " dB (Depth voll)");
    CHECK (swing[1] > 3.0);
    CHECK (swing[1] > swing[0] + 1.0);
}

TEST_CASE ("Schaltung: Hallmodul klingt nach, Decay verlaengert", "[circuit]")
{
    // kurzer Ton, dann Stille: 0,4 .. 0,7 s danach ist noch Hall da, mit Decay voll deutlich mehr
    std::array<double, 2> tail {};
    for (int k = 0; k < 2; ++k)
    {
        const auto net = parse (builtinNetlist ("reverb-3"));
        const auto fs = 48000.0 * net.oversample;
        auto s = builtin ("reverb-3", fs, knobs ({ k == 0 ? 0.0 : 1.0, 1.0 }));
        const auto burst = static_cast<int> (0.05 * fs), total = static_cast<int> (0.75 * fs);
        std::vector<double> late;
        for (int n = 0; n < total; ++n)
        {
            const auto y = s.tick (n < burst ? 0.3 * std::sin (2.0 * std::numbers::pi * 300.0 * n / fs) : 0.0);
            if (n > static_cast<int> (0.45 * fs))
                late.push_back (y);
        }
        tail[static_cast<size_t> (k)] = db (rms (late));
    }
    WARN ("Nachhall: " << tail[0] << " dB (Decay 0) bzw. " << tail[1] << " dB (Decay voll)");
    CHECK (tail[1] > -70.0);
    CHECK (tail[1] > tail[0] + 10.0);
}

TEST_CASE ("Schaltung: Tremolos schwanken im Pegel, Speed beschleunigt", "[circuit]")
{
    // Dauerton, Pegel in 10-ms-Fenstern: deutliche Schwankung; Zahl der Wechsel um die Mitte steigt mit Speed
    struct Case { const char* id; Controls slow, fast; };
    const Case cases[] {
        { "trem-wave", knobs ({ 0.2, 1.0, 0.5, 0.5, 0.5 }), knobs ({ 0.7, 1.0, 0.5, 0.5, 0.5 }) },
        { "trem-kay", knobs ({ 0.2 }), knobs ({ 0.8 }) },
        { "trem-puls", knobs ({ 0.2, 1.0, 0.7 }), knobs ({ 0.6, 1.0, 0.7 }) },
    };
    for (const auto& c : cases)
    {
        INFO (c.id);
        const auto net = parse (builtinNetlist (c.id));
        const auto fs = 48000.0 * net.oversample;
        std::array<int, 2> swings {};
        for (int k = 0; k < 2; ++k)
        {
            auto s = builtin (c.id, fs, k == 0 ? c.slow : c.fast);
            const auto y = run (s, fs, 330.0, 0.05, 3.0, 3.0);
            const auto win = static_cast<size_t> (0.01 * fs);
            std::vector<double> level;
            for (size_t i = 0; i + win <= y.size(); i += win)
                level.push_back (db (rms ({ y.begin() + static_cast<std::ptrdiff_t> (i), y.begin() + static_cast<std::ptrdiff_t> (i + win) })));
            const auto [lo, hi] = std::minmax_element (level.begin(), level.end());
            WARN (c.id << " Stellung " << k << ": Pegel " << *lo << " bis " << *hi << " dB");
            CHECK (*hi - *lo > 6.0);
            const auto mid = 0.5 * (*lo + *hi);
            for (size_t i = 1; i < level.size(); ++i)
                if ((level[i - 1] < mid) != (level[i] < mid))
                    ++swings[static_cast<size_t> (k)];
        }
        WARN (c.id << ": " << swings[0] << " bzw. " << swings[1] << " Wechsel in 3 s");
        CHECK (swings[0] >= 2);
        CHECK (swings[1] > swings[0]);
    }
}
