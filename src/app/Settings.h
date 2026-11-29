#pragma once

#include "audio/AnalysisWorker.h"
#include "audio/Effects.h"
#include "audio/NoiseGate.h"

#include <juce_data_structures/juce_data_structures.h>

namespace ft
{

/** Persistente Einstellungen (Phase 1: JUCE PropertiesFile, XML). */
/** Effektparameter <-> JSON-Objekt (Bridge und Einstellungsdatei); fehlende Werte: Standard. */
/** Effektkette als JSON: { chain: [ { id, type, on, params: { name: Wert } } ] }. Beim Lesen werden Werte begrenzt,
    unbekannte Module verworfen und das alte Format (feste Kette bis 00.00.05) umgesetzt. */
juce::var effectsToVar (const EffectChainConfig& chain);
EffectChainConfig effectsFromVar (const juce::var& v);

class Settings
{
public:
    Settings();

    std::unique_ptr<juce::XmlElement> getAudioDeviceState() const;
    void setAudioDeviceState (const juce::XmlElement* xml);

    float getInputGainDb() const;
    void  setInputGainDb (float db);

    /** Eingangsgain je Eingangsgeraet (Name wie in der Geraeteliste). */
    bool  hasDeviceGain (const juce::String& device) const;
    float getDeviceGainDb (const juce::String& device, float fallback) const;
    void  setDeviceGainDb (const juce::String& device, float db);

    /** Eingangskanal je Eingangsgeraet (manche USB-Geraete liefern das Signal nur auf einem von zwei Kanaelen). */
    int  getDeviceChannel (const juce::String& device, int fallback) const;
    void setDeviceChannel (const juce::String& device, int channel);
    /** Kanal vom Nutzer bewusst gewaehlt: keine automatische Kanalpruefung mehr fuer dieses Geraet. */
    bool isDeviceChannelManual (const juce::String& device) const;
    void setDeviceChannelManual (const juce::String& device, bool manual);

    bool  getMonitoringOn() const;
    float getMonitorVolumeDb() const;
    void  setMonitoring (bool on, float volumeDb);

    NoiseGate::Parameters getNoiseGate() const;
    void setNoiseGate (const NoiseGate::Parameters& p);

    EffectChainConfig getEffects() const;
    void setEffects (const EffectChainConfig& chain);

    /** Aktuelles Instrument (Vorlagen-Id der Oberflaeche, z. B. "bass4"). */
    juce::String getInstrumentId() const;
    void setInstrumentId (const juce::String& id);

    /** true, wenn fuer das Instrument schon Tonbereich/Erkennungsparameter gespeichert sind. */
    bool hasProfile (const juce::String& instrument) const;

    /** Erkennung des aktuellen Instruments: Tonbereich und Parameter aus dessen Profil,
        Cent-Toleranz instrumentuebergreifend. */
    AnalysisWorker::DetectionConfig getDetectionConfig() const;
    void setDetectionConfig (const AnalysisWorker::DetectionConfig& c);

    /** Einstellungen der Oberflaeche (z. B. Stimmung, Schluessel, Uebungsbereich) als JSON-Werte
        unter frei waehlbaren Schluesseln. */
    juce::var getUiSettings();
    void setUiSetting (const juce::String& key, const juce::var& value);

    /** Ordner der Einstellungsdatei; auch fuer weitere Nutzerdaten (Kalibrierung). */
    juce::File getDataDirectory() const;

    void saveNow();

private:
    static juce::String profileKey (const juce::String& instrument, const char* name);

    juce::PropertiesFile props;
};

} // namespace ft
