#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ft
{

/** Effektkette fuer das Mithoeren (SPEC Abschnitt 7: Effekte, Phase 9).

    Die Kette ist eine frei zusammenstellbare Folge von Modulen (Kompressor, Overdrive, Distortion, Fuzz,
    Equalizer, Chorus, Delay, Hall, Phaser, Flanger, Octaver, Wah-Wah, Feedback); jedes Modul kann mehrfach vorkommen, an- und ausgeschaltet und
    verschoben werden. Alle Module arbeiten ohne zusaetzliche Latenz und in Stereo (Mono-Eingang wird auf
    beide Kanaele gelegt). Die Erkennung bekommt weiterhin das trockene Eingangssignal.

    Ein-/Ausschalten blendet weich (keine Knackser); Delay und Hall sind als Send aufgebaut, ihre
    Fahnen klingen nach dem Ausschalten aus. Echtzeitfaehig: Eine neue Zusammenstellung (setConfig)
    wird im Message-Thread gebaut und im Audio-Thread nur noch eingehaengt; bleibende Module werden
    weiterverwendet (Fahnen reissen nicht ab). Reglerwerte gehen ueber atomics an die Module. */

enum class EffectType { compressor, overdrive, distortion, fuzz, eq, chorus, delay, reverb, phaser, flanger, octaver, wah,
                        feedback, circuit };

constexpr int maxEffectParams = 13; // Pedalschaltungen: 12 Potis und Pegel; die anderen Module nutzen hoechstens 5
constexpr int maxEffectSlots = 16;

struct EffectParamSpec
{
    const char* name;   ///< Schluessel im JSON (z. B. "gainDb")
    float min, max, def;
};

struct EffectTypeSpec
{
    EffectType type;
    const char* id;     ///< Schluessel im JSON (z. B. "overdrive")
    int numParams;
    std::array<EffectParamSpec, maxEffectParams> params;
};

/** Alle Modultypen mit ihren Reglern (Bereiche und Startwerte). */
const std::vector<EffectTypeSpec>& effectTypes();
const EffectTypeSpec& specFor (EffectType type);
std::optional<EffectType> effectTypeFromId (std::string_view id);

/** Ein Modul in der Kette. */
struct EffectSlot
{
    std::string id;     ///< eindeutig in der Kette (bleibt beim Verschieben gleich)
    std::string device; ///< Effektgeraet, aus dem das Modul stammt (Name, Regler; nur fuer die Oberflaeche), leer = Grundmodul
    std::string circuit; ///< nur Typ circuit: Kennung der Pedalschaltung (CircuitLibrary), Regler p1..p12 = Potis
    EffectType type = EffectType::compressor;
    bool on = false;
    std::array<float, maxEffectParams> values {};

    /** Startwerte des Typs. */
    static EffectSlot withDefaults (EffectType type, std::string id);
    /** Werte in die erlaubten Bereiche bringen. */
    EffectSlot clamped() const;
};

using EffectChainConfig = std::vector<EffectSlot>;

/** Biquad (Direktform II transponiert), Koeffizienten nach R. Bristow-Johnson. */
struct Biquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    float process (float x) noexcept
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0.0f; }
    /** Neue Koeffizienten, Zustand bleibt (weiche Uebergaenge beim Regeln). */
    void setFrom (const Biquad& c) noexcept { b0 = c.b0; b1 = c.b1; b2 = c.b2; a1 = c.a1; a2 = c.a2; }

    static Biquad lowShelf (double sampleRate, double hz, double gainDb);
    static Biquad highShelf (double sampleRate, double hz, double gainDb);
    static Biquad peak (double sampleRate, double hz, double gainDb, double q);
    static Biquad lowPass (double sampleRate, double hz, double q = 0.7071);
    static Biquad highPass (double sampleRate, double hz, double q = 0.7071);
};

/** Wert, der sich in ca. 20 ms an sein Ziel annaehert (gegen Zippergeraeusche). */
struct Smoothed
{
    float current = 0.0f, target = 0.0f, coeff = 0.0f;
    void prepare (double sampleRate, float value) noexcept;
    float next() noexcept { return current += (target - current) * coeff; }
};

/** Ein Effektmodul. Reglerwerte kommen ueber setTarget (beliebiger Thread) und werden im Audio-Thread
    am Blockanfang uebernommen. */
class EffectUnit
{
public:
    explicit EffectUnit (EffectType t) : type (t) {}
    virtual ~EffectUnit() = default;

    /** Alloziert; nicht im Audio-Thread. */
    void prepare (double sampleRate, int maxBlockSize);
    void setTarget (bool on, const std::array<float, maxEffectParams>& values) noexcept;
    /** Stereo, an Ort und Stelle. n <= maxBlockSize. */
    void process (float* left, float* right, int n) noexcept;

    const EffectType type;

protected:
    /** Puffer anlegen (sr steht fest). */
    virtual void onPrepare() = 0;
    /** Neue Reglerwerte (bereits begrenzt). Echtzeitfaehig. */
    virtual void onParameters (const std::array<float, maxEffectParams>& v) noexcept = 0;
    /** Nasses Signal an Ort und Stelle (Ueberblendung uebernimmt die Basisklasse). */
    virtual void render (float* left, float* right, int n) noexcept = 0;
    /** Send-Effekte (Delay, Hall): bekommen die Ein/Aus-Huellkurve als Send-Pegel und mischen selbst. */
    virtual bool isSend() const noexcept { return false; }
    virtual void renderSend (float*, float*, const float*, int) noexcept {}

    double sr = 48000.0;

private:
    void applyPending() noexcept;

    std::array<std::atomic<float>, maxEffectParams> pendingValues {};
    std::atomic<bool> pendingOn { false };
    std::atomic<std::uint32_t> version { 1 };
    std::uint32_t seen = 0;
    bool prepared = false;
    Smoothed onAmount;
    std::vector<float> env, dryL, dryR;
};

/** Neues Modul des Typs (nicht vorbereitet); circuit: Pedalschaltung fuer den Typ circuit. */
std::unique_ptr<EffectUnit> createEffectUnit (EffectType type, const std::string& circuit = {});

class EffectChain
{
public:
    EffectChain();
    ~EffectChain();

    /** Message-Thread, Audio steht (z. B. beim Start des Geraets). */
    void prepare (double sampleRate, int maxBlockSize);

    /** Message-Thread: neue Zusammenstellung. Bleibende Module (gleiche id und gleicher Typ) behalten ihren
        Zustand; neue werden hier angelegt und vorbereitet. */
    void setConfig (const EffectChainConfig& config);
    const EffectChainConfig& getConfig() const noexcept { return config; }

    /** Message-Thread: einen Reglerwert (index laut specFor) bzw. An/Aus eines Moduls setzen, ohne die
        Zusammenstellung neu zu bauen (schnell genug fuer MIDI-Regler und Joystick). false = kein solches Modul. */
    bool setParam (const std::string& id, int index, float value);
    bool setOn (const std::string& id, bool on);

    /** Audio-Thread: Mono-Eingang -> Stereo-Ausgang (left/right duerfen nicht mit in ueberlappen). */
    void process (const float* in, float* left, float* right, int n) noexcept;

private:
    struct Snapshot
    {
        std::vector<std::shared_ptr<EffectUnit>> owned;
        std::vector<EffectUnit*> units;
    };

    void retireSnapshots();

    EffectChainConfig config;
    std::vector<std::pair<std::string, std::shared_ptr<EffectUnit>>> unitsById; ///< aktuelle Module (Message-Thread)
    std::vector<std::shared_ptr<Snapshot>> snapshots;                           ///< noch nicht freigegeben
    std::atomic<Snapshot*> pending { nullptr };    ///< naechste Zusammenstellung fuer den Audio-Thread
    std::atomic<Snapshot*> inUse { nullptr };      ///< die der Audio-Thread gerade benutzt
    Snapshot* active = nullptr;                    ///< nur Audio-Thread
    double sr = 48000.0;
    int maxBlock = 2048;
};

} // namespace ft
