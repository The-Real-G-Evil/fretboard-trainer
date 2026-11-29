#include "audio/Circuit.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <numbers>
#include <sstream>

namespace ft::circuit
{

namespace
{
    constexpr double thermalVoltage = 0.025852; // kT/q bei 27 °C
    constexpr double gmin = 1e-12;              // kleiner Leitwert gegen schwebende Knoten
    constexpr int maxNewton = 40;
    constexpr double opampClampIs = 1e-14, opampClampNvt = thermalVoltage; // Begrenzung im OPV-Makromodell
    const double opampVcrit = opampClampNvt * std::log (opampClampNvt / (std::sqrt (2.0) * opampClampIs));

    // ---------- Bauteilmodelle (typische SPICE-Werte)

    struct DiodeModel { double is, n; };
    struct BjtModel { double is, bf, br, n; bool pnp; };
    struct JfetModel { double vto, beta, lambda; };
    struct OpampModel { double gbw, slew, headroom; bool ideal; };

    const std::map<std::string, DiodeModel>& diodeModels()
    {
        static const std::map<std::string, DiodeModel> m {
            { "1n4148", { 2.52e-9, 1.752 } }, { "1n914", { 2.52e-9, 1.752 } }, { "bas16", { 2.52e-9, 1.752 } },
            { "1n4001", { 14.1e-9, 1.984 } }, { "1n4007", { 14.1e-9, 1.984 } },
            { "1n34a", { 2.0e-7, 1.3 } }, { "1n60", { 2.0e-7, 1.3 } }, { "oa90", { 2.0e-7, 1.3 } }, { "ge", { 2.0e-7, 1.3 } },
            { "1n5817", { 3.0e-6, 1.0 } }, { "bat41", { 1.0e-7, 1.05 } },
            { "led", { 5.0e-17, 2.0 } }, { "led-red", { 5.0e-17, 2.0 } }, { "led-green", { 1.0e-18, 2.0 } },
            { "si", { 2.52e-9, 1.752 } },
        };
        return m;
    }

    const std::map<std::string, BjtModel>& bjtModels()
    {
        static const std::map<std::string, BjtModel> m {
            { "2n3904", { 6.734e-15, 416.4, 0.737, 1.0, false } },
            { "2n2222", { 14.34e-15, 255.9, 6.09, 1.0, false } },
            { "2n5088", { 5.9e-15, 900.0, 1.0, 1.0, false } }, { "2n5089", { 5.9e-15, 1200.0, 1.0, 1.0, false } },
            { "bc549", { 1.8e-14, 500.0, 1.0, 1.0, false } }, { "bc109", { 1.8e-14, 400.0, 1.0, 1.0, false } },
            { "bc108", { 1.8e-14, 300.0, 1.0, 1.0, false } }, { "bc547", { 1.8e-14, 300.0, 1.0, 1.0, false } },
            { "si-npn", { 1.0e-14, 300.0, 1.0, 1.0, false } },
            // Darlington (2N5306 u. a.) als ein Bauteil: doppelte Basis-Emitter-Spannung, quadrierte Verstaerkung
            { "2n5306", { 1.0e-14, 7000.0, 1.0, 2.0, false } }, { "mpsa13", { 1.0e-14, 5000.0, 1.0, 2.0, false } },
            { "mpsa18", { 6.0e-15, 1000.0, 1.0, 1.0, false } }, { "2sc1815", { 1.0e-14, 300.0, 1.0, 1.0, false } },
            { "2n3906", { 1.41e-15, 180.7, 4.977, 1.0, true } }, { "bc557", { 1.0e-14, 300.0, 1.0, 1.0, true } },
            { "si-pnp", { 1.0e-14, 200.0, 1.0, 1.0, true } },
            { "2n5087", { 6.5e-15, 400.0, 1.0, 1.0, true } }, { "2n4125", { 1.0e-14, 150.0, 1.0, 1.0, true } },
            { "bc327", { 1.0e-14, 250.0, 1.0, 1.0, true } }, { "bc337", { 1.0e-14, 250.0, 1.0, 1.0, false } },
            // Germanium: hoher Sperrstrom, kleine Basis-Emitter-Spannung
            { "ac128", { 1.0e-6, 80.0, 5.0, 1.1, true } }, { "nkt275", { 1.0e-6, 80.0, 5.0, 1.1, true } },
            { "oc75", { 1.0e-6, 70.0, 5.0, 1.1, true } }, { "ge-pnp", { 1.0e-6, 80.0, 5.0, 1.1, true } },
            { "ac127", { 1.0e-6, 80.0, 5.0, 1.1, false } }, { "2n388", { 1.0e-6, 80.0, 5.0, 1.1, false } },
            { "ge-npn", { 1.0e-6, 80.0, 5.0, 1.1, false } },
        };
        return m;
    }

    const std::map<std::string, JfetModel>& jfetModels()
    {
        static const std::map<std::string, JfetModel> m {
            { "2n5457", { -1.37, 1.125e-3, 2.3e-3 } }, { "2n5458", { -2.2, 1.0e-3, 2.3e-3 } },
            { "2n5459", { -3.0, 0.9e-3, 2.3e-3 } }, { "j201", { -0.8, 1.3e-3, 2.3e-3 } },
            { "2n5952", { -2.0, 1.2e-3, 2.3e-3 } }, { "mpf102", { -3.0, 1.6e-3, 2.3e-3 } },
            { "j112", { -2.5, 4.0e-3, 2.3e-3 } }, { "j113", { -1.5, 4.0e-3, 2.3e-3 } },
        };
        return m;
    }

    struct MosfetModel { double vto, beta, lambda; bool pchannel; };

    const std::map<std::string, MosfetModel>& mosfetModels()
    {
        static const std::map<std::string, MosfetModel> m {
            { "2n7000", { 2.1, 0.05, 0.01, false } }, { "bs170", { 2.0, 0.06, 0.01, false } },
            { "bs250", { 2.0, 0.05, 0.01, true } },
            // Transistoren eines ungepufferten CMOS-Inverters (CD4049UB, 4069UB) bei 9 V
            { "cd4049-n", { 1.4, 0.8e-3, 0.03, false } }, { "cd4049-p", { 1.4, 0.8e-3, 0.03, true } },
        };
        return m;
    }

    constexpr double gyratorGm = 1e-3; // Spule als Gyrator: L = C / gm^2

    const std::map<std::string, OpampModel>& opampModels()
    {
        static const std::map<std::string, OpampModel> m {
            { "ideal", { 0, 0, 0, true } },
            { "4558", { 3.0e6, 1.7e6, 1.5, false } }, { "jrc4558", { 3.0e6, 1.7e6, 1.5, false } },
            { "rc4558", { 3.0e6, 1.7e6, 1.5, false } }, { "tl072", { 3.0e6, 13.0e6, 1.5, false } },
            { "tl082", { 3.0e6, 13.0e6, 1.5, false } }, { "tl071", { 3.0e6, 13.0e6, 1.5, false } },
            { "lm308", { 1.0e6, 0.3e6, 1.5, false } }, { "op07", { 0.6e6, 0.3e6, 1.5, false } },
            { "lm741", { 1.0e6, 0.5e6, 2.0, false } }, { "ne5532", { 10.0e6, 9.0e6, 1.5, false } },
            { "lm358", { 1.0e6, 0.3e6, 1.5, false } }, { "lm1458", { 1.0e6, 0.5e6, 2.0, false } },
            { "lm833", { 15.0e6, 7.0e6, 1.5, false } }, { "tl074", { 3.0e6, 13.0e6, 1.5, false } },
            { "lm4558", { 3.0e6, 1.7e6, 1.5, false } }, { "op275", { 9.0e6, 22.0e6, 1.0, false } }, { "ca3130", { 15.0e6, 10.0e6, 0.3, false } },
            // LM386 (Leistungsverstaerker) als OPV: Beschaltung mit internen Widerstaenden in der Netzliste
            { "lm386", { 6.0e6, 1.0e6, 1.0, false } },
        };
        return m;
    }

    std::string lower (std::string s)
    {
        std::transform (s.begin(), s.end(), s.begin(), [] (unsigned char c) { return static_cast<char> (std::tolower (c)); });
        return s;
    }

    /** 2.2M, 4k7, 470R, 100n, 2u2, 2µ2, 1meg, 33p -> Zahl; nullopt bei Unsinn. */
    std::optional<double> parseValue (std::string s)
    {
        // µ (UTF-8) als u
        for (size_t pos; (pos = s.find ("\xc2\xb5")) != std::string::npos;)
            s.replace (pos, 2, "u");
        std::replace (s.begin(), s.end(), ',', '.');
        size_t k = 0;
        std::string number;
        while (k < s.size() && (std::isdigit (static_cast<unsigned char> (s[k])) || s[k] == '.' || (k == 0 && (s[k] == '-' || s[k] == '+'))))
            number += s[k++];
        double mult = 1.0;
        std::string rest = s.substr (k);
        const auto lrest = lower (rest);
        size_t used = 0;
        if (lrest.rfind ("meg", 0) == 0) { mult = 1e6; used = 3; }
        else if (! rest.empty())
        {
            switch (rest[0])
            {
                case 'p': mult = 1e-12; used = 1; break;
                case 'n': mult = 1e-9; used = 1; break;
                case 'u': mult = 1e-6; used = 1; break;
                case 'm': mult = 1e-3; used = 1; break;
                case 'k': case 'K': mult = 1e3; used = 1; break;
                case 'M': mult = 1e6; used = 1; break;
                case 'R': case 'r': mult = 1.0; used = 1; break;
                case 'V': case 'v': case 'F': case 'f': mult = 1.0; used = 1; break;
                default: return std::nullopt;
            }
        }
        // 4k7: Ziffern nach dem Vorsatz sind Nachkommastellen
        std::string tail = rest.substr (used);
        if (! tail.empty())
        {
            if (! std::all_of (tail.begin(), tail.end(), [] (char c) { return std::isdigit (static_cast<unsigned char> (c)); })
                || number.find ('.') != std::string::npos)
            {
                // erlaubt: Einheitenreste wie "F" oder "Ohm"
                const auto lt = lower (tail);
                if (lt != "f" && lt != "ohm" && lt != "v" && lt != "h")
                    return std::nullopt;
                tail.clear();
            }
            else
                number += "." + tail;
        }
        if (number.empty() || number == "-" || number == "+")
            return std::nullopt;
        char* end = nullptr;
        const auto x = std::strtod (number.c_str(), &end);
        if (end == number.c_str() || ! std::isfinite (x))
            return std::nullopt;
        return x * mult;
    }

    double taperFraction (Taper t, double pos)
    {
        pos = std::clamp (pos, 0.0, 1.0);
        switch (t)
        {
            case Taper::lin: return pos;
            case Taper::log: return (std::pow (81.0, pos) - 1.0) / 80.0;        // 10 % in der Mitte (Kennlinie A)
            case Taper::rlog: return 1.0 - (std::pow (81.0, 1.0 - pos) - 1.0) / 80.0;
        }
        return pos;
    }

    double safeExp (double x) noexcept
    {
        // oberhalb von 60 linear fortsetzen (kein Ueberlauf in Newton-Zwischenschritten)
        if (x > 60.0)
            return std::exp (60.0) * (1.0 + x - 60.0);
        return std::exp (x);
    }

    /** SPICE-Schrittbegrenzung fuer Sperrschichten (pnjlim). */
    double limitJunction (double vnew, double vold, double nvt, double vcrit) noexcept
    {
        if (vnew > vcrit && std::abs (vnew - vold) > 2.0 * nvt)
        {
            if (vold > 0.0)
            {
                const auto arg = 1.0 + (vnew - vold) / nvt;
                return arg > 0.0 ? vold + nvt * std::log (arg) : vcrit;
            }
            return nvt * std::log (std::max (vnew / nvt, 1e-12));
        }
        return vnew;
    }

    /** Gauss-Jordan-Inversion mit Spaltenpivot (n x n, zeilenweise), ohne Speicheranforderung. */
    bool invert (const double* m, double* inv, double* work, int n) noexcept
    {
        std::copy (m, m + n * n, work);
        for (int r = 0; r < n; ++r)
            for (int c = 0; c < n; ++c)
                inv[r * n + c] = r == c ? 1.0 : 0.0;
        for (int col = 0; col < n; ++col)
        {
            int best = col;
            for (int r = col + 1; r < n; ++r)
                if (std::abs (work[r * n + col]) > std::abs (work[best * n + col]))
                    best = r;
            if (std::abs (work[best * n + col]) < 1e-300)
                return false;
            if (best != col)
                for (int c = 0; c < n; ++c)
                {
                    std::swap (work[col * n + c], work[best * n + c]);
                    std::swap (inv[col * n + c], inv[best * n + c]);
                }
            const auto d = 1.0 / work[col * n + col];
            for (int c = 0; c < n; ++c)
            {
                work[col * n + c] *= d;
                inv[col * n + c] *= d;
            }
            for (int r = 0; r < n; ++r)
            {
                if (r == col)
                    continue;
                const auto f = work[r * n + col];
                if (f == 0.0)
                    continue;
                for (int c = 0; c < n; ++c)
                {
                    work[r * n + c] -= f * work[col * n + c];
                    inv[r * n + c] -= f * inv[col * n + c];
                }
            }
        }
        return true;
    }

    /** Loest a x = b (n x n, a wird zerstoert); false bei singulaerer Matrix. */
    bool solveInPlace (double* a, double* b, int n) noexcept
    {
        for (int col = 0; col < n; ++col)
        {
            int best = col;
            for (int r = col + 1; r < n; ++r)
                if (std::abs (a[r * n + col]) > std::abs (a[best * n + col]))
                    best = r;
            if (std::abs (a[best * n + col]) < 1e-300)
                return false;
            if (best != col)
            {
                for (int c = 0; c < n; ++c)
                    std::swap (a[col * n + c], a[best * n + c]);
                std::swap (b[col], b[best]);
            }
            const auto d = 1.0 / a[col * n + col];
            for (int r = col + 1; r < n; ++r)
            {
                const auto f = a[r * n + col] * d;
                if (f == 0.0)
                    continue;
                for (int c = col; c < n; ++c)
                    a[r * n + c] -= f * a[col * n + c];
                b[r] -= f * b[col];
            }
        }
        for (int r = n - 1; r >= 0; --r)
        {
            auto s = b[r];
            for (int c = r + 1; c < n; ++c)
                s -= a[r * n + c] * b[c];
            b[r] = s / a[r * n + r];
        }
        return true;
    }
}

// ---------- Netzliste lesen

std::optional<Netlist> parseNetlist (std::string_view text, std::string& error)
{
    Netlist net;
    std::map<std::string, int> nodeIndex;
    std::map<std::string, int> names;
    std::string inputNode;
    int lineNo = 0;

    const auto fail = [&] (const std::string& what) -> std::optional<Netlist>
    {
        error = "Zeile " + std::to_string (lineNo) + ": " + what;
        return std::nullopt;
    };
    const auto node = [&] (const std::string& raw) -> int
    {
        const auto n = lower (raw);
        if (n == "0" || n == "gnd")
            return -1;
        if (const auto it = nodeIndex.find (n); it != nodeIndex.end())
            return it->second;
        const auto idx = static_cast<int> (net.nodes.size());
        nodeIndex[n] = idx;
        net.nodes.push_back (n);
        return idx;
    };
    const auto addPort = [&] (int a, int b)
    {
        net.ports.push_back ({ a, b });
        return static_cast<int> (net.ports.size()) - 1;
    };
    // key=value hinter dem Modell
    const auto options = [] (const std::vector<std::string>& tok, size_t from, std::map<std::string, double>& out) -> bool
    {
        for (size_t k = from; k < tok.size(); ++k)
        {
            const auto eq = tok[k].find ('=');
            if (eq == std::string::npos)
                return false;
            const auto v = parseValue (tok[k].substr (eq + 1));
            if (! v)
                return false;
            out[lower (tok[k].substr (0, eq))] = *v;
        }
        return true;
    };
    const auto opt = [] (const std::map<std::string, double>& o, const char* key, double def)
    {
        const auto it = o.find (key);
        return it == o.end() ? def : it->second;
    };

    std::istringstream in { std::string (text) };
    std::string line;
    while (std::getline (in, line))
    {
        ++lineNo;
        if (const auto c = line.find_first_of ("#;"); c != std::string::npos)
            line.erase (c);
        std::istringstream ls (line);
        std::vector<std::string> tok;
        for (std::string t; ls >> t;)
            tok.push_back (t);
        if (tok.empty())
            continue;

        const auto key = lower (tok[0]);
        if (key == "name")
        {
            const auto p = line.find_first_not_of (" \t", line.find (tok[0]) + tok[0].size());
            net.name = p == std::string::npos ? "" : line.substr (p);
            while (! net.name.empty() && std::isspace (static_cast<unsigned char> (net.name.back())))
                net.name.pop_back();
            continue;
        }
        if (key == "input" || key == "output")
        {
            if (tok.size() != 2)
                return fail (key + ": ein Knoten erwartet");
            if (key == "input")
                inputNode = tok[1];
            else
                net.output = node (tok[1]);
            continue;
        }
        if (key == "oversample" || key == "gain" || key == "inputvolts" || key == "settle")
        {
            const auto v = tok.size() == 2 ? parseValue (tok[1]) : std::nullopt;
            if (! v)
                return fail (key + ": Zahl erwartet");
            if (key == "oversample")
                net.oversample = std::clamp (static_cast<int> (*v), 1, 4);
            else if (key == "gain")
                net.gainDb = std::clamp (*v, -60.0, 60.0);
            else if (key == "settle")
                net.settleSeconds = std::clamp (*v, 0.1, 10.0);
            else
                net.inputVolts = std::clamp (*v, 0.01, 100.0);
            continue;
        }
        if (key == "param")
            continue; // nur Beschreibung

        if (names.count (key) != 0)
            return fail ("Bauteil " + tok[0] + " doppelt");
        names[key] = lineNo;
        const auto kind = static_cast<char> (std::toupper (static_cast<unsigned char> (tok[0][0])));
        const auto need = [&] (size_t n) { return tok.size() >= n; };

        switch (kind)
        {
            case 'R':
            case 'C':
            case 'V':
            {
                if (! need (4))
                    return fail (tok[0] + ": zwei Knoten und ein Wert erwartet");
                const auto v = parseValue (tok[3]);
                if (! v || (kind != 'V' && *v <= 0.0))
                    return fail (tok[0] + ": Wert " + tok[3] + " unbrauchbar");
                const auto a = node (tok[1]), b = node (tok[2]);
                if (kind == 'R')
                    net.resistors.push_back ({ a, b, *v });
                else if (kind == 'C')
                    net.capacitors.push_back ({ a, b, *v });
                else
                    net.sources.push_back ({ a, b, *v, false });
                break;
            }
            case 'D':
            {
                if (! need (4))
                    return fail (tok[0] + ": Anode, Kathode und Modell erwartet");
                const auto it = diodeModels().find (lower (tok[3]));
                if (it == diodeModels().end())
                    return fail (tok[0] + ": Diodenmodell " + tok[3] + " unbekannt");
                std::map<std::string, double> o;
                if (! options (tok, 4, o))
                    return fail (tok[0] + ": Zusatzwerte als name=wert");
                Netlist::Device d;
                d.kind = Netlist::Kind::diode;
                const auto a = node (tok[1]), b = node (tok[2]);
                // Dioden am selben Knotenpaar (z. B. antiparallel) teilen sich einen Port: kleineres Gleichungssystem.
                // p[2] = Richtung (+1 / -1), p[3] = 1 fuer weitere Dioden am Port (Stroeme addieren)
                d.port = -1;
                for (const auto& other : net.devices)
                    if (other.kind == Netlist::Kind::diode)
                    {
                        const auto& op = net.ports[static_cast<size_t> (other.port)];
                        if ((op.a == a && op.b == b) || (op.a == b && op.b == a))
                        {
                            d.port = other.port;
                            d.p = { opt (o, "is", it->second.is), opt (o, "n", it->second.n), op.a == a ? 1.0 : -1.0, 1.0 };
                            break;
                        }
                    }
                if (d.port < 0)
                {
                    d.port = addPort (a, b);
                    d.p = { opt (o, "is", it->second.is), opt (o, "n", it->second.n), 1.0, 0.0 };
                }
                net.devices.push_back (d);
                break;
            }
            case 'Q':
            {
                if (! need (5))
                    return fail (tok[0] + ": Kollektor, Basis, Emitter und Modell erwartet");
                const auto it = bjtModels().find (lower (tok[4]));
                if (it == bjtModels().end())
                    return fail (tok[0] + ": Transistormodell " + tok[4] + " unbekannt");
                std::map<std::string, double> o;
                if (! options (tok, 5, o))
                    return fail (tok[0] + ": Zusatzwerte als name=wert");
                const auto c = node (tok[1]), b = node (tok[2]), e = node (tok[3]);
                Netlist::Device d;
                d.kind = Netlist::Kind::bjt;
                // NPN: Ports (B,E) und (B,C); PNP gespiegelt: (E,B) und (C,B) – gleiche Gleichungen
                d.port = it->second.pnp ? addPort (e, b) : addPort (b, e);
                it->second.pnp ? addPort (c, b) : addPort (b, c);
                d.p = { opt (o, "is", it->second.is), opt (o, "bf", it->second.bf), opt (o, "br", it->second.br),
                        opt (o, "n", it->second.n) };
                net.devices.push_back (d);
                break;
            }
            case 'J':
            {
                if (! need (5))
                    return fail (tok[0] + ": Drain, Gate, Source und Modell erwartet");
                const auto it = jfetModels().find (lower (tok[4]));
                if (it == jfetModels().end())
                    return fail (tok[0] + ": JFET-Modell " + tok[4] + " unbekannt");
                std::map<std::string, double> o;
                if (! options (tok, 5, o))
                    return fail (tok[0] + ": Zusatzwerte als name=wert");
                const auto dn = node (tok[1]), g = node (tok[2]), s = node (tok[3]);
                Netlist::Device d;
                d.kind = Netlist::Kind::jfet;
                d.port = addPort (g, s);
                addPort (dn, s);
                d.p = { opt (o, "vto", it->second.vto), opt (o, "beta", it->second.beta), opt (o, "lambda", it->second.lambda), 0 };
                net.devices.push_back (d);
                break;
            }
            case 'M':
            {
                if (! need (5))
                    return fail (tok[0] + ": Drain, Gate, Source und Modell erwartet");
                const auto it = mosfetModels().find (lower (tok[4]));
                if (it == mosfetModels().end())
                    return fail (tok[0] + ": MOSFET-Modell " + tok[4] + " unbekannt");
                std::map<std::string, double> o;
                if (! options (tok, 5, o))
                    return fail (tok[0] + ": Zusatzwerte als name=wert");
                const auto dn = node (tok[1]), g = node (tok[2]), s = node (tok[3]);
                Netlist::Device d;
                d.kind = Netlist::Kind::jfet; // gleiche Quadratgesetz-Gleichungen, Schwelle positiv
                // P-Kanal gespiegelt: Ports (S,G) und (S,D)
                d.port = it->second.pchannel ? addPort (s, g) : addPort (g, s);
                it->second.pchannel ? addPort (s, dn) : addPort (dn, s);
                d.p = { opt (o, "vto", it->second.vto), opt (o, "beta", it->second.beta), opt (o, "lambda", it->second.lambda), 0 };
                net.devices.push_back (d);
                break;
            }
            case 'U':
            {
                if (! need (5))
                    return fail (tok[0] + ": Ausgang, Eingang, Versorgung und Modell erwartet");
                const auto model = lower (tok[4]);
                if (model != "cd4049" && model != "cd4069" && model != "cd4049ub" && model != "cd4069ub")
                    return fail (tok[0] + ": Inverter-Modell " + tok[4] + " unbekannt (cd4049, cd4069)");
                const auto out = node (tok[1]), in = node (tok[2]), vdd = node (tok[3]);
                const auto& nm = mosfetModels().at ("cd4049-n");
                const auto& pm = mosfetModels().at ("cd4049-p");
                Netlist::Device n, p;
                n.kind = p.kind = Netlist::Kind::jfet;
                n.port = addPort (in, -1);
                addPort (out, -1);
                n.p = { nm.vto, nm.beta, nm.lambda, 0 };
                p.port = addPort (vdd, in);
                addPort (vdd, out);
                p.p = { pm.vto, pm.beta, pm.lambda, 0 };
                net.devices.push_back (n);
                net.devices.push_back (p);
                break;
            }
            case 'Z':
            {
                if (! need (4))
                    return fail (tok[0] + ": Anode, Kathode und Durchbruchspannung erwartet");
                const auto bv = parseValue (tok[3]);
                if (! bv || *bv <= 0.5 || *bv > 100.0)
                    return fail (tok[0] + ": Durchbruchspannung " + tok[3] + " unbrauchbar");
                std::map<std::string, double> o;
                if (! options (tok, 4, o))
                    return fail (tok[0] + ": Zusatzwerte als name=wert");
                Netlist::Device d;
                d.kind = Netlist::Kind::zener;
                d.port = addPort (node (tok[1]), node (tok[2]));
                d.p = { opt (o, "is", 1e-12), opt (o, "n", 1.5), *bv, 0 };
                net.devices.push_back (d);
                break;
            }
            case 'L':
            {
                if (! need (4))
                    return fail (tok[0] + ": zwei Knoten und ein Wert erwartet");
                const auto l = parseValue (tok[3]);
                if (! l || *l <= 0.0 || *l > 100.0)
                    return fail (tok[0] + ": Wert " + tok[3] + " unbrauchbar");
                // Gyrator: Strom a->b = gm * v(x); C an x laedt mit gm * v(a,b); L = C / gm^2
                const auto a = node (tok[1]), b = node (tok[2]);
                const auto x = node (lower (tok[0]) + ".x");
                net.transconductances.push_back ({ a, b, x, -1, gyratorGm });
                net.transconductances.push_back ({ -1, x, a, b, gyratorGm });
                net.capacitors.push_back ({ x, -1, *l * gyratorGm * gyratorGm });
                net.resistors.push_back ({ x, -1, 1e9 }); // haelt den Knoten bei Gleichstrom definiert
                break;
            }
            case 'X':
            {
                if (! need (5))
                    return fail (tok[0] + ": Ausgang, Plus, Minus und Modell erwartet");
                const auto it = opampModels().find (lower (tok[4]));
                if (it == opampModels().end())
                    return fail (tok[0] + ": OPV-Modell " + tok[4] + " unbekannt");
                double vneg = 0.0, vpos = 9.0;
                if (tok.size() >= 7)
                {
                    const auto a = parseValue (tok[5]), b = parseValue (tok[6]);
                    if (! a || ! b || *b <= *a)
                        return fail (tok[0] + ": Versorgung als <minus> <plus> in Volt");
                    vneg = *a;
                    vpos = *b;
                }
                const auto out = node (tok[1]), plus = node (tok[2]), minus = node (tok[3]);
                if (it->second.ideal)
                {
                    net.nullors.push_back ({ plus, minus, out });
                    break;
                }
                // Makromodell: Steilheit mit Strombegrenzung (Slew-Rate) auf einen Integrator (Verstaerkungs-Bandbreite),
                // Begrenzung an den Versorgungsgrenzen, idealer Ausgangspuffer
                const auto& m = it->second;
                const auto base = lower (tok[0]);
                const auto x = node (base + ".i");
                constexpr double cc = 1e-9, a0 = 2e5;
                const auto gm = 2.0 * std::numbers::pi * m.gbw * cc;
                Netlist::Device g;
                g.kind = Netlist::Kind::vccs;
                g.port = addPort (plus, minus);
                addPort (-1, x); // Strom aus Masse in den Integrator; Begrenzung (Sperrschicht) an den Versorgungsgrenzen
                g.p = { gm, m.slew * cc, vpos - m.headroom - 0.6, vneg + m.headroom + 0.6 };
                net.devices.push_back (g);
                net.resistors.push_back ({ x, -1, a0 / gm });
                net.capacitors.push_back ({ x, -1, -cc }); // negativ = Rueckwaerts-Euler (daempft steife Pole)
                net.nullors.push_back ({ x, out, out });
                break;
            }
            case 'T':
            {
                if (! need (6))
                    return fail (tok[0] + ": Eingang, Ausgang, Referenz, VCO-Anschluss und Versorgung erwartet");
                const auto vcc = parseValue (tok[5]);
                if (! vcc || *vcc < 3.0 || *vcc > 12.0)
                    return fail (tok[0] + ": Versorgung " + tok[5] + " unbrauchbar");
                const auto base = lower (tok[0]);
                Netlist::Delay dl;
                dl.in = node (tok[1]);
                const auto out = node (tok[2]);
                dl.ref = node (tok[3]);
                dl.vco = node (tok[4]);
                dl.x = node (base + ".x");
                const auto s = node (base + ".s");
                if (dl.ref < 0 || out < 0)
                    return fail (tok[0] + ": Referenz und Ausgang duerfen nicht Masse sein");
                net.sources.push_back ({ s, -1, *vcc * 0.5, false, false }); // Referenz: halbe Versorgung
                net.resistors.push_back ({ s, dl.ref, 15e3 });
                net.nullors.push_back ({ dl.ref, dl.x, dl.x });                // VCO-Anschluss auf Referenz halten
                net.resistors.push_back ({ dl.x, dl.vco, dl.r0 });             // ueber den Innenwiderstand
                dl.source = static_cast<int> (net.sources.size());
                net.sources.push_back ({ out, dl.ref, 0.0, false, true });      // verzoegertes Signal gegen ref
                net.delays.push_back (dl);
                break;
            }
            case 'H':
            {
                if (! need (5))
                    return fail (tok[0] + ": Eingang, Ausgang, Referenz und Regler (p1..p12) erwartet");
                const auto pt = lower (tok[4]);
                const auto param = pt.size() >= 2 && pt[0] == 'p' ? std::atoi (pt.c_str() + 1) : 0;
                if (param < 1 || param > maxControls)
                    return fail (tok[0] + ": Regler " + tok[4] + " unbekannt (p1..p12)");
                Netlist::Reverb rv;
                rv.in = node (tok[1]);
                const auto out = node (tok[2]);
                rv.ref = node (tok[3]);
                if (out < 0)
                    return fail (tok[0] + ": Ausgang darf nicht Masse sein");
                rv.param = param - 1;
                rv.source = static_cast<int> (net.sources.size());
                net.sources.push_back ({ out, rv.ref, 0.0, false, true });
                net.reverbs.push_back (rv);
                break;
            }
            case 'W':
            {
                if (! need (5))
                    return fail (tok[0] + ": LED-Anode, LED-Kathode und die beiden Anschluesse des Fotowiderstands erwartet");
                const auto pair = tok.size() >= 6 && lower (tok[5]) == "pair";
                if (tok.size() >= 6 && ! pair)
                    return fail (tok[0] + ": unbekannte Angabe " + tok[5] + " (nur pair)");
                Netlist::Device d;
                d.kind = Netlist::Kind::ldr;
                d.port = addPort (node (tok[1]), node (tok[2]));
                addPort (node (tok[3]), node (tok[4]));
                d.p = { 5.0e-17, 2.0, pair ? 1.0 : 0.0, 0 }; // rote LED
                net.devices.push_back (d);
                break;
            }
            case 'O':
            {
                if (! need (6))
                    return fail (tok[0] + ": Ausgang, Plus, Minus, Steuereingang und Versorgung (plus, V- = Masse) erwartet");
                const auto hi = parseValue (tok[5]);
                if (! hi || *hi <= 2.0)
                    return fail (tok[0] + ": Versorgung " + tok[5] + " unbrauchbar");
                Netlist::Device d;
                d.kind = Netlist::Kind::ota;
                d.port = addPort (node (tok[4]), -1);       // Steuereingang: zwei Sperrschichten gegen V- (Masse)
                addPort (node (tok[2]), node (tok[3]));     // Differenzeingang (stromlos)
                addPort (-1, node (tok[1]));                // Ausgangsstrom aus Masse in out
                d.p = { 1e-15, *hi - 0.8, 0.8, 0 };         // Ausgang reicht bis 0,8 V an die Versorgungsgrenzen
                net.devices.push_back (d);
                break;
            }
            case 'P':
            {
                if (! need (7))
                    return fail (tok[0] + ": drei Knoten, Wert, Kennlinie und Regler (p1..p12) erwartet");
                const auto v = parseValue (tok[4]);
                if (! v || *v <= 0.0)
                    return fail (tok[0] + ": Wert " + tok[4] + " unbrauchbar");
                const auto t = lower (tok[5]);
                Netlist::Pot pot;
                pot.r = *v;
                if (t == "lin" || t == "b" || t == "w")
                    pot.taper = Taper::lin;
                else if (t == "log" || t == "a")
                    pot.taper = Taper::log;
                else if (t == "rlog" || t == "c")
                    pot.taper = Taper::rlog;
                else
                    return fail (tok[0] + ": Kennlinie lin, log oder rlog");
                const auto pr = lower (tok[6]);
                const auto number = pr.size() >= 2 && pr.size() <= 3 && pr[0] == 'p'
                                        && std::all_of (pr.begin() + 1, pr.end(), [] (char c) { return c >= '0' && c <= '9'; })
                                        ? std::stoi (pr.substr (1)) : 0;
                if (number < 1 || number > maxControls)
                    return fail (tok[0] + ": Regler p1 bis p" + std::to_string (maxControls));
                pot.param = number - 1;
                net.pots.push_back (pot);
                const auto idx = static_cast<int> (net.pots.size()) - 1;
                const auto a = node (tok[1]), w = node (tok[2]), b = node (tok[3]);
                net.resistors.push_back ({ a, w, pot.r, idx, false });
                net.resistors.push_back ({ w, b, pot.r, idx, true });
                break;
            }
            default:
                return fail ("unbekanntes Bauteil " + tok[0]);
        }
    }

    if (inputNode.empty())
        return fail ("input fehlt");
    if (net.output < 0)
        return fail ("output fehlt (oder ist Masse)");
    net.sources.insert (net.sources.begin(), { node (inputNode), -1, 0.0, true });
    for (auto& dl : net.delays) // Eingangsquelle steht vorn: gemerkte Quellen-Indizes ruecken nach
        ++dl.source;
    for (auto& rv : net.reverbs)
        ++rv.source;
    if (net.sources.front().a < 0)
        return fail ("input ist Masse");
    if (net.nodes.size() > 120 || net.capacitors.size() > 80 || net.ports.size() > 48)
        return fail ("Schaltung zu gross");
    return net;
}

// ---------- Loeser

bool Solver::build (const Netlist& netlist, double sampleRate)
{
    net = netlist;
    fs = sampleRate;
    nn = static_cast<int> (net.nodes.size());
    np = static_cast<int> (net.sources.size());
    nm = static_cast<int> (net.nullors.size());
    size = nn + np + nm;
    nx = static_cast<int> (net.capacitors.size());
    ni = static_cast<int> (net.ports.size());
    inputSource = -1;
    for (int k = 0; k < np; ++k)
        if (net.sources[static_cast<size_t> (k)].input)
            inputSource = k;
    dynIndex.assign (static_cast<size_t> (np), -1);
    nd = 0;
    for (int k = 0; k < np; ++k)
        if (net.sources[static_cast<size_t> (k)].dynamic)
            dynIndex[static_cast<size_t> (k)] = nd++;
    probeNodes.clear();
    for (const auto& dl : net.delays) // je Verzoegerung: Eingang, Referenz, interner Knoten, VCO-Anschluss
        probeNodes.insert (probeNodes.end(), { dl.in, dl.ref, dl.x, dl.vco });
    for (const auto& rv : net.reverbs) // je Hall: Eingang, Referenz
        probeNodes.insert (probeNodes.end(), { rv.in, rv.ref });
    nq = static_cast<int> (probeNodes.size());

    const auto sq = static_cast<size_t> (size * size);
    S.assign (sq, 0.0);
    Sinv.assign (sq, 0.0);
    work.assign (sq, 0.0);
    pivots.assign (static_cast<size_t> (size), 0);
    const auto ux = static_cast<size_t> (std::max (nx, 1)), ui = static_cast<size_t> (std::max (ni, 1));
    A.assign (ux * ux, 0.0);
    Bin.assign (ux, 0.0);
    Bc.assign (ux, 0.0);
    C.assign (ux * ui, 0.0);
    D.assign (ui * ux, 0.0);
    Ein.assign (ui, 0.0);
    Ec.assign (ui, 0.0);
    F.assign (ui * ui, 0.0);
    Do.assign (ux, 0.0);
    Fo.assign (ui, 0.0);
    const auto ud_ = static_cast<size_t> (std::max (nd, 1)), uq = static_cast<size_t> (std::max (nq, 1));
    Bd.assign (ux * ud_, 0.0);
    Ed.assign (ui * ud_, 0.0);
    Eod.assign (ud_, 0.0);
    Dp.assign (uq * ux, 0.0);
    Epin.assign (uq, 0.0);
    Epc.assign (uq, 0.0);
    Epd.assign (uq * ud_, 0.0);
    Fp.assign (uq * ui, 0.0);
    ud.assign (ud_, 0.0);
    probe.assign (uq, 0.0);
    lines.assign (net.delays.size(), {});
    for (auto& line : lines)
        line.buffer.assign (static_cast<size_t> (std::ceil (1.05 * fs)) + 4, 0.0); // hoechstens 1 s Verzoegerung
    halls.assign (net.reverbs.size(), {});
    {
        // Freeverb-Laengen (bei 44,1 kHz) auf die Abtastrate umgerechnet
        constexpr std::array<int, 8> combTuning { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        constexpr std::array<int, 4> allpassTuning { 556, 441, 341, 225 };
        const auto scale = fs / 44100.0;
        for (auto& hall : halls)
        {
            for (size_t k = 0; k < hall.combs.size(); ++k)
                hall.combs[k].buf.assign (static_cast<size_t> (combTuning[k] * scale) + 1, 0.0);
            for (size_t k = 0; k < hall.allpasses.size(); ++k)
                hall.allpasses[k].buf.assign (static_cast<size_t> (allpassTuning[k] * scale) + 1, 0.0);
        }
    }
    h.assign (ux, 0.0);
    hNext.assign (ux, 0.0);
    v.assign (ui, 0.0);
    i.assign (ui, 0.0);
    p.assign (ui, 0.0);
    r.assign (ui, 0.0);
    dv.assign (ui, 0.0);
    pLast.assign (ui, 0.0);
    pTarget.assign (ui, 0.0);
    J.assign (ui * ui, 0.0);
    Ji.assign (ui * ui, 0.0);
    gx.assign (ux, 0.0);
    for (int k = 0; k < nx; ++k)
    {
        const auto c = net.capacitors[static_cast<size_t> (k)].c;
        gx[static_cast<size_t> (k)] = c > 0 ? 2.0 * c * fs : -c * fs; // Trapez bzw. Rueckwaerts-Euler
    }

    // Schrittbegrenzung je Port
    vcrit.assign (ui, 0.0);
    vt.assign (ui, 0.0);
    vstep.assign (ui, 1.0);
    clampHi.assign (ui, 0.0);
    clampLo.assign (ui, 0.0);
    clamped.assign (ui, 0);
    blockStart.assign (ui, 0);
    blockLen.assign (ui, 1);
    light.assign (net.devices.size(), 0.0);
    ldrG.assign (net.devices.size(), 0.0);
    lightUp = 1.0 - std::exp (-1.0 / (0.005 * fs));   // Fotowiderstand: heller in etwa 5 ms
    lightDown = 1.0 - std::exp (-1.0 / (0.050 * fs)); // dunkler deutlich langsamer (Vactrol: etwa 35 ms bis 100 kOhm)
    for (const auto& d : net.devices)
    {
        const auto set = [&] (int port, double is, double n)
        {
            const auto nvt = n * thermalVoltage;
            vt[static_cast<size_t> (port)] = nvt;
            vcrit[static_cast<size_t> (port)] = nvt * std::log (nvt / (std::sqrt (2.0) * is));
        };
        const auto ports = d.kind == Netlist::Kind::diode || d.kind == Netlist::Kind::zener ? 1
                         : d.kind == Netlist::Kind::ota ? 3 : 2; // Ji: Bloecke je Bauteil
        for (int k = 0; k < ports; ++k)
        {
            blockStart[static_cast<size_t> (d.port + k)] = d.port;
            blockLen[static_cast<size_t> (d.port + k)] = ports;
        }
        if (d.kind == Netlist::Kind::vccs) // Newton an tanh: Schritt hoechstens zweimal der lineare Bereich
        {
            vstep[static_cast<size_t> (d.port)] = 2.0 * d.p[1] / d.p[0];
            const auto k = static_cast<size_t> (d.port + 1);
            vstep[k] = 2.0;
            clampHi[k] = d.p[2];
            clampLo[k] = d.p[3];
            clamped[k] = 1;
        }
        if (d.kind == Netlist::Kind::zener)
            vstep[static_cast<size_t> (d.port)] = 0.1;
        if (d.kind == Netlist::Kind::ldr)
        {
            if (d.p[2] == 0.0)
                set (d.port, d.p[0], d.p[1]);
            else
                vstep[static_cast<size_t> (d.port)] = 0.1; // zwei LEDs gegensinnig: kleine Schritte
            vstep[static_cast<size_t> (d.port + 1)] = 100.0;
        }
        if (d.kind == Netlist::Kind::ota)
        {
            set (d.port, d.p[0], 2.0);                                    // Steuereingang: zwei Sperrschichten
            vstep[static_cast<size_t> (d.port + 1)] = 4.0 * thermalVoltage; // tanh: hoechstens zweimal der lineare Bereich
            const auto k = static_cast<size_t> (d.port + 2);
            vstep[k] = 2.0;
            clampHi[k] = d.p[1];
            clampLo[k] = d.p[2];
            clamped[k] = 1;
        }
        if (d.kind == Netlist::Kind::diode && d.p[3] == 0.0)
            set (d.port, d.p[0], d.p[1]);
        else if (d.kind == Netlist::Kind::diode && d.p[2] < 0.0)
        {
            // auch in Gegenrichtung leitend: keine einseitige Sperrschicht-Begrenzung, sondern kleine Schritte
            vt[static_cast<size_t> (d.port)] = 0.0;
            vstep[static_cast<size_t> (d.port)] = 0.1;
        }
        else if (d.kind == Netlist::Kind::bjt)
        {
            set (d.port, d.p[0], d.p[3]);
            set (d.port + 1, d.p[0], d.p[3]);
        }
    }

    built = true;
    rebuild();
    if (! built)
        return false;
    findBlocks();
    reset();
    return true;
}

void Solver::findBlocks()
{
    // Abhaengigkeit: Spannung an Port r haengt vom Strom an Port c ab, wenn F[r][c] != 0. Ports eines Bauteils
    // gehoeren zusammen. Starke Zusammenhangskomponenten (Tarjan), dann in Abhaengigkeitsreihenfolge loesen.
    // Die Struktur haengt nicht von den Potistellungen ab (nur von den Verbindungen), wird also einmal bestimmt.
    double scale = 0.0;
    for (int k = 0; k < ni * ni; ++k)
        scale = std::max (scale, std::abs (F[static_cast<size_t> (k)]));
    const auto threshold = scale * 1e-12;
    std::vector<std::vector<int>> deps (static_cast<size_t> (ni)); // deps[r] = Ports, von denen r abhaengt
    for (int r = 0; r < ni; ++r)
        for (int c = 0; c < ni; ++c)
            if (r != c && std::abs (F[static_cast<size_t> (r * ni + c)]) > threshold)
                deps[static_cast<size_t> (r)].push_back (c);
    for (const auto& d : net.devices)
        if (d.kind == Netlist::Kind::ota)
        {
            for (int a = 0; a < 3; ++a)
                for (int b = 0; b < 3; ++b)
                    if (a != b)
                        deps[static_cast<size_t> (d.port + a)].push_back (d.port + b);
        }
        else if (d.kind != Netlist::Kind::diode && d.kind != Netlist::Kind::zener)
        {
            deps[static_cast<size_t> (d.port)].push_back (d.port + 1);
            deps[static_cast<size_t> (d.port + 1)].push_back (d.port);
        }

    // Tarjan: Komponenten erscheinen in umgekehrter topologischer Reihenfolge des Graphen r -> deps[r],
    // also Abhaengigkeiten zuerst - genau die Loesungsreihenfolge
    std::vector<int> index (static_cast<size_t> (ni), -1), low (static_cast<size_t> (ni), 0), stack;
    std::vector<char> onStack (static_cast<size_t> (ni), 0);
    std::vector<int> component (static_cast<size_t> (ni), -1);
    int counter = 0;
    blocks.clear();
    std::function<void (int)> visit = [&] (int u)
    {
        index[static_cast<size_t> (u)] = low[static_cast<size_t> (u)] = counter++;
        stack.push_back (u);
        onStack[static_cast<size_t> (u)] = 1;
        for (const auto w : deps[static_cast<size_t> (u)])
        {
            if (index[static_cast<size_t> (w)] < 0)
            {
                visit (w);
                low[static_cast<size_t> (u)] = std::min (low[static_cast<size_t> (u)], low[static_cast<size_t> (w)]);
            }
            else if (onStack[static_cast<size_t> (w)] != 0)
                low[static_cast<size_t> (u)] = std::min (low[static_cast<size_t> (u)], index[static_cast<size_t> (w)]);
        }
        if (low[static_cast<size_t> (u)] == index[static_cast<size_t> (u)])
        {
            Block b;
            for (;;)
            {
                const auto w = stack.back();
                stack.pop_back();
                onStack[static_cast<size_t> (w)] = 0;
                component[static_cast<size_t> (w)] = static_cast<int> (blocks.size());
                b.ports.push_back (w);
                if (w == u)
                    break;
            }
            std::sort (b.ports.begin(), b.ports.end());
            blocks.push_back (std::move (b));
        }
    };
    for (int k = 0; k < ni; ++k)
        if (index[static_cast<size_t> (k)] < 0)
            visit (k);
    for (size_t dev = 0; dev < net.devices.size(); ++dev)
        blocks[static_cast<size_t> (component[static_cast<size_t> (net.devices[dev].port)])].devices.push_back (static_cast<int> (dev));
}

void Solver::setControls (const Controls& positions) noexcept
{
    if (positions == controls)
        return;
    controls = positions;
    if (built)
        rebuild();
}

void Solver::rebuild() noexcept
{
    std::fill (S.begin(), S.end(), 0.0);
    const auto at = [this] (int r, int c) -> double& { return S[static_cast<size_t> (r * size + c)]; };
    const auto stampG = [&] (int a, int b, double g)
    {
        if (a == b)
            return;
        if (a >= 0) at (a, a) += g;
        if (b >= 0) at (b, b) += g;
        if (a >= 0 && b >= 0)
        {
            at (a, b) -= g;
            at (b, a) -= g;
        }
    };

    for (int k = 0; k < nn; ++k)
        at (k, k) += gmin;
    for (const auto& res : net.resistors)
    {
        auto rv = res.r;
        if (res.pot >= 0)
        {
            const auto& pot = net.pots[static_cast<size_t> (res.pot)];
            const auto f = taperFraction (pot.taper, controls[static_cast<size_t> (pot.param)]);
            rv = std::max (pot.r * (res.upper ? 1.0 - f : f), 1.0); // Schleifer am Anschlag: 1 Ohm
        }
        stampG (res.a, res.b, 1.0 / rv);
    }
    for (int k = 0; k < nx; ++k)
    {
        const auto& c = net.capacitors[static_cast<size_t> (k)];
        stampG (c.a, c.b, gx[static_cast<size_t> (k)]);
    }
    for (int k = 0; k < np; ++k)
    {
        const auto& s = net.sources[static_cast<size_t> (k)];
        const auto col = nn + k;
        if (s.a >= 0) { at (s.a, col) += 1.0; at (col, s.a) += 1.0; }
        if (s.b >= 0) { at (s.b, col) -= 1.0; at (col, s.b) -= 1.0; }
    }
    for (const auto& t : net.transconductances)
    {
        // Strom gm * (v(cp) - v(cn)) verlaesst np und tritt in nn ein
        if (t.np >= 0 && t.cp >= 0) at (t.np, t.cp) += t.gm;
        if (t.np >= 0 && t.cn >= 0) at (t.np, t.cn) -= t.gm;
        if (t.nn >= 0 && t.cp >= 0) at (t.nn, t.cp) -= t.gm;
        if (t.nn >= 0 && t.cn >= 0) at (t.nn, t.cn) += t.gm;
    }
    for (int k = 0; k < nm; ++k)
    {
        const auto& m = net.nullors[static_cast<size_t> (k)];
        const auto col = nn + np + k;
        if (m.out >= 0) at (m.out, col) += 1.0;
        if (m.plus >= 0) at (col, m.plus) += 1.0;
        if (m.minus >= 0) at (col, m.minus) -= 1.0;
    }

    if (! invert (S.data(), Sinv.data(), work.data(), size))
    {
        built = false;
        return;
    }

    const auto si = [this] (int r, int c) { return r < 0 || c < 0 ? 0.0 : Sinv[static_cast<size_t> (r * size + c)]; };
    // (Na Sinv Nb^T) fuer Anschlusspaare (a1,b1) x (a2,b2)
    const auto pair = [&] (int a1, int b1, int a2, int b2) { return si (a1, a2) - si (a1, b2) - si (b1, a2) + si (b1, b2); };
    const auto toSource = [&] (int a1, int b1, int k) { return si (a1, nn + k) - si (b1, nn + k); };

    std::fill (Bc.begin(), Bc.end(), 0.0);
    std::fill (Ec.begin(), Ec.end(), 0.0);
    std::fill (Bd.begin(), Bd.end(), 0.0);
    std::fill (Ed.begin(), Ed.end(), 0.0);
    std::fill (Eod.begin(), Eod.end(), 0.0);
    std::fill (Epc.begin(), Epc.end(), 0.0);
    std::fill (Epin.begin(), Epin.end(), 0.0);
    std::fill (Epd.begin(), Epd.end(), 0.0);
    const auto dyn = [this] (int k) { return dynIndex[static_cast<size_t> (k)]; };
    Eoc = 0.0;
    Eoin = 0.0;

    for (int r = 0; r < nx; ++r)
    {
        const auto& cr = net.capacitors[static_cast<size_t> (r)];
        const auto trapezoid = cr.c > 0;
        const auto g2 = trapezoid ? 2.0 * gx[static_cast<size_t> (r)] : gx[static_cast<size_t> (r)];
        for (int c = 0; c < nx; ++c)
        {
            const auto& cc = net.capacitors[static_cast<size_t> (c)];
            A[static_cast<size_t> (r * nx + c)] = g2 * pair (cr.a, cr.b, cc.a, cc.b) - (r == c && trapezoid ? 1.0 : 0.0);
        }
        for (int k = 0; k < np; ++k)
        {
            const auto val = g2 * toSource (cr.a, cr.b, k);
            if (k == inputSource)
                Bin[static_cast<size_t> (r)] = val;
            else if (dyn (k) >= 0)
                Bd[static_cast<size_t> (r * nd + dyn (k))] = val;
            else
                Bc[static_cast<size_t> (r)] += val * net.sources[static_cast<size_t> (k)].v;
        }
        for (int c = 0; c < ni; ++c)
        {
            const auto& pc = net.ports[static_cast<size_t> (c)];
            C[static_cast<size_t> (r * ni + c)] = -g2 * pair (cr.a, cr.b, pc.a, pc.b);
        }
    }
    for (int r = 0; r < ni; ++r)
    {
        const auto& pr = net.ports[static_cast<size_t> (r)];
        for (int c = 0; c < nx; ++c)
        {
            const auto& cc = net.capacitors[static_cast<size_t> (c)];
            D[static_cast<size_t> (r * nx + c)] = pair (pr.a, pr.b, cc.a, cc.b);
        }
        for (int k = 0; k < np; ++k)
        {
            const auto val = toSource (pr.a, pr.b, k);
            if (k == inputSource)
                Ein[static_cast<size_t> (r)] = val;
            else if (dyn (k) >= 0)
                Ed[static_cast<size_t> (r * nd + dyn (k))] = val;
            else
                Ec[static_cast<size_t> (r)] += val * net.sources[static_cast<size_t> (k)].v;
        }
        for (int c = 0; c < ni; ++c)
        {
            const auto& pc = net.ports[static_cast<size_t> (c)];
            F[static_cast<size_t> (r * ni + c)] = -pair (pr.a, pr.b, pc.a, pc.b);
        }
    }
    const auto o = net.output;
    for (int c = 0; c < nx; ++c)
    {
        const auto& cc = net.capacitors[static_cast<size_t> (c)];
        Do[static_cast<size_t> (c)] = pair (o, -1, cc.a, cc.b);
    }
    for (int k = 0; k < np; ++k)
    {
        const auto val = toSource (o, -1, k);
        if (k == inputSource)
            Eoin = val;
        else if (dyn (k) >= 0)
            Eod[static_cast<size_t> (dyn (k))] = val;
        else
            Eoc += val * net.sources[static_cast<size_t> (k)].v;
    }
    for (int c = 0; c < ni; ++c)
    {
        const auto& pc = net.ports[static_cast<size_t> (c)];
        Fo[static_cast<size_t> (c)] = -pair (o, -1, pc.a, pc.b);
    }
    // Messpunkte: wie der Ausgang, je Knoten eine Zeile
    for (int q = 0; q < nq; ++q)
    {
        const auto n = probeNodes[static_cast<size_t> (q)];
        for (int c = 0; c < nx; ++c)
        {
            const auto& cc = net.capacitors[static_cast<size_t> (c)];
            Dp[static_cast<size_t> (q * nx + c)] = pair (n, -1, cc.a, cc.b);
        }
        for (int k = 0; k < np; ++k)
        {
            const auto val = toSource (n, -1, k);
            if (k == inputSource)
                Epin[static_cast<size_t> (q)] = val;
            else if (dyn (k) >= 0)
                Epd[static_cast<size_t> (q * nd + dyn (k))] = val;
            else
                Epc[static_cast<size_t> (q)] += val * net.sources[static_cast<size_t> (k)].v;
        }
        for (int c = 0; c < ni; ++c)
        {
            const auto& pc = net.ports[static_cast<size_t> (c)];
            Fp[static_cast<size_t> (q * ni + c)] = -pair (n, -1, pc.a, pc.b);
        }
    }
}

void Solver::evaluate (const Netlist::Device& d, const double* vv, double* ii, double* jac) const noexcept
{
    const auto j = [&] (int r, int c) -> double& { return jac[r * ni + c]; };
    {
        const auto k = d.port;
        switch (d.kind)
        {
            case Netlist::Kind::diode:
            {
                const auto nvt = d.p[1] * thermalVoltage, dir = d.p[2];
                const auto e = safeExp (dir * vv[k] / nvt);
                const auto id = dir * d.p[0] * (e - 1.0), g = d.p[0] * e / nvt;
                if (d.p[3] == 0.0) // erste Diode am Port
                {
                    ii[k] = id + gmin * vv[k];
                    j (k, k) = g + gmin;
                }
                else
                {
                    ii[k] += id;
                    j (k, k) += g;
                }
                break;
            }
            case Netlist::Kind::bjt:
            {
                // Ebers-Moll (Transportmodell); Ports: Basis-Emitter, Basis-Kollektor (PNP gespiegelt)
                const auto is = d.p[0], bf = d.p[1], br = d.p[2], nvt = d.p[3] * thermalVoltage;
                const auto e1 = safeExp (vv[k] / nvt), e2 = safeExp (vv[k + 1] / nvt);
                const auto ef = e1 - 1.0, er = e2 - 1.0;
                const auto gf = e1 / nvt, gr = e2 / nvt;
                ii[k] = is * (1.0 + 1.0 / bf) * ef - is * er + gmin * vv[k];
                ii[k + 1] = -is * ef + is * (1.0 + 1.0 / br) * er + gmin * vv[k + 1];
                j (k, k) = is * (1.0 + 1.0 / bf) * gf + gmin;
                j (k, k + 1) = -is * gr;
                j (k + 1, k) = -is * gf;
                j (k + 1, k + 1) = is * (1.0 + 1.0 / br) * gr + gmin;
                break;
            }
            case Netlist::Kind::jfet:
            {
                // Shichman-Hodges (N-Kanal), weich abgerundet an der Abschnuergrenze; Gate stromlos
                const auto vto = d.p[0], beta = d.p[1], lambda = d.p[2];
                auto vgs = vv[k], vds = vv[k + 1];
                const auto reversed = vds < 0.0;
                if (reversed) // Drain und Source tauschen
                {
                    vgs = vgs - vds;
                    vds = -vds;
                }
                constexpr double s = 0.02;
                const auto x = (vgs - vto) / s;
                const auto vgst = x > 30.0 ? vgs - vto : s * std::log1p (std::exp (x));
                const auto dvgst = x > 30.0 ? 1.0 : 1.0 / (1.0 + std::exp (-x));
                double id, gm, gds;
                if (vds < vgst)
                {
                    id = beta * vds * (2.0 * vgst - vds) * (1.0 + lambda * vds);
                    gm = beta * vds * 2.0 * dvgst * (1.0 + lambda * vds);
                    gds = beta * (2.0 * vgst - 2.0 * vds) * (1.0 + lambda * vds) + beta * vds * (2.0 * vgst - vds) * lambda;
                }
                else
                {
                    id = beta * vgst * vgst * (1.0 + lambda * vds);
                    gm = 2.0 * beta * vgst * dvgst * (1.0 + lambda * vds);
                    gds = beta * vgst * vgst * lambda;
                }
                ii[k] = gmin * vv[k];
                j (k, k) = gmin;
                j (k, k + 1) = 0.0;
                if (! reversed)
                {
                    ii[k + 1] = id + gmin * vv[k + 1];
                    j (k + 1, k) = gm;
                    j (k + 1, k + 1) = gds + gmin;
                }
                else
                {
                    // id' = -id(vgs - vds, -vds): d/dvgs = -gm, d/dvds = gm + gds
                    ii[k + 1] = -id + gmin * vv[k + 1];
                    j (k + 1, k) = -gm;
                    j (k + 1, k + 1) = gm + gds + gmin;
                }
                break;
            }
            case Netlist::Kind::zener:
            {
                // Durchlass wie eine Diode, Sperrrichtung ab der Durchbruchspannung steil leitend
                // Durchbruch: 1 mA genau bei der Nennspannung, steiler Knick (wie die Datenblattangabe Uz bei Iz)
                constexpr double ibv = 1e-3, nvtb = thermalVoltage;
                const auto is = d.p[0], nvt = d.p[1] * thermalVoltage, bv = d.p[2];
                const auto e1 = safeExp (vv[k] / nvt), e2 = safeExp ((-vv[k] - bv) / nvtb);
                ii[k] = is * (e1 - 1.0) - ibv * e2 + gmin * vv[k];
                j (k, k) = is * e1 / nvt + ibv * e2 / nvtb + gmin;
                break;
            }
            case Netlist::Kind::vccs:
            {
                // Eingangsstufe (tanh, Slew-Rate) und Begrenzung des Integrators: Port k+1 liegt zwischen Masse und
                // dem Integrator, seine Spannung ist -vx. Oberhalb vhi bzw. unterhalb vlo leitet eine Sperrschicht ab.
                const auto gm = d.p[0], imax = d.p[1], vhi = d.p[2], vlo = d.p[3];
                const auto t = std::tanh (gm * vv[k] / imax);
                const auto vx = -vv[k + 1];
                const auto e1 = safeExp ((vx - vhi) / opampClampNvt), e2 = safeExp ((vlo - vx) / opampClampNvt);
                ii[k] = gmin * vv[k];
                j (k, k) = gmin;
                j (k, k + 1) = 0.0;
                ii[k + 1] = imax * t - opampClampIs * (e1 - 1.0) + opampClampIs * (e2 - 1.0) + gmin * vv[k + 1];
                j (k + 1, k) = gm * (1.0 - t * t);
                j (k + 1, k + 1) = opampClampIs * (e1 + e2) / opampClampNvt + gmin;
                break;
            }
            case Netlist::Kind::ldr:
            {
                // LED (bzw. zwei gegensinnig) und Fotowiderstand; dessen Leitwert folgt dem Licht erst nach dem
                // Sample (updateLight), ist innerhalb eines Samples also ein fester Widerstand
                const auto nvt = d.p[1] * thermalVoltage;
                const auto e = safeExp (vv[k] / nvt);
                ii[k] = d.p[0] * (e - 1.0) + gmin * vv[k];
                j (k, k) = d.p[0] * e / nvt + gmin;
                if (d.p[2] != 0.0)
                {
                    const auto e2 = safeExp (-vv[k] / nvt);
                    ii[k] -= d.p[0] * (e2 - 1.0);
                    j (k, k) += d.p[0] * e2 / nvt;
                }
                const auto g = ldrG[static_cast<size_t> (&d - net.devices.data())];
                ii[k + 1] = g * vv[k + 1];
                j (k + 1, k + 1) = g;
                j (k, k + 1) = j (k + 1, k) = 0.0;
                break;
            }
            case Netlist::Kind::ota:
            {
                // Port k: Steuereingang (zwei Sperrschichten), Port k+1: Differenzeingang (stromlos),
                // Port k+2: Masse -> Ausgang, Spannung -vout; Ausgang an den Versorgungsgrenzen begrenzt
                const auto is = d.p[0], vhi = d.p[1], vlo = d.p[2];
                constexpr double nvt = 2.0 * thermalVoltage;
                const auto e = safeExp (vv[k] / nvt);
                const auto iabc = std::max (is * (e - 1.0), 0.0);
                const auto diabc = iabc > 0.0 ? is * e / nvt : 0.0;
                const auto t = std::tanh (vv[k + 1] / nvt);
                const auto vout = -vv[k + 2];
                const auto e1 = safeExp ((vout - vhi) / opampClampNvt), e2 = safeExp ((vlo - vout) / opampClampNvt);
                ii[k] = is * (e - 1.0) + gmin * vv[k];
                j (k, k) = is * e / nvt + gmin;
                j (k, k + 1) = j (k, k + 2) = 0.0;
                ii[k + 1] = gmin * vv[k + 1];
                j (k + 1, k + 1) = gmin;
                j (k + 1, k) = j (k + 1, k + 2) = 0.0;
                ii[k + 2] = iabc * t - opampClampIs * (e1 - 1.0) + opampClampIs * (e2 - 1.0) + gmin * vv[k + 2];
                j (k + 2, k) = diabc * t;
                j (k + 2, k + 1) = iabc * (1.0 - t * t) / nvt;
                j (k + 2, k + 2) = opampClampIs * (e1 + e2) / opampClampNvt + gmin;
                break;
            }
        }
    }
}

bool Solver::solveBlock (const Block& blk, int maxIterations) noexcept
{
    const auto m = static_cast<int> (blk.ports.size());
    const auto* bp = blk.ports.data();
    for (int it = 0; it < maxIterations; ++it)
    {
        iterations = std::max (iterations, it + 1);
        for (const auto dev : blk.devices)
            evaluate (net.devices[static_cast<size_t> (dev)], v.data(), i.data(), Ji.data());
        for (int a = 0; a < m; ++a)
        {
            const auto row = bp[a];
            auto s = p[static_cast<size_t> (row)] - v[static_cast<size_t> (row)];
            const auto* frow = &F[static_cast<size_t> (row * ni)];
            for (int c = 0; c < ni; ++c)
                s += frow[c] * i[static_cast<size_t> (c)];
            dv[static_cast<size_t> (a)] = -s; // Residuum, wird zum Schritt
            // J = F Ji - I (Ji ist blockdiagonal: je Bauteil 1x1 bzw. 2x2)
            for (int b = 0; b < m; ++b)
            {
                const auto c = bp[b];
                double acc = 0.0;
                const auto b0 = blockStart[static_cast<size_t> (c)], b1 = b0 + blockLen[static_cast<size_t> (c)];
                for (int k = b0; k < b1; ++k)
                    acc += frow[k] * Ji[static_cast<size_t> (k * ni + c)];
                J[static_cast<size_t> (a * m + b)] = acc - (a == b ? 1.0 : 0.0);
            }
        }
        if (! solveInPlace (J.data(), dv.data(), m))
            break;
        double change = 0.0;
        for (int a = 0; a < m; ++a)
        {
            const auto k = bp[a];
            const auto old = v[static_cast<size_t> (k)];
            auto nv = old + dv[static_cast<size_t> (a)];
            if (vt[static_cast<size_t> (k)] > 0.0)
                nv = limitJunction (nv, old, vt[static_cast<size_t> (k)], vcrit[static_cast<size_t> (k)]);
            else
                nv = old + std::clamp (nv - old, -vstep[static_cast<size_t> (k)], vstep[static_cast<size_t> (k)]);
            if (clamped[static_cast<size_t> (k)] != 0)
                nv = limitClamp (k, nv, old);
            if (! std::isfinite (nv))
                nv = 0.0;
            change = std::max (change, std::abs (nv - old));
            dv[static_cast<size_t> (a)] = nv - old;
            v[static_cast<size_t> (k)] = nv;
        }
        if (change < 1e-7)
        {
            // letzter Schritt war klein: Stroeme linear nachfuehren statt neu auszuwerten
            for (int a = 0; a < m; ++a)
            {
                const auto row = bp[a];
                auto s = 0.0;
                for (int b = 0; b < m; ++b)
                    s += Ji[static_cast<size_t> (row * ni + bp[b])] * dv[static_cast<size_t> (b)];
                i[static_cast<size_t> (row)] += s;
            }
            return true;
        }
    }
    for (const auto dev : blk.devices)
        evaluate (net.devices[static_cast<size_t> (dev)], v.data(), i.data(), Ji.data());
    return false;
}

double Solver::tick (double u) noexcept
{
    if (! built)
        return 0.0;

    // p = D h + Ein u + Ec (+ Ed ud: veraenderliche Quellen, Wert vom vorigen Sample festgelegt)
    for (int r = 0; r < ni; ++r)
    {
        auto s = Ein[static_cast<size_t> (r)] * u + Ec[static_cast<size_t> (r)];
        const auto* row = &D[static_cast<size_t> (r * nx)];
        for (int c = 0; c < nx; ++c)
            s += row[c] * h[static_cast<size_t> (c)];
        for (int d = 0; d < nd; ++d)
            s += Ed[static_cast<size_t> (r * nd + d)] * ud[static_cast<size_t> (d)];
        p[static_cast<size_t> (r)] = s;
    }

    // Newton: v = p + F i(v)
    iterations = 0;
    if (ni > 0)
    {
        // Startwert: aus den letzten beiden Loesungen fortgesetzt (spart meist einen Newton-Schritt)
        for (int k = 0; k < ni; ++k)
        {
            const auto cur = v[static_cast<size_t> (k)];
            const auto guess = 2.0 * cur - r[static_cast<size_t> (k)];
            r[static_cast<size_t> (k)] = cur;
            v[static_cast<size_t> (k)] = vt[static_cast<size_t> (k)] > 0.0 ? std::min (guess, cur + 0.1)
                                       : clamped[static_cast<size_t> (k)] != 0 ? limitClamp (k, guess, cur) : guess;
        }
        // Bloecke nacheinander: spaetere Stufen wirken nicht auf fruehere zurueck (z. B. hinter einem OPV-Ausgang)
        for (const auto& blk : blocks)
        {
            if (solveBlock (blk, maxNewton))
                continue;
            // Keine Konvergenz (sehr steile Kennlinien bei viel Verstaerkung): vom Ergebnis des vorigen Samples aus
            // in kleinen Schritten zum Ziel gehen (Quellen-Stufung), dann ist jeder Teilschritt gutmuetig
            // Scheitert ein Teilschritt, mit feinerer Stufung wiederholen; gelingt auch das nicht (Kippstufen im
            // Umschaltmoment), bleibt der Block beim Stand des vorigen Samples statt eine unsinnige Loesung zu liefern.
            const auto m = blk.ports.size();
            for (size_t a = 0; a < m; ++a)
                pTarget[static_cast<size_t> (blk.ports[a])] = p[static_cast<size_t> (blk.ports[a])];
            bool ok = false;
            for (const int substeps : { 8, 64 })
            {
                for (size_t a = 0; a < m; ++a)
                {
                    const auto k = static_cast<size_t> (blk.ports[a]);
                    v[k] = r[k];
                }
                ok = true;
                for (int step = 1; step <= substeps && ok; ++step)
                {
                    const auto f = static_cast<double> (step) / substeps;
                    for (size_t a = 0; a < m; ++a)
                    {
                        const auto k = static_cast<size_t> (blk.ports[a]);
                        p[k] = pLast[k] + (pTarget[k] - pLast[k]) * f;
                    }
                    ok = solveBlock (blk, maxNewton);
                }
                if (ok)
                    break;
            }
            if (! ok)
            {
                for (size_t a = 0; a < m; ++a)
                {
                    const auto k = static_cast<size_t> (blk.ports[a]);
                    v[k] = r[k];
                    p[k] = pTarget[k];
                }
                for (const auto dev : blk.devices)
                    evaluate (net.devices[static_cast<size_t> (dev)], v.data(), i.data(), Ji.data());
            }
        }
        std::copy (p.begin(), p.end(), pLast.begin());
    }

    // Ausgang und neue Zustaende
    auto y = Eoin * u + Eoc;
    for (int c = 0; c < nx; ++c)
        y += Do[static_cast<size_t> (c)] * h[static_cast<size_t> (c)];
    for (int c = 0; c < ni; ++c)
        y += Fo[static_cast<size_t> (c)] * i[static_cast<size_t> (c)];
    for (int d = 0; d < nd; ++d)
        y += Eod[static_cast<size_t> (d)] * ud[static_cast<size_t> (d)];
    for (int q = 0; q < nq; ++q)
    {
        auto s = Epin[static_cast<size_t> (q)] * u + Epc[static_cast<size_t> (q)];
        for (int c = 0; c < nx; ++c)
            s += Dp[static_cast<size_t> (q * nx + c)] * h[static_cast<size_t> (c)];
        for (int c = 0; c < ni; ++c)
            s += Fp[static_cast<size_t> (q * ni + c)] * i[static_cast<size_t> (c)];
        for (int d = 0; d < nd; ++d)
            s += Epd[static_cast<size_t> (q * nd + d)] * ud[static_cast<size_t> (d)];
        probe[static_cast<size_t> (q)] = s;
    }

    for (int r = 0; r < nx; ++r)
    {
        auto s = Bin[static_cast<size_t> (r)] * u + Bc[static_cast<size_t> (r)];
        const auto* arow = &A[static_cast<size_t> (r * nx)];
        for (int c = 0; c < nx; ++c)
            s += arow[c] * h[static_cast<size_t> (c)];
        const auto* crow = &C[static_cast<size_t> (r * ni)];
        for (int c = 0; c < ni; ++c)
            s += crow[c] * i[static_cast<size_t> (c)];
        for (int d = 0; d < nd; ++d)
            s += Bd[static_cast<size_t> (r * nd + d)] * ud[static_cast<size_t> (d)];
        hNext[static_cast<size_t> (r)] = s;
    }
    std::swap (h, hNext);
    updateLight();
    updateDelays();
    updateHalls();

    if (! std::isfinite (y))
    {
        reset(); // sollte nicht vorkommen; lieber still als laut
        return 0.0;
    }
    return y;
}

double Solver::limitClamp (int k, double nv, double old) const noexcept
{
    // Integratorspannung vx = -v des OPV-Makromodells: jenseits der Versorgungsgrenzen wie eine Sperrschicht begrenzen
    const auto hi = clampHi[static_cast<size_t> (k)], lo = clampLo[static_cast<size_t> (k)];
    auto vx = -nv;
    const auto vxo = -old;
    if (vx > hi)
        vx = hi + limitJunction (vx - hi, vxo - hi, opampClampNvt, opampVcrit);
    else if (vx < lo)
        vx = lo - limitJunction (lo - vx, lo - vxo, opampClampNvt, opampVcrit);
    return -vx;
}

void Solver::settle (double seconds) noexcept
{
    const auto n = static_cast<int> (seconds * fs);
    for (int k = 0; k < n; ++k)
        tick (0.0);
}

void Solver::reset() noexcept
{
    std::fill (h.begin(), h.end(), 0.0);
    std::fill (v.begin(), v.end(), 0.0);
    // OPV-Integratoren in der Mitte der Versorgung beginnen (0 V laege tief in der Begrenzung)
    for (int k = 0; k < ni; ++k)
        if (clamped[static_cast<size_t> (k)] != 0)
            v[static_cast<size_t> (k)] = -0.5 * (clampHi[static_cast<size_t> (k)] + clampLo[static_cast<size_t> (k)]);
    std::copy (v.begin(), v.end(), r.begin());
    std::fill (i.begin(), i.end(), 0.0);
    std::fill (light.begin(), light.end(), 0.0);
    updateLight();
    std::fill (ud.begin(), ud.end(), 0.0);
    for (auto& line : lines)
    {
        std::fill (line.buffer.begin(), line.buffer.end(), 0.0);
        line.pos = 0;
        line.lp = 0.0;
    }
    for (auto& hall : halls)
    {
        for (auto& c : hall.combs)
        {
            std::fill (c.buf.begin(), c.buf.end(), 0.0);
            c.pos = 0;
            c.store = 0.0;
        }
        for (auto& a : hall.allpasses)
        {
            std::fill (a.buf.begin(), a.buf.end(), 0.0);
            a.pos = 0;
        }
    }
}

void Solver::updateHalls() noexcept
{
    // Hallmodul: Freeverb wie der Hall-Effekt der App, Decay ueber den Regler (Rueckkopplung 0,7 .. 0,98)
    const auto base = 4 * net.delays.size();
    for (size_t k = 0; k < halls.size(); ++k)
    {
        auto& hall = halls[k];
        const auto& rv = net.reverbs[k];
        const auto in = (probe[base + 2 * k] - probe[base + 2 * k + 1]) * 0.015;
        const auto feedback = 0.7 + 0.28 * std::clamp (controls[static_cast<size_t> (rv.param)], 0.0, 1.0);
        constexpr double damp = 0.25;
        double out = 0.0;
        for (auto& c : hall.combs)
        {
            const auto y = c.buf[c.pos];
            c.store = y * (1.0 - damp) + c.store * damp;
            c.buf[c.pos] = in + c.store * feedback;
            c.pos = (c.pos + 1) % c.buf.size();
            out += y;
        }
        for (auto& a : hall.allpasses)
        {
            const auto y = a.buf[a.pos];
            a.buf[a.pos] = out + y * 0.5;
            a.pos = (a.pos + 1) % a.buf.size();
            out = y - out;
        }
        ud[static_cast<size_t> (dynIndex[static_cast<size_t> (rv.source)])] = 3.0 * out;
    }
}

void Solver::updateDelays() noexcept
{
    // PT2399: Eingang (gegen Referenz) speichern, Verzoegerung aus dem Strom am VCO-Anschluss:
    // tau = 11,46 us/Ohm * 2,5 V / I (bei 2,5 V genau die Datenblattformel 11,46 ms/kOhm * (R + 2,59 kOhm)).
    // Der 1-Bit-Wandler arbeitet mit 44 kBit Speicher: Takt = 44000 / tau; nutzbare Bandbreite etwa Takt / 30.
    for (size_t k = 0; k < lines.size(); ++k)
    {
        auto& line = lines[k];
        const auto* pr = &probe[4 * k]; // in, ref, x, vco
        const auto size = line.buffer.size();
        line.buffer[line.pos] = pr[0] - pr[1];
        const auto current = (pr[2] - pr[3]) / net.delays[k].r0;
        const auto tau = std::clamp (11.46e-6 * 2.5 / std::max (current, 1e-7), 0.02, 1.0);
        const auto back = std::clamp (tau * fs, 2.0, static_cast<double> (size - 2));
        const auto whole = static_cast<size_t> (back);
        const auto frac = back - static_cast<double> (whole);
        const auto a = line.buffer[(line.pos + size - whole) % size];
        const auto b = line.buffer[(line.pos + size - whole - 1) % size];
        const auto delayed = a + (b - a) * frac;
        const auto fc = std::min (44000.0 / tau / 30.0, 0.45 * fs);
        line.lp += (delayed - line.lp) * (1.0 - std::exp (-2.0 * std::numbers::pi * fc / fs));
        ud[static_cast<size_t> (dynIndex[static_cast<size_t> (net.delays[k].source)])] = 1.8 * std::tanh (line.lp / 1.8); // Ausgang weich begrenzt (Rueckkopplung schwingt sich nicht hoch)
        line.pos = (line.pos + 1) % size;
    }
}

void Solver::updateLight() noexcept
{
    // Vactrol: Licht folgt dem LED-Strom (heller schnell, dunkler langsam); Widerstand faellt mit dem Licht
    // etwa wie (I / 10 mA)^-0,8 * 2 kOhm, dunkel 2 MOhm
    constexpr double rDark = 2.0e6, rLit = 2.0e3, iLit = 10.0e-3, gamma = 0.8;
    for (size_t k = 0; k < net.devices.size(); ++k)
    {
        const auto& d = net.devices[k];
        if (d.kind != Netlist::Kind::ldr)
            continue;
        const auto led = std::abs (i[static_cast<size_t> (d.port)]);
        auto& l = light[k];
        l += (led - l) * (led > l ? lightUp : lightDown);
        ldrG[k] = 1.0 / rDark + std::pow (std::max (l, 0.0) / iLit, gamma) / rLit;
    }
}

} // namespace ft::circuit
