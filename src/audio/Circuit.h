#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ft::circuit
{

/** Bauteilgenaue Simulation von Effektpedal-Schaltungen (Netzliste -> Echtzeit).

    Verfahren: nichtlineares Zustandsraummodell nach der Knoten-DK-Methode (Holters/Zoelzer 2015,
    "A Generalized Method for the Derivation of Non-Linear State-Space Models from Circuit Schematics").
    Kondensatoren werden mit der Trapezregel diskretisiert; der lineare Teil der Schaltung (Widerstaende,
    Potis, Kondensatoren, Spannungsquellen, ideale Operationsverstaerker) steckt in festen Matrizen, nur die
    nichtlinearen Bauteile (Dioden, Transistoren, JFETs, Ausgangsstufen realer Operationsverstaerker) werden je
    Sample mit dem Newton-Verfahren geloest. Potis aendern nur Leitwerte: die Matrizen werden dann ohne
    Speicheranforderung neu berechnet (echtzeitfaehig), die Kondensatorzustaende bleiben.

    Netzliste (Text, eine Zeile je Bauteil, Werte mit Vorsatz p n u m k M, auch 4k7 / 2u2):
        name Bezeichnung
        input in            Knoten, an dem das Instrument anliegt (ideale Quelle gegen Masse)
        output out          Knoten, dessen Spannung (gegen Masse) der Ausgang ist
        oversample 2        interne Ueberabtastung (1..4)
        settle 3            Einschwingzeit in Sekunden nach dem Laden (Standard 1, hoechstens 10)
        gain -6             Ausgangspegel-Korrektur in dB
        Rx a b 10k          Widerstand
        Cx a b 47n          Kondensator
        Vx a b 9            Gleichspannungsquelle (a = Plus)
        Dx anode kathode 1n4148 [is=.. n=..]
        Qx c b e 2n3904 [bf=.. br=.. is=.. n=..]       (NPN/PNP laut Modell)
        Jx d g s 2n5458 [vto=.. beta=.. lambda=..]     (N-Kanal-JFET)
        Mx d g s 2n7000 [vto=.. beta=.. lambda=..]     MOSFET (N/P laut Modell, Anreicherung)
        Zx anode kathode 5.1 [is=.. n=..]              Zenerdiode mit Durchbruchspannung in Volt
        Lx a b 500m                                    Spule (als Gyrator mit Kondensator, exakt im Modell)
        Ux out in vdd cd4049                           CMOS-Inverter (ungepuffert: P- und N-MOSFET, Versorgung vdd)
        Xx out plus minus 4558 [vneg vpos]             Operationsverstaerker ("ideal" = idealer Verstaerker)
        Wx anode kathode ra rb [pair]                  Vactrol: LED (pair = zwei LEDs gegensinnig) beleuchtet einen
                                                       Fotowiderstand zwischen ra und rb (dunkel 2 MOhm, 10 mA: 2 kOhm,
                                                       heller in 5 ms, dunkler in 50 ms)
        Tx in out ref vco vcc                          Echo-Chip PT2399 als Verhaltensmodell: Spannung in gegen ref
                                                       verzoegert als Quelle an out (gegen ref); ref = vcc/2 ueber 15 kOhm;
                                                       vco wird intern auf ref gehalten (ueber 2,59 kOhm), Verzoegerung
                                                       = 11,46 us/Ohm * 2,5 V / Strom aus vco (Datenblattformel),
                                                       wird mit der Verzoegerung dumpfer, Ausgang weich begrenzt
        Hx in out ref p1                               Hallmodul (BTDR-3H) als Verhaltensmodell: Hall (Freeverb, mono)
                                                       der Spannung in gegen ref als Quelle an out (gegen ref);
                                                       Regler p1..p12 = Decay
        Ox out plus minus abc vpos                     Steilheitsverstaerker (OTA, LM13700/CA3080), V- an Masse:
                                                       Ausgangsstrom Iabc * tanh((v+ - v-) / 2Ut), Iabc fliesst in abc (2 Ube)
        Px a w b 100k log p1                           Poti: Regler p1..p12 dreht den Schleifer w von a nach b
                                                       (Kennlinie lin | log | rlog)
    Masse heisst 0 oder gnd. Kommentare beginnen mit # oder ; */

enum class Taper { lin, log, rlog };

/** Hoechstzahl der Regler (Potis) einer Schaltung: p1 .. p12. */
constexpr int maxControls = 12;
using Controls = std::array<double, maxControls>;

struct Netlist
{
    struct Resistor { int a = -1, b = -1; double r = 1.0; int pot = -1; bool upper = false; };
    struct Pot { double r = 1.0; Taper taper = Taper::lin; int param = 0; };
    struct Capacitor { int a = -1, b = -1; double c = 0.0; };
    struct Source { int a = -1, b = -1; double v = 0.0; bool input = false; bool dynamic = false; };
    /** Verzoegerungsbaustein (PT2399): verzoegerte Eingangsspannung (gegen ref) als Quelle an out. */
    struct Delay { int in = -1, ref = -1, x = -1, vco = -1, source = -1; double r0 = 2590.0; };
    /** Hallmodul (BTDR-3H) als Verhaltensmodell: Hall der Eingangsspannung (gegen ref) als Quelle an out. */
    struct Reverb { int in = -1, ref = -1, source = -1, param = 0; };
    struct Nullor { int plus = -1, minus = -1, out = -1; };
    /** Linearer spannungsgesteuerter Strom: gm * (v(cp) - v(cn)) fliesst von np nach nn (durch das Element). */
    struct Transconductance { int np = -1, nn = -1, cp = -1, cn = -1; double gm = 0.0; };
    struct Port { int a = -1, b = -1; };
    enum class Kind { diode, bjt, jfet, vccs, zener, ota, ldr };
    struct Device
    {
        Kind kind = Kind::diode;
        int port = 0;              ///< erster Port (bjt/jfet/vccs: zwei Ports ab hier)
        std::array<double, 4> p {}; ///< diode: is, n, Richtung, Zusatz | bjt: is, bf, br, n | jfet/mosfet: vto, beta, lambda
                                    ///< | vccs: gm, imax, vhi, vlo | zener: is, n, Durchbruch
                                    ///< | ota: is (Steuereingang), vhi, vlo (Ausgangsgrenzen); drei Ports ab port
                                    ///< | ldr: is, n (LED), Paar (1 = zwei LEDs gegensinnig); Port+1 = Fotowiderstand
    };

    std::string name;
    int oversample = 2;
    double gainDb = 0.0;
    double inputVolts = 1.0; ///< Volt je Vollaussteuerung des Eingangs
    double settleSeconds = 1.0; ///< so lange laufen lassen, bis grosse Kondensatoren geladen sind
    std::vector<std::string> nodes; ///< ohne Masse
    int output = -1;
    std::vector<Resistor> resistors;
    std::vector<Pot> pots;
    std::vector<Capacitor> capacitors;
    std::vector<Source> sources;
    std::vector<Nullor> nullors;
    std::vector<Transconductance> transconductances;
    std::vector<Port> ports;
    std::vector<Device> devices;
    std::vector<Delay> delays;
    std::vector<Reverb> reverbs;
};

/** Netzliste lesen; nullopt mit Fehlertext (Zeilennummer) bei Fehlern. */
std::optional<Netlist> parseNetlist (std::string_view text, std::string& error);

/** Echtzeit-Loeser fuer eine Netzliste bei fester Abtastrate. */
class Solver
{
public:
    /** Alloziert alles; nicht im Audio-Thread. false, wenn die Schaltung nicht loesbar ist. */
    bool build (const Netlist& netlist, double sampleRate);

    /** Potistellungen 0..1 (je Regler p1..p12); berechnet die Matrizen neu, ohne zu allozieren. */
    void setControls (const Controls& positions) noexcept;

    /** Ein Sample: Eingangsspannung -> Ausgangsspannung. */
    double tick (double inputVolts) noexcept;

    /** Arbeitspunkt einschwingen lassen (Eingang 0). */
    void settle (double seconds) noexcept;

    /** Zustaende zuruecksetzen (danach settle). */
    void reset() noexcept;

    int lastIterations() const noexcept { return iterations; }
    bool ok() const noexcept { return built; }

private:
    void rebuild() noexcept;
    void evaluate (const Netlist::Device& d, const double* v, double* i, double* jac) const noexcept;
    void findBlocks();
    struct Block;
    bool solveBlock (const Block& blk, int maxIterations) noexcept;
    double limitClamp (int port, double proposed, double old) const noexcept;

    Netlist net;
    double fs = 96000.0;
    bool built = false;
    Controls controls = [] { Controls c; c.fill (0.5); return c; }();

    int nn = 0, np = 0, nm = 0, size = 0; // Knoten, Quellen, Nulloren, Gesamtgroesse
    int nx = 0, ni = 0;                   // Zustaende (Kondensatoren), nichtlineare Ports
    int inputSource = -1;

    // Arbeitsspeicher (bei build angelegt)
    std::vector<double> S, Sinv, work;
    std::vector<int> pivots;
    std::vector<double> A, Bin, Bc, C, D, Ein, Ec, F, Do, Fo;
    double Eoin = 0.0, Eoc = 0.0;
    std::vector<double> pLast, pTarget; // Quellen-Stufung, wenn Newton nicht konvergiert
    std::vector<double> h, hNext, v, i, p, r, J, Ji, dv; // r: Loesung des vorigen Samples (Startwert)
    std::vector<double> gx;   // 2 C fs je Kondensator
    std::vector<double> vcrit; // je Port: Grenzspannung fuer die Schrittbegrenzung (0 = einfache Begrenzung)
    std::vector<double> vt;    // je Port: n * Vt (Sperrschicht) bzw. 0
    std::vector<double> vstep; // je Port: groesster Newton-Schritt (ohne Sperrschicht)
    std::vector<double> clampHi, clampLo; // je Port: Begrenzung des OPV-Integrators
    std::vector<char> clamped;
    std::vector<int> blockStart, blockLen; // je Port: Block des Bauteils in der Jacobi-Matrix
    std::vector<double> light, ldrG;       // je Bauteil (nur Vactrol): Lichtmenge (als LED-Strom) und Leitwert
    double lightUp = 1.0, lightDown = 1.0; // Glaettung je Sample: heller bzw. dunkler werden
    int iterations = 0;

    // Quellen, deren Wert sich je Sample aendert (Ausgang der Verzoegerung), und Messpunkte (Knotenspannungen)
    int nd = 0, nq = 0;
    std::vector<int> dynIndex;     // je Quelle: Index der veraenderlichen Quelle oder -1
    std::vector<int> probeNodes;   // je Messpunkt: Knoten
    std::vector<double> Bd, Ed, Eod, Dp, Epin, Epc, Epd, Fp, ud, probe;
    struct DelayLine
    {
        std::vector<double> buffer;
        size_t pos = 0;
        double lp = 0.0;
    };
    std::vector<DelayLine> lines;
    struct Hall // Freeverb (mono): 8 Kammfilter, 4 Allpaesse
    {
        struct Comb { std::vector<double> buf; size_t pos = 0; double store = 0.0; };
        struct Allpass { std::vector<double> buf; size_t pos = 0; };
        std::array<Comb, 8> combs;
        std::array<Allpass, 4> allpasses;
    };
    std::vector<Hall> halls;

    void updateLight() noexcept;
    void updateDelays() noexcept;
    void updateHalls() noexcept;

    /** Teilsysteme der nichtlinearen Gleichungen, in Loesungsreihenfolge (spaetere haengen nur von frueheren ab). */
    struct Block { std::vector<int> ports, devices; };
    std::vector<Block> blocks;
};

} // namespace ft::circuit
