// Karte „Steuerung“ auf der Effektseite: MIDI-Eingang wählen, Zuordnungen anlegen (Ziel wählen, Lernen) und entfernen.

import { useEffect, useState } from "react";
import { api, type MidiInputs } from "../api";
import { t } from "../i18n";
import type { UiSettings } from "../practice/settings";
import { cancelLearn, presetNames, startLearn, useLearning } from "./ControllerHost";
import {
  MAX_BINDINGS, isContinuousTarget, knobFor, newBindingId, padName, readBindings, saveBindings, sameSource,
  type ControlBinding, type ControlSource, type ControlTarget,
} from "./controls";
import { deviceOf, type EffectDevice } from "./devices";
import { kindOf, type EffectSlot } from "./effects";

interface Props {
  ui: UiSettings;
  onUiChange: (ui: UiSettings) => void;
  chain: EffectSlot[];
  devices: EffectDevice[];
}

/** Anzeigenamen der Module (gleichnamige werden durchnummeriert). */
function moduleNames(chain: EffectSlot[], devices: EffectDevice[]): Map<string, string> {
  const base = chain.map((s) => deviceOf(s, devices)?.name ?? t(kindOf(s.type).name));
  const names = new Map<string, string>();
  chain.forEach((s, i) => {
    const same = base.filter((b) => b === base[i]).length;
    const n = base.slice(0, i + 1).filter((b) => b === base[i]).length;
    names.set(s.id, same > 1 ? `${base[i]} ${n}` : base[i]);
  });
  return names;
}

function knobsOf(slot: EffectSlot, devices: EffectDevice[]) {
  return deviceOf(slot, devices)?.controls ?? kindOf(slot.type).knobs;
}

export function sourceLabel(s: ControlSource): string {
  switch (s.kind) {
    case "midi": {
      const what = s.type === "cc" ? t("MIDI-Regler {n}", { n: s.number })
        : s.type === "note" ? t("MIDI-Note {n}", { n: s.number }) : t("MIDI-Programm {n}", { n: s.number + 1 });
      return `${what} (${t("Kanal {n}", { n: s.channel })})`;
    }
    case "axis":
      return `${padName(s.pad)}: ${s.index >= 32 ? t("Taste {n} (analog)", { n: s.index - 31 }) : t("Achse {n}", { n: s.index + 1 })}`;
    case "button":
      return `${padName(s.pad)}: ${t("Taste {n}", { n: s.index + 1 })}`;
    case "key":
      return s.combo;
  }
}

function targetLabel(target: ControlTarget, chain: EffectSlot[], devices: EffectDevice[], names: Map<string, string>): string | null {
  switch (target.kind) {
    case "param": {
      const hit = knobFor(target, chain, devices);
      return hit ? `${names.get(target.slot)}: ${t(hit.knob.label)}` : null;
    }
    case "toggle":
      return names.has(target.slot) ? `${names.get(target.slot)}: ${t("An/Aus")}` : null;
    case "preset":
      return `${t("Preset")}: ${t(target.name)}`;
    case "next":
      return t("Nächstes Preset");
    case "prev":
      return t("Voriges Preset");
  }
}

export function ControlsCard({ ui, onUiChange, chain, devices }: Props) {
  const [midi, setMidi] = useState<MidiInputs & { error?: string }>({ devices: [], current: "" });
  const [target, setTarget] = useState("");
  const [note, setNote] = useState("");
  const learning = useLearning();
  const bindings = readBindings(ui);
  const names = moduleNames(chain, devices);
  const presets = presetNames(ui);

  const loadMidi = () => api.getMidiInputs().then((m) => setMidi(m ?? { devices: [], current: "" }));
  useEffect(() => {
    void loadMidi();
    return () => cancelLearn();
  }, []);

  const store = (next: ControlBinding[]) => onUiChange(saveBindings(ui, next));

  const learn = () => {
    if (!target) return;
    const tgt = JSON.parse(target) as ControlTarget;
    setNote("");
    startLearn(isContinuousTarget(tgt), (source) => {
      const current = readBindings(ui);
      if (current.some((b) => sameSource(b.source, source) && JSON.stringify(b.target) === JSON.stringify(tgt))) {
        setNote(t("Diese Zuordnung gibt es schon."));
        return;
      }
      store([...current, { id: newBindingId(current), source, target: tgt }]);
      setNote(t("Zugeordnet: {src}", { src: sourceLabel(source) }));
    });
  };

  const midiMissing = midi.current === "" && typeof ui["midi.input"] === "string" && ui["midi.input"] !== "";

  return (
    <section className="card wide-card fx-controls">
      <h2>{t("Steuerung")}</h2>
      <p className="hint">
        {t("Regler, An/Aus und Presets lassen sich mit einem MIDI-Controller, einem Joystick oder Gamepad (z. B. als Wah-Pedal) und mit Tastenkombinationen steuern – auf jeder Seite der App.")}
      </p>

      <div className="fx-controls-row">
        <label>
          <span>{t("MIDI-Eingang")}</span>
          <select value={midi.current} onChange={(e) => void api.setMidiInput(e.target.value).then((m) => {
            setMidi(m);
            onUiChange({ ...ui, "midi.input": e.target.value });
          })}>
            <option value="">{t("(kein MIDI)")}</option>
            {midi.devices.map((d) => <option key={d.id} value={d.id}>{d.name}</option>)}
          </select>
        </label>
        <button onClick={() => void loadMidi()}>{t("Aktualisieren")}</button>
        {midi.error && <span className="error">{midi.error}</span>}
        {!midi.error && midiMissing && <span className="hint">{t("Das zuletzt gewählte MIDI-Gerät ist nicht angeschlossen.")}</span>}
      </div>

      {bindings.length > 0 ? (
        <ul className="fx-bindings">
          {bindings.map((b) => {
            const label = targetLabel(b.target, chain, devices, names);
            return (
              <li key={b.id} className={label ? "" : "stale"}>
                <span className="fx-binding-src">{sourceLabel(b.source)}</span>
                <span aria-hidden>→</span>
                <span className="fx-binding-target">{label ?? t("Modul fehlt in der aktuellen Kette")}</span>
                {b.target.kind === "param" && (
                  <label className="check">
                    <input type="checkbox" checked={!!b.invert}
                           onChange={(e) => store(bindings.map((x) => (x.id === b.id ? { ...x, invert: e.target.checked || undefined } : x)))} />
                    {t("umgekehrt")}
                  </label>
                )}
                <button className="icon-button" title={t("Zuordnung entfernen")} aria-label={t("Zuordnung entfernen")}
                        onClick={() => store(bindings.filter((x) => x.id !== b.id))}>✕</button>
              </li>
            );
          })}
        </ul>
      ) : (
        <p className="hint">{t("Noch keine Zuordnungen.")}</p>
      )}

      <div className="fx-controls-row">
        <label>
          <span>{t("Ziel")}</span>
          <select value={target} disabled={learning} onChange={(e) => setTarget(e.target.value)}>
            <option value="">{t("– Ziel wählen –")}</option>
            {chain.map((slot) => (
              <optgroup key={slot.id} label={names.get(slot.id)}>
                {knobsOf(slot, devices).map((k) => (
                  <option key={k.key} value={JSON.stringify({ kind: "param", slot: slot.id, key: k.key })}>
                    {names.get(slot.id)}: {t(k.label)}
                  </option>
                ))}
                <option value={JSON.stringify({ kind: "toggle", slot: slot.id })}>{names.get(slot.id)}: {t("An/Aus")}</option>
              </optgroup>
            ))}
            <optgroup label={t("Presets")}>
              <option value={JSON.stringify({ kind: "next" })}>{t("Nächstes Preset")}</option>
              <option value={JSON.stringify({ kind: "prev" })}>{t("Voriges Preset")}</option>
              {presets.map((n) => <option key={n} value={JSON.stringify({ kind: "preset", name: n })}>{t("Preset")}: {t(n)}</option>)}
            </optgroup>
          </select>
        </label>
        {learning
          ? <button onClick={cancelLearn}>{t("Abbrechen")}</button>
          : <button className="primary" disabled={!target || bindings.length >= MAX_BINDINGS} onClick={learn}>{t("Lernen")}</button>}
        {learning && (
          <span className="hint fx-learn">
            {target && isContinuousTarget(JSON.parse(target))
              ? t("Jetzt den MIDI-Regler drehen oder die Joystick-Achse bzw. das Pedal bewegen … (Esc bricht ab)")
              : t("Jetzt die Taste bzw. Tastenkombination drücken, den MIDI-Schalter betätigen oder die Gamepad-Taste drücken … (Esc bricht ab)")}
          </span>
        )}
        {!learning && note && <span className="hint">{note}</span>}
      </div>
      <p className="hint">
        {t("Joysticks und Gamepads werden erst nach dem ersten Tastendruck am Gerät erkannt – vor dem Lernen einmal eine Taste drücken.")}
        {" "}{t("Zuordnungen gelten für das Modul in der Kette; fehlt es nach einem Presetwechsel, ruht die Zuordnung, bis es wieder da ist.")}
      </p>
    </section>
  );
}
