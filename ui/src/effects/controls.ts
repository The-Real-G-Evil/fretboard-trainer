// Steuerung der Effekte von außen: MIDI-Regler, -Noten und -Programmwechsel, Joystick-/Gamepad-Achsen und -Tasten,
// Tastenkombinationen. Eine Zuordnung verbindet eine Quelle mit einem Ziel (Regler, An/Aus, Preset, nächstes/voriges).
// Gespeichert in der Oberflächen-Einstellung „effects.controls“. Reine Funktionen; das Abhören steckt in ControllerHost.

import { api } from "../api";
import type { UiSettings } from "../practice/settings";
import { deviceOf, type EffectDevice } from "./devices";
import { kindOf, type EffectSlot, type Knob } from "./effects";

export type ControlSource =
  | { kind: "midi"; type: "cc" | "note" | "pc"; channel: number; number: number }
  | { kind: "axis"; pad: string; index: number }
  | { kind: "button"; pad: string; index: number }
  | { kind: "key"; combo: string };

export type ControlTarget =
  | { kind: "param"; slot: string; key: string }
  | { kind: "toggle"; slot: string }
  | { kind: "preset"; name: string }
  | { kind: "next" }
  | { kind: "prev" };

export interface ControlBinding {
  id: string;
  source: ControlSource;
  target: ControlTarget;
  invert?: boolean; // nur stufenlose Quellen auf Regler: Anschlag vertauscht (z. B. Pedal andersherum)
}

export const MAX_BINDINGS = 64;
const KEY = "effects.controls";

/** Stufenlose Quelle (Regler, Achse) – nur diese können einen Regler stellen. */
export const isContinuous = (s: ControlSource) => s.kind === "axis" || (s.kind === "midi" && s.type === "cc");
export const isContinuousTarget = (t: ControlTarget) => t.kind === "param";

const str = (v: unknown, max = 120) => (typeof v === "string" && v.length > 0 ? v.slice(0, max) : undefined);
const int = (v: unknown, lo: number, hi: number) =>
  typeof v === "number" && Number.isInteger(v) && v >= lo && v <= hi ? v : undefined;

function readSource(raw: any): ControlSource | undefined {
  if (!raw || typeof raw !== "object") return undefined;
  if (raw.kind === "midi" && ["cc", "note", "pc"].includes(raw.type)) {
    const channel = int(raw.channel, 1, 16), number = int(raw.number, 0, 127);
    return channel !== undefined && number !== undefined ? { kind: "midi", type: raw.type, channel, number } : undefined;
  }
  if (raw.kind === "axis" || raw.kind === "button") {
    const pad = str(raw.pad, 200), index = int(raw.index, 0, 63);
    return pad !== undefined && index !== undefined ? { kind: raw.kind, pad, index } : undefined;
  }
  if (raw.kind === "key") {
    const combo = str(raw.combo, 40);
    return combo ? { kind: "key", combo } : undefined;
  }
  return undefined;
}

function readTarget(raw: any): ControlTarget | undefined {
  if (!raw || typeof raw !== "object") return undefined;
  if (raw.kind === "param") {
    const slot = str(raw.slot, 60), key = str(raw.key, 40);
    return slot && key ? { kind: "param", slot, key } : undefined;
  }
  if (raw.kind === "toggle") {
    const slot = str(raw.slot, 60);
    return slot ? { kind: "toggle", slot } : undefined;
  }
  if (raw.kind === "preset") {
    const name = str(raw.name, 60);
    return name ? { kind: "preset", name } : undefined;
  }
  if (raw.kind === "next" || raw.kind === "prev") return { kind: raw.kind };
  return undefined;
}

/** Zuordnungen aus den Einstellungen (Unbrauchbares fällt weg). */
export function readBindings(ui: UiSettings): ControlBinding[] {
  const raw = ui[KEY];
  if (!Array.isArray(raw)) return [];
  const out: ControlBinding[] = [];
  for (const b of raw.slice(0, MAX_BINDINGS)) {
    const source = readSource(b?.source), target = readTarget(b?.target);
    if (!source || !target || (isContinuousTarget(target) && !isContinuous(source))) continue;
    const id = str(b.id, 40) ?? `c${out.length + 1}`;
    out.push({ id: out.some((x) => x.id === id) ? `${id}-${out.length}` : id, source, target, ...(b.invert === true ? { invert: true } : {}) });
  }
  return out;
}

export function saveBindings(ui: UiSettings, bindings: ControlBinding[]): UiSettings {
  const stored = bindings.slice(0, MAX_BINDINGS);
  void api.setUiSetting(KEY, stored);
  return { ...ui, [KEY]: stored };
}

export function newBindingId(bindings: ControlBinding[]): string {
  let n = bindings.length + 1;
  while (bindings.some((b) => b.id === `c${n}`)) n++;
  return `c${n}`;
}

export const sameSource = (a: ControlSource, b: ControlSource) => JSON.stringify(a) === JSON.stringify(b);

// ---------- Eingänge auswerten

/** Ein Eingangswert: Quelle und Wert 0 … 1 (Achse: −1 … 1 umgerechnet; Taste, Note, Programmwechsel: 1). */
export interface ControlInput { source: ControlSource; value: number }

export const axisValue = (raw: number) => Math.min(1, Math.max(0, (raw + 1) / 2));
export const midiValue = (v: number) => Math.min(1, Math.max(0, v / 127));

/** Regler, den ein Ziel stellt: Bereich des Geräts (falls das Modul aus einem Gerät stammt) bzw. des Modells. */
export function knobFor(target: ControlTarget, chain: EffectSlot[], devices: EffectDevice[]): { slot: EffectSlot; knob: Knob } | undefined {
  if (target.kind !== "param") return undefined;
  const slot = chain.find((s) => s.id === target.slot);
  if (!slot) return undefined;
  const knob = deviceOf(slot, devices)?.controls.find((c) => c.key === target.key)
    ?? kindOf(slot.type).knobs.find((k) => k.key === target.key);
  return knob ? { slot, knob } : undefined;
}

/** 0 … 1 auf den Reglerbereich (auf die Schrittweite gerundet). */
export function scaleToKnob(value: number, knob: Knob, invert = false): number {
  const v = invert ? 1 - value : value;
  const raw = knob.min + (knob.max - knob.min) * Math.min(1, Math.max(0, v));
  const stepped = knob.step > 0 ? knob.min + Math.round((raw - knob.min) / knob.step) * knob.step : raw;
  return Math.min(knob.max, Math.max(knob.min, Number(stepped.toFixed(6))));
}

/** Was eine Zuordnung mit einem Eingang tun soll. */
export type ControlAction =
  | { kind: "param"; slot: string; key: string; value: number }
  | { kind: "toggle"; slot: string }
  | { kind: "preset"; name: string }
  | { kind: "next" }
  | { kind: "prev" };

/** Merkt sich je Zuordnung den letzten Wert: stufenlose Quellen lösen Schalter erst beim Überschreiten der Mitte aus
    (Fußschalter am MIDI-Regler, Pedal ganz durchtreten); gleiche Werte werden nicht wiederholt. */
export class ControlDispatcher {
  private last = new Map<string, number>();

  handle(input: ControlInput, bindings: ControlBinding[], chain: EffectSlot[], devices: EffectDevice[]): ControlAction[] {
    const actions: ControlAction[] = [];
    for (const b of bindings) {
      if (!sameSource(b.source, input.source)) continue;
      const before = this.last.get(b.id);
      this.last.set(b.id, input.value);
      const t = b.target;
      if (t.kind === "param") {
        const hit = knobFor(t, chain, devices);
        if (!hit || (before !== undefined && Math.abs(before - input.value) < 1e-4)) continue;
        actions.push({ kind: "param", slot: t.slot, key: t.key, value: scaleToKnob(input.value, hit.knob, b.invert) });
        continue;
      }
      // Schalter: Tasten und Noten lösen immer aus, stufenlose Quellen beim Überschreiten der Mitte nach oben
      if (isContinuous(b.source) && !(input.value >= 0.5 && (before ?? 0) < 0.5)) continue;
      if (t.kind === "toggle" && !chain.some((s) => s.id === t.slot)) continue;
      actions.push(t);
    }
    return actions;
  }

  /** Startwert (z. B. Pedalstellung beim Verbinden), ohne auszulösen. */
  prime(source: ControlSource, value: number, bindings: ControlBinding[]) {
    for (const b of bindings) if (sameSource(b.source, source) && !this.last.has(b.id)) this.last.set(b.id, value);
  }
}

/** Nächstes bzw. voriges Preset in der Liste; ist die Kette kein Preset, beginnt „nächstes“ vorn und „voriges“ hinten. */
export function stepPreset(names: string[], current: string, delta: 1 | -1): string | undefined {
  if (names.length === 0) return undefined;
  const i = names.indexOf(current);
  if (i < 0) return delta > 0 ? names[0] : names[names.length - 1];
  return names[(i + delta + names.length) % names.length];
}

// ---------- Tastenkombinationen

const MODIFIERS = new Set(["Control", "Alt", "Shift", "Meta", "AltGraph", "CapsLock", "NumLock", "ScrollLock", "Fn", "OS"]);

/** Tastenkombination als Text („Strg+Umschalt+1“ wird als „Ctrl+Shift+1“ gespeichert); null bei reinen
    Sondertasten. */
export function comboOf(e: { key: string; code?: string; ctrlKey: boolean; altKey: boolean; shiftKey: boolean; metaKey: boolean }): string | null {
  if (MODIFIERS.has(e.key) || e.key === "Dead" || e.key === "Unidentified") return null;
  // Ziffern und Buchstaben nach Tastenposition (Umschalt+1 bleibt „1“ statt „!“)
  let key = e.key === " " ? "Space" : e.key.length === 1 ? e.key.toUpperCase() : e.key;
  const m = e.code?.match(/^(?:Digit|Numpad)(\d)$|^Key([A-Z])$/);
  if (m) key = (e.code!.startsWith("Numpad") ? "Num" : "") + (m[1] ?? m[2]);
  const parts = [e.ctrlKey && "Ctrl", e.altKey && "Alt", e.shiftKey && "Shift", e.metaKey && "Meta", key].filter(Boolean);
  return parts.join("+");
}

/** Kombinationen, die die App selbst braucht (nicht zuordnen). */
export const RESERVED_COMBOS = new Set(["Alt+Enter", "Escape", "Tab", "Shift+Tab", "Enter", "Space"]);

// ---------- Lernen

/** Achsen und Tasten eines Gamepads (aus navigator.getGamepads()). */
export interface PadState { id: string; axes: readonly number[]; buttons: readonly number[] }

/** Mindestbewegung einer Achse beim Lernen (Achse -1 … 1, also ein Viertel des Wegs); analoge Tasten 0 … 1. */
export const LEARN_AXIS_MOVE = 0.5;
export const LEARN_BUTTON_MOVE = 0.3;

/** Lernen am Gamepad: erste Achse, die sich deutlich (> LEARN_AXIS_MOVE) von ihrer Ruhestellung entfernt hat, bzw.
    erste neu gedrückte Taste. Achsen nur, wenn ein Regler gelernt wird. Achsen von Gamepads ohne Ruhestellung (eben
    erst aufgetaucht) zählen noch nicht – sonst gälte eine Achse, die in Ruhe z. B. auf -1 steht, sofort als bewegt;
    Tasten dagegen schon (ein Gamepad wird oft erst durch den ersten Tastendruck sichtbar). */
export function learnFromPads(baseline: PadState[], now: PadState[], continuous: boolean): ControlSource | null {
  for (const pad of now) {
    const base = baseline.find((b) => b.id === pad.id);
    if (continuous) {
      if (!base) continue;
      for (let i = 0; i < pad.axes.length && i < base.axes.length; i++)
        if (Math.abs(pad.axes[i] - base.axes[i]) > LEARN_AXIS_MOVE) return { kind: "axis", pad: pad.id, index: i };
      // analoge Schultertasten (Abzug) gehen auch als Regler
      for (let i = 0; i < pad.buttons.length && i < base.buttons.length; i++)
        if (pad.buttons[i] - base.buttons[i] > LEARN_BUTTON_MOVE && pad.buttons[i] < 0.95) return { kind: "axis", pad: pad.id, index: 32 + i };
    } else {
      for (let i = 0; i < pad.buttons.length; i++)
        if (pad.buttons[i] > 0.5 && (base?.buttons[i] ?? 0) <= 0.5) return { kind: "button", pad: pad.id, index: i };
    }
  }
  return null;
}

/** Wert einer Achsen-Quelle (Index ab 32 = analoge Taste 0 … 1). */
export const padAxis = (pad: PadState, index: number) =>
  index >= 32 ? Math.min(1, Math.max(0, pad.buttons[index - 32] ?? 0)) : axisValue(pad.axes[index] ?? 0);

/** Lernen über MIDI: Regler (CC) für alles, Noten und Programmwechsel nur für Schalter. */
export function learnFromMidi(e: { type: "cc" | "note" | "pc"; channel: number; number: number; value: number }, continuous: boolean): ControlSource | null {
  if (continuous && e.type !== "cc") return null;
  if (e.type === "note" && e.value === 0) return null; // Note an mit Anschlag 0 = Note aus
  return { kind: "midi", type: e.type, channel: e.channel, number: e.number };
}

/** Eingangswert einer MIDI-Nachricht. */
export const midiInput = (e: { type: "cc" | "note" | "pc"; channel: number; number: number; value: number }): ControlInput | null =>
  e.type === "note" && e.value === 0 ? null
    : { source: { kind: "midi", type: e.type, channel: e.channel, number: e.number }, value: e.type === "cc" ? midiValue(e.value) : 1 };

/** Gamepad-Name ohne Hersteller-/Produktnummern. */
export const padName = (id: string) => id.replace(/\s*\((?:STANDARD GAMEPAD\s*)?Vendor:[^)]*\)\s*/i, " ").replace(/\s+/g, " ").trim() || id;
