#include "app/Settings.h"

namespace ft
{

namespace
{
    juce::PropertiesFile::Options makeOptions()
    {
        juce::PropertiesFile::Options o;
        o.applicationName          = "settings";
        o.filenameSuffix           = ".xml";
       #if JUCE_LINUX || JUCE_BSD
        o.folderName               = ".config/FretboardTrainer"; // JUCE legt sonst ~/FretboardTrainer an
       #else
        o.folderName               = "FretboardTrainer";
       #endif
        o.osxLibrarySubFolder      = "Application Support";
        o.storageFormat            = juce::PropertiesFile::storeAsXML;
        o.millisecondsBeforeSaving = 500;
        return o;
    }

    /** Einstellungsdatei; mit der Umgebungsvariable FT_DATA_DIR in einem eigenen Ordner (Tests, die
        die Daten des Nutzers nicht anfassen sollen). */
    juce::File settingsFile()
    {
        const auto dir = juce::SystemStats::getEnvironmentVariable ("FT_DATA_DIR", {}).trim();
        if (dir.isEmpty() || ! juce::File::isAbsolutePath (dir))
            return makeOptions().getDefaultFile();

        const juce::File folder (dir);
        folder.createDirectory();
        return folder.getChildFile ("settings.xml");
    }

    float getFloat (const juce::PropertiesFile& p, const char* key, float fallback)
    {
        return static_cast<float> (p.getDoubleValue (key, fallback));
    }
}

Settings::Settings() : props (settingsFile(), makeOptions())
{
}

std::unique_ptr<juce::XmlElement> Settings::getAudioDeviceState() const
{
    return props.getXmlValue ("audioDevice");
}

void Settings::setAudioDeviceState (const juce::XmlElement* xml)
{
    props.setValue ("audioDevice", xml);
}

float Settings::getInputGainDb() const       { return getFloat (props, "inputGainDb", 0.0f); }
void  Settings::setInputGainDb (float db)    { props.setValue ("inputGainDb", db); }

static juce::String deviceGainKey (const juce::String& device) { return "inputGainDb@" + device; }

bool Settings::hasDeviceGain (const juce::String& device) const
{
    return device.isNotEmpty() && props.containsKey (deviceGainKey (device));
}

float Settings::getDeviceGainDb (const juce::String& device, float fallback) const
{
    return hasDeviceGain (device) ? static_cast<float> (props.getDoubleValue (deviceGainKey (device), fallback)) : fallback;
}

void Settings::setDeviceGainDb (const juce::String& device, float db)
{
    if (device.isNotEmpty())
        props.setValue (deviceGainKey (device), db);
}

static juce::String deviceChannelKey (const juce::String& device) { return "inputChannel@" + device; }

int Settings::getDeviceChannel (const juce::String& device, int fallback) const
{
    return device.isNotEmpty() ? props.getIntValue (deviceChannelKey (device), fallback) : fallback;
}

void Settings::setDeviceChannel (const juce::String& device, int channel)
{
    if (device.isNotEmpty())
        props.setValue (deviceChannelKey (device), juce::jmax (0, channel));
}

bool Settings::isDeviceChannelManual (const juce::String& device) const
{
    return device.isNotEmpty() && props.getBoolValue ("inputChannelManual@" + device, false);
}

void Settings::setDeviceChannelManual (const juce::String& device, bool manual)
{
    if (device.isNotEmpty())
        props.setValue ("inputChannelManual@" + device, manual);
}

bool  Settings::getMonitoringOn() const      { return props.getBoolValue ("monitoringOn", true); }
float Settings::getMonitorVolumeDb() const   { return getFloat (props, "monitorVolumeDb", -6.0f); }

void Settings::setMonitoring (bool on, float volumeDb)
{
    props.setValue ("monitoringOn", on);
    props.setValue ("monitorVolumeDb", volumeDb);
}

namespace
{
    /** Startkette: die sechs klassischen Module, alle aus (wie vor der frei zusammenstellbaren Kette). */
    EffectChainConfig defaultEffectChain()
    {
        EffectChainConfig c;
        for (auto t : { EffectType::compressor, EffectType::overdrive, EffectType::eq, EffectType::chorus,
                        EffectType::delay, EffectType::reverb })
            c.push_back (EffectSlot::withDefaults (t, std::string (specFor (t).id) + "-1"));
        return c;
    }

    /** Altes Format (feste Kette mit compressorOn, driveMode, ... bis Version 00.00.05) in Module umsetzen. */
    EffectChainConfig chainFromLegacy (const juce::var& v)
    {
        const auto f = [&v] (const char* name, float def) { return static_cast<float> (static_cast<double> (v.getProperty (name, def))); };
        const auto on = [&v] (const char* name) { return static_cast<bool> (v.getProperty (name, false)); };
        const auto mode = juce::jlimit (0, 2, static_cast<int> (v.getProperty ("driveMode", 0)));
        const auto driveType = mode == 1 ? EffectType::distortion : mode == 2 ? EffectType::fuzz : EffectType::overdrive;

        const auto slot = [] (EffectType t, bool isOn, std::initializer_list<float> values)
        {
            auto s = EffectSlot::withDefaults (t, std::string (specFor (t).id) + "-1");
            s.on = isOn;
            size_t i = 0;
            for (auto x : values)
                s.values[i++] = x;
            return s.clamped();
        };
        return {
            slot (EffectType::compressor, on ("compressorOn"), { f ("compThresholdDb", -24), f ("compRatio", 4), f ("compAttackMs", 5),
                                                                 f ("compReleaseMs", 150), f ("compMakeupDb", 6) }),
            slot (driveType, on ("driveOn"), { f ("driveDb", 18), f ("driveTone", 0.5f), f ("driveLevelDb", -6), f ("driveBlend", 0) }),
            slot (EffectType::eq, on ("eqOn"), { f ("eqBassDb", 0), f ("eqMidDb", 0), f ("eqMidHz", 800), f ("eqTrebleDb", 0) }),
            slot (EffectType::chorus, on ("chorusOn"), { f ("chorusRateHz", 0.8f), f ("chorusDepthMs", 3), f ("chorusMix", 0.5f) }),
            slot (EffectType::delay, on ("delayOn"), { f ("delayMs", 350), f ("delayFeedback", 0.35f), f ("delayMix", 0.3f) }),
            slot (EffectType::reverb, on ("reverbOn"), { f ("reverbSize", 0.6f), f ("reverbDamping", 0.4f), f ("reverbMix", 0.25f) }),
        };
    }
}

juce::var effectsToVar (const EffectChainConfig& chain)
{
    juce::Array<juce::var> slots;
    for (const auto& slot : chain)
    {
        const auto& spec = specFor (slot.type);
        auto* params = new juce::DynamicObject();
        for (int i = 0; i < spec.numParams; ++i)
            params->setProperty (spec.params[static_cast<size_t> (i)].name, slot.values[static_cast<size_t> (i)]);
        auto* o = new juce::DynamicObject();
        o->setProperty ("id", juce::String (slot.id));
        if (! slot.device.empty())
            o->setProperty ("device", juce::String (slot.device));
        if (! slot.circuit.empty())
            o->setProperty ("circuit", juce::String (slot.circuit));
        o->setProperty ("type", spec.id);
        o->setProperty ("on", slot.on);
        o->setProperty ("params", juce::var (params));
        slots.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("chain", slots);
    return juce::var (root);
}

EffectChainConfig effectsFromVar (const juce::var& v)
{
    if (! v.isObject())
        return defaultEffectChain();
    const auto* slots = v.getProperty ("chain", {}).getArray();
    if (slots == nullptr)
        return v.hasProperty ("compressorOn") || v.hasProperty ("driveOn") ? chainFromLegacy (v) : defaultEffectChain();

    EffectChainConfig chain;
    for (const auto& s : *slots)
    {
        const auto type = effectTypeFromId (s.getProperty ("type", {}).toString().toStdString());
        // Kennung: nur einfache Zeichen, begrenzte Laenge (kommt aus der Oberflaeche bzw. Presets)
        const auto id = s.getProperty ("id", {}).toString().retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_").substring (0, 40);
        if (! type || id.isEmpty() || static_cast<int> (chain.size()) >= maxEffectSlots)
            continue;
        auto slot = EffectSlot::withDefaults (*type, id.toStdString());
        slot.device = s.getProperty ("device", {}).toString()
                          .retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_:.").substring (0, 80).toStdString();
        slot.circuit = s.getProperty ("circuit", {}).toString()
                           .retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789-").substring (0, 40).toStdString();
        slot.on = static_cast<bool> (s.getProperty ("on", false));
        const auto params = s.getProperty ("params", {});
        const auto& spec = specFor (*type);
        for (int i = 0; i < spec.numParams; ++i)
        {
            const auto* name = spec.params[static_cast<size_t> (i)].name;
            if (params.hasProperty (name))
                slot.values[static_cast<size_t> (i)] = static_cast<float> (static_cast<double> (params.getProperty (name, 0.0)));
        }
        chain.push_back (slot.clamped());
    }
    return chain;
}

EffectChainConfig Settings::getEffects() const
{
    return effectsFromVar (juce::JSON::fromString (props.getValue ("effects")));
}

void Settings::setEffects (const EffectChainConfig& chain)
{
    props.setValue ("effects", juce::JSON::toString (effectsToVar (chain), true));
}

NoiseGate::Parameters Settings::getNoiseGate() const
{
    const NoiseGate::Parameters d;
    NoiseGate::Parameters p;
    p.thresholdDb  = getFloat (props, "gateThresholdDb",  d.thresholdDb);
    p.attackMs     = getFloat (props, "gateAttackMs",     d.attackMs);
    p.holdMs       = getFloat (props, "gateHoldMs",       d.holdMs);
    p.releaseMs    = getFloat (props, "gateReleaseMs",    d.releaseMs);
    p.hysteresisDb = getFloat (props, "gateHysteresisDb", d.hysteresisDb);
    return p;
}

void Settings::setNoiseGate (const NoiseGate::Parameters& p)
{
    props.setValue ("gateThresholdDb",  p.thresholdDb);
    props.setValue ("gateAttackMs",     p.attackMs);
    props.setValue ("gateHoldMs",       p.holdMs);
    props.setValue ("gateReleaseMs",    p.releaseMs);
    props.setValue ("gateHysteresisDb", p.hysteresisDb);
}

juce::String Settings::getInstrumentId() const
{
    return props.getValue ("instrument", "guitar6");
}

void Settings::setInstrumentId (const juce::String& id)
{
    props.setValue ("instrument", id);
}

juce::String Settings::profileKey (const juce::String& instrument, const char* name)
{
    return "inst." + instrument + "." + name;
}

bool Settings::hasProfile (const juce::String& instrument) const
{
    return props.containsKey (profileKey (instrument, "minHz"));
}

AnalysisWorker::DetectionConfig Settings::getDetectionConfig() const
{
    const AnalysisWorker::DetectionConfig d;
    AnalysisWorker::DetectionConfig c;
    const auto id = getInstrumentId();

    // Profil des aktuellen Instruments; ohne Profil die frueheren instrumentunabhaengigen Werte
    auto value = [&] (const char* name, const char* legacyKey, float fallback)
    {
        const auto key = profileKey (id, name);
        return props.containsKey (key) ? getFloat (props, key.toRawUTF8(), fallback)
                                       : getFloat (props, legacyKey, fallback);
    };

    c.minHz                   = value ("minHz",            "detectMinHz",          d.minHz);
    c.maxHz                   = value ("maxHz",            "detectMaxHz",          d.maxHz);
    c.tuning.minRiseDb        = value ("minRiseDb",        "tuneMinRiseDb",        d.tuning.minRiseDb);
    c.tuning.strongFluxFactor = value ("strongFluxFactor", "tuneStrongFluxFactor", d.tuning.strongFluxFactor);
    c.tuning.fluxMultiplier   = value ("fluxMultiplier",   "tuneFluxMultiplier",   d.tuning.fluxMultiplier);
    c.tuning.stableFrames     = static_cast<int> (value ("stableFrames", "tuneStableFrames", static_cast<float> (d.tuning.stableFrames)));
    c.tuning.legatoFrames     = static_cast<int> (value ("legatoFrames", "tuneLegatoFrames", static_cast<float> (d.tuning.legatoFrames)));

    // Die Cent-Toleranz haengt vom Spieler ab, nicht vom Instrument
    c.centsTolerance = getFloat (props, "detectCentsTolerance", d.centsTolerance);
    return c;
}

void Settings::setDetectionConfig (const AnalysisWorker::DetectionConfig& c)
{
    const auto id = getInstrumentId();
    props.setValue (profileKey (id, "minHz"),            c.minHz);
    props.setValue (profileKey (id, "maxHz"),            c.maxHz);
    props.setValue (profileKey (id, "minRiseDb"),        c.tuning.minRiseDb);
    props.setValue (profileKey (id, "strongFluxFactor"), c.tuning.strongFluxFactor);
    props.setValue (profileKey (id, "fluxMultiplier"),   c.tuning.fluxMultiplier);
    props.setValue (profileKey (id, "stableFrames"),     c.tuning.stableFrames);
    props.setValue (profileKey (id, "legatoFrames"),     c.tuning.legatoFrames);
    props.setValue ("detectCentsTolerance", c.centsTolerance);
}

juce::var Settings::getUiSettings()
{
    auto* result = new juce::DynamicObject();
    const auto& all = props.getAllProperties();

    for (int i = 0; i < all.size(); ++i)
    {
        const auto key = all.getAllKeys()[i];
        if (key.startsWith ("ui."))
            // fromString statt parse: parse liest nur Objekte/Arrays, Texte und Zahlen kaemen leer zurueck
            result->setProperty (key.substring (3), juce::JSON::fromString (all.getAllValues()[i]));
    }

    return juce::var (result);
}

void Settings::setUiSetting (const juce::String& key, const juce::var& value)
{
    if (value.isVoid() || value.isUndefined())
        props.removeValue ("ui." + key);
    else
        props.setValue ("ui." + key, juce::JSON::toString (value, true));
}

juce::File Settings::getDataDirectory() const
{
    return props.getFile().getParentDirectory();
}

void Settings::saveNow()
{
    props.saveIfNeeded();
}

} // namespace ft
