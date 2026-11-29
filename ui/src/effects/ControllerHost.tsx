// Hört MIDI, Gamepads/Joysticks und Tastenkombinationen ab und führt die Zuordnungen aus – auf jeder Seite der App.
// Beim Lernen (Steuerungskarte auf der Effektseite) gehen die Eingänge stattdessen an das Lernen.

import { useEffect, useMemo, useRef, useState } from "react";
import { api } from "../api";
import { t } from "../i18n";
import type { UiSettings } from "../practice/settings";
import {
  ControlDispatcher, RESERVED_COMBOS, comboOf, learnFromMidi, learnFromPads, midiInput, padAxis, stepPreset,
  readBindings, type ControlAction, type ControlBinding, type ControlInput, type ControlSource, type PadState,
} from "./controls";
import { PRESETS, sameChain, userPresets, type EffectSlot } from "./effects";
import { allDevices, currentChain, loadEffects, setChain, setOn, setParam } from "./effectsStore";

// ---------- Lernen (gemeinsam mit der Steuerungskarte)

/** Ruhestellung der Gamepads erst einlesen (~0,25 s): die ersten Abfragen liefern teils noch alte Werte. */
const LEARN_SETTLE_MS = 250;
interface Learning { continuous: boolean; baseline: PadState[]; since: number; done: (s: ControlSource) => void }
let learning: Learning | null = null;
const learnListeners = new Set<(on: boolean) => void>();
const setLearning = (l: Learning | null) => {
  learning = l;
  learnListeners.forEach((fn) => fn(l !== null));
};

export function readPads(): PadState[] {
  const pads = typeof navigator !== "undefined" && navigator.getGamepads ? navigator.getGamepads() : [];
  return [...pads].filter((p): p is Gamepad => !!p && p.connected)
    .map((p) => ({ id: p.id, axes: [...p.axes], buttons: p.buttons.map((b) => b.value) }));
}

/** Nächste passende Eingabe als Quelle liefern (continuous: nur Regler/Achsen, für Reglerziele). */
export function startLearn(continuous: boolean, done: (s: ControlSource) => void) {
  setLearning({ continuous, baseline: readPads(), since: performance.now(), done: (s) => { setLearning(null); done(s); } });
}
export const cancelLearn = () => setLearning(null);

export function useLearning(): boolean {
  const [on, setOnState] = useState(learning !== null);
  useEffect(() => {
    learnListeners.add(setOnState);
    return () => void learnListeners.delete(setOnState);
  }, []);
  return on;
}

// ---------- Presets

export function presetNames(ui: UiSettings): string[] {
  return [...PRESETS.map((p) => p.name), ...Object.keys(userPresets(ui)).sort()];
}

function presetChain(ui: UiSettings, name: string): EffectSlot[] | undefined {
  return PRESETS.find((p) => p.name === name)?.chain ?? userPresets(ui)[name];
}

export function currentPreset(ui: UiSettings, chain: EffectSlot[]): string {
  return presetNames(ui).find((n) => sameChain(presetChain(ui, n)!, chain)) ?? "";
}

// ---------- Abhören

const isTyping = (el: EventTarget | null) =>
  el instanceof HTMLElement && (el.isContentEditable || ["INPUT", "TEXTAREA", "SELECT"].includes(el.tagName));

export function ControllerHost({ ui }: { ui: UiSettings }) {
  const bindings = useMemo(() => readBindings(ui), [ui]);
  const live = useRef({ ui, bindings });
  live.current = { ui, bindings };
  const dispatcher = useRef(new ControlDispatcher());
  const [toast, setToast] = useState("");
  const learnOn = useLearning();
  const usesPads = bindings.some((b) => b.source.kind === "axis" || b.source.kind === "button");

  useEffect(() => void loadEffects(), []);

  useEffect(() => {
    if (!toast) return;
    const id = window.setTimeout(() => setToast(""), 1800);
    return () => window.clearTimeout(id);
  }, [toast]);

  const perform = (a: ControlAction) => {
    const chain = currentChain();
    if (!chain) return;
    const { ui } = live.current;
    if (a.kind === "param") return setParam(a.slot, a.key, a.value);
    if (a.kind === "toggle") {
      const slot = chain.find((s) => s.id === a.slot);
      return slot && setOn(slot.id, !slot.on);
    }
    const name = a.kind === "preset" ? a.name : stepPreset(presetNames(ui), currentPreset(ui, chain), a.kind === "next" ? 1 : -1);
    const p = name ? presetChain(ui, name) : undefined;
    if (!name || !p) return;
    setChain(structuredClone(p), true);
    setToast(t("Preset: {name}", { name: t(name) }));
  };

  const run = (input: ControlInput) => {
    const chain = currentChain();
    if (!chain) return false;
    const actions = dispatcher.current.handle(input, live.current.bindings, chain, allDevices());
    actions.forEach(perform);
    return actions.length > 0;
  };

  // MIDI
  useEffect(() => api.onMidiIn((e) => {
    if (learning) {
      const s = learnFromMidi(e, learning.continuous);
      if (s) learning.done(s);
      return;
    }
    const input = midiInput(e);
    if (input) run(input);
  }), []);

  // Tastenkombinationen (nicht beim Tippen in Feldern; Alt+Enter bleibt Vollbild)
  useEffect(() => {
    const onKey = (e: KeyboardEvent) => {
      if (e.repeat) return;
      const combo = comboOf(e);
      if (learning) {
        e.preventDefault();
        e.stopPropagation();
        if (e.key === "Escape") return cancelLearn();
        if (combo && !learning.continuous && !RESERVED_COMBOS.has(combo)) learning.done({ kind: "key", combo });
        return;
      }
      if (!combo || RESERVED_COMBOS.has(combo) || isTyping(e.target)) return;
      if (run({ source: { kind: "key", combo }, value: 1 })) e.preventDefault();
    };
    window.addEventListener("keydown", onKey, true);
    return () => window.removeEventListener("keydown", onKey, true);
  }, []);

  // Gamepads/Joysticks: abfragen, solange etwas zugeordnet ist oder gelernt wird
  useEffect(() => {
    if (!usesPads && !learnOn) return;
    let frame = 0;
    const fed = new Map<string, number>(); // letzter weitergegebener Wert je Achse/Taste
    const tick = () => {
      frame = requestAnimationFrame(tick);
      const pads = readPads();
      if (learning) {
        if (performance.now() - learning.since < LEARN_SETTLE_MS) {
          learning.baseline = pads; // Einschwingen: nur die Ruhestellung lesen
          return;
        }
        const s = learnFromPads(learning.baseline, pads, learning.continuous);
        if (s) learning.done(s);
        else // neu erkannte Gamepads (erst nach dem ersten Tastendruck sichtbar): Ruhestellung = jetziger Stand
          for (const p of pads) if (!learning.baseline.some((b) => b.id === p.id)) learning.baseline.push(p);
        return;
      }
      const seen = new Set<string>();
      for (const b of live.current.bindings as ControlBinding[]) {
        const src = b.source;
        if (src.kind !== "axis" && src.kind !== "button") continue;
        const key = `${src.kind}|${src.pad}|${src.index}`;
        if (seen.has(key)) continue;
        seen.add(key);
        const pad = pads.find((p) => p.id === src.pad);
        if (!pad) continue;
        const value = src.kind === "axis" ? padAxis(pad, src.index) : (pad.buttons[src.index] ?? 0) > 0.5 ? 1 : 0;
        const before = fed.get(key);
        fed.set(key, value);
        if (before === undefined) {
          // Startstellung merken, ohne auszulösen (Pedal steht beim Verbinden irgendwo)
          dispatcher.current.prime(src, value, live.current.bindings);
          continue;
        }
        if (src.kind === "button") {
          if (value === 1 && before === 0) run({ source: src, value: 1 });
        } else if (Math.abs(value - before) >= 0.002 || (value !== before && (value === 0 || value === 1))) {
          run({ source: src, value });
        } else fed.set(key, before); // Rauschen: alten Wert behalten
      }
    };
    frame = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(frame);
  }, [usesPads, learnOn]);

  return toast ? <div className="fx-toast" role="status">{toast}</div> : null;
}
