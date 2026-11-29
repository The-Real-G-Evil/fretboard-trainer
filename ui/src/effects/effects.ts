// Effektkette des Mithörens: frei zusammenstellbare Module (Typ, Regler, Presets), wie im Kern (Effects.h).

import { api } from "../api";
import type { UiSettings } from "../practice/settings";
import { t, tKey } from "../i18n";

export type EffectType = "compressor" | "overdrive" | "distortion" | "fuzz" | "eq" | "chorus" | "delay" | "reverb"
  | "phaser" | "flanger" | "octaver" | "wah" | "feedback" | "circuit";

/** Ein Modul in der Kette; id bleibt beim Verschieben gleich (Delay- und Hallfahnen laufen weiter). */
export interface EffectSlot {
  id: string;
  device?: string; // Effektgerät, aus dem das Modul stammt (Name, Farbe, eigene Regler); fehlt = Grundmodul
  circuit?: string; // nur Typ „circuit“: Pedalschaltung, die der Kern bauteilgenau nachrechnet
  type: EffectType;
  on: boolean;
  params: Record<string, number>;
}

export interface EffectChain {
  chain: EffectSlot[];
}

export const MAX_SLOTS = 16;

export interface Knob {
  key: string;
  label: string;
  min: number;
  max: number;
  step: number;
  def: number;
  format: (v: number) => string;
}

export interface EffectKind {
  type: EffectType;
  name: string;
  hint: string;
  knobs: Knob[];
  internal?: boolean; // nur über Geräte erreichbar (nicht in der Bibliothek, nicht in Gerätedateien)
}

const db = (v: number) => `${v > 0 ? "+" : ""}${v.toFixed(v % 1 ? 1 : 0)} dB`;
const pct = (v: number) => `${Math.round(v * 100)} %`;
const ms = (v: number) => `${Math.round(v)} ms`;

const driveKnobs = (gain: number, tone: number, level: number): Knob[] => [
  { key: "gainDb", label: "Gain", min: 0, max: 40, step: 1, def: gain, format: db },
  { key: "tone", label: tKey("Ton|Klang"), min: 0, max: 1, step: 0.01, def: tone, format: pct },
  { key: "levelDb", label: tKey("Pegel"), min: -24, max: 6, step: 0.5, def: level, format: db },
  { key: "blend", label: tKey("Clean-Anteil"), min: 0, max: 1, step: 0.01, def: 0, format: pct },
];

/** Alle Modultypen (Bibliothek), Bereiche und Startwerte wie im Kern. */
export const KINDS: EffectKind[] = [
  { type: "compressor", name: tKey("Kompressor"), hint: tKey("Gleicht laute und leise Anschläge an, mehr Sustain."), knobs: [
    { key: "thresholdDb", label: tKey("Schwelle"), min: -60, max: 0, step: 1, def: -24, format: db },
    { key: "ratio", label: tKey("Verhältnis"), min: 1, max: 20, step: 0.5, def: 4, format: (v) => `${v}:1` },
    { key: "attackMs", label: "Attack", min: 0.1, max: 100, step: 0.1, def: 5, format: (v) => `${v.toFixed(1)} ms` },
    { key: "releaseMs", label: "Release", min: 10, max: 1000, step: 10, def: 150, format: ms },
    { key: "makeupDb", label: tKey("Aufholen"), min: 0, max: 24, step: 0.5, def: 6, format: db },
  ] },
  { type: "overdrive", name: "Overdrive", hint: tKey("Weiche Sättigung mit betonten Mitten; die Tiefen bleiben sauber. Clean-Anteil hält beim Bass die Tiefen."),
    knobs: driveKnobs(18, 0.5, -6) },
  { type: "distortion", name: "Distortion", hint: tKey("Kräftigere, asymmetrische Verzerrung; Klang von dunkel bis offen."),
    knobs: driveKnobs(26, 0.55, -10) },
  { type: "fuzz", name: "Fuzz", hint: tKey("Zwei harte Begrenzerstufen, viel Sustain; Klang mit Mittensenke."),
    knobs: driveKnobs(30, 0.5, -12) },
  { type: "eq", name: "Equalizer", hint: tKey("Bässe (100 Hz), Mitten (einstellbar), Höhen (3 kHz)."), knobs: [
    { key: "bassDb", label: tKey("Bässe"), min: -12, max: 12, step: 0.5, def: 0, format: db },
    { key: "midDb", label: tKey("Mitten"), min: -12, max: 12, step: 0.5, def: 0, format: db },
    { key: "midHz", label: tKey("Mitten-Frequenz"), min: 200, max: 4000, step: 10, def: 800, format: (v) => `${Math.round(v)} Hz` },
    { key: "trebleDb", label: tKey("Höhen"), min: -12, max: 12, step: 0.5, def: 0, format: db },
  ] },
  { type: "chorus", name: "Chorus", hint: tKey("Schwebung und Stereobreite."), knobs: [
    { key: "rateHz", label: "Tempo", min: 0.1, max: 5, step: 0.1, def: 0.8, format: (v) => `${v.toFixed(1)} Hz` },
    { key: "depthMs", label: tKey("Tiefe"), min: 0, max: 10, step: 0.1, def: 3, format: (v) => `${v.toFixed(1)} ms` },
    { key: "mix", label: tKey("Anteil|Mix"), min: 0, max: 1, step: 0.01, def: 0.5, format: pct },
  ] },
  { type: "delay", name: "Delay", hint: tKey("Echo; klingt nach dem Ausschalten aus."), knobs: [
    { key: "timeMs", label: tKey("Zeit"), min: 20, max: 2000, step: 5, def: 350, format: ms },
    { key: "feedback", label: tKey("Wiederholungen"), min: 0, max: 0.95, step: 0.01, def: 0.35, format: pct },
    { key: "mix", label: tKey("Anteil|Mix"), min: 0, max: 1, step: 0.01, def: 0.3, format: pct },
  ] },
  { type: "reverb", name: tKey("Hall"), hint: tKey("Raum; klingt nach dem Ausschalten aus."), knobs: [
    { key: "size", label: tKey("Raumgröße"), min: 0, max: 1, step: 0.01, def: 0.6, format: pct },
    { key: "damping", label: tKey("Dämpfung"), min: 0, max: 1, step: 0.01, def: 0.4, format: pct },
    { key: "mix", label: tKey("Anteil|Mix"), min: 0, max: 1, step: 0.01, def: 0.25, format: pct },
  ] },
  { type: "phaser", name: "Phaser", hint: tKey("Wandernde Auslöschungen im Klangbild – schwebend bis wirbelnd."), knobs: [
    { key: "rateHz", label: "Tempo", min: 0.05, max: 5, step: 0.05, def: 0.5, format: (v) => `${v.toFixed(2)} Hz` },
    { key: "depth", label: tKey("Tiefe"), min: 0, max: 1, step: 0.01, def: 0.7, format: pct },
    { key: "feedback", label: tKey("Rückkopplung"), min: 0, max: 0.9, step: 0.01, def: 0.4, format: pct },
    { key: "mix", label: tKey("Anteil|Mix"), min: 0, max: 1, step: 0.01, def: 0.5, format: pct },
  ] },
  { type: "flanger", name: "Flanger", hint: tKey("Düsenjet-Effekt durch eine sehr kurze, schwankende Verzögerung."), knobs: [
    { key: "rateHz", label: "Tempo", min: 0.05, max: 5, step: 0.05, def: 0.25, format: (v) => `${v.toFixed(2)} Hz` },
    { key: "depthMs", label: tKey("Tiefe"), min: 0, max: 5, step: 0.05, def: 2, format: (v) => `${v.toFixed(2)} ms` },
    { key: "delayMs", label: tKey("Verzögerung"), min: 0.2, max: 10, step: 0.05, def: 1, format: (v) => `${v.toFixed(2)} ms` },
    { key: "feedback", label: tKey("Rückkopplung"), min: -0.95, max: 0.95, step: 0.01, def: 0.5, format: pct },
    { key: "mix", label: tKey("Anteil|Mix"), min: 0, max: 1, step: 0.01, def: 0.5, format: pct },
  ] },
  { type: "octaver", name: "Octaver", hint: tKey("Fügt eine und zwei Oktaven tiefer (und eine höher) hinzu – einstimmig spielen."), knobs: [
    { key: "dry", label: tKey("Original"), min: 0, max: 1, step: 0.01, def: 1, format: pct },
    { key: "down1", label: tKey("1 Oktave tiefer"), min: 0, max: 1, step: 0.01, def: 0.7, format: pct },
    { key: "down2", label: tKey("2 Oktaven tiefer"), min: 0, max: 1, step: 0.01, def: 0, format: pct },
    { key: "up", label: tKey("1 Oktave höher"), min: 0, max: 1, step: 0.01, def: 0, format: pct },
    { key: "tone", label: tKey("Ton|Klang"), min: 0, max: 1, step: 0.01, def: 0.5, format: pct },
  ] },
  { type: "wah", name: "Wah-Wah", hint: tKey("Resonanter Filter: Pedalstellung von Hand oder mit „Auto“ nach der Anschlagstärke."), knobs: [
    { key: "position", label: tKey("Pedal"), min: 0, max: 1, step: 0.01, def: 0.5, format: pct },
    { key: "resonance", label: tKey("Resonanz"), min: 0.5, max: 10, step: 0.1, def: 4, format: (v) => v.toFixed(1) },
    { key: "auto", label: "Auto", min: 0, max: 1, step: 0.01, def: 0, format: pct },
    { key: "sensitivity", label: tKey("Empfindlichkeit"), min: 0, max: 1, step: 0.01, def: 0.5, format: pct },
    { key: "levelDb", label: tKey("Pegel"), min: -12, max: 12, step: 0.5, def: 0, format: db },
  ] },
  { type: "feedback", name: "Feedback",
    hint: tKey("Rückkopplung zwischen Lautsprecher und Saite: Klingt der Ton ab, schwingt sich ein Oberton auf und hält. Abdämpfen beendet es."),
    knobs: [
      { key: "distanceM", label: tKey("Abstand"), min: 0.2, max: 5, step: 0.1, def: 1, format: (v) => `${v.toFixed(1)} m` },
      { key: "amount", label: tKey("Stärke"), min: 0, max: 1, step: 0.01, def: 0.7, format: pct },
      { key: "harmonic", label: tKey("Oberton"), min: 1, max: 4, step: 1, def: 2,
        format: (v) => t([tKey("Grundton"), tKey("Oktave"), tKey("Oktave + Quinte"), tKey("2 Oktaven")][Math.round(v) - 1] ?? "") },
      { key: "bloomS", label: tKey("Einsatz"), min: 0.1, max: 5, step: 0.1, def: 1.2, format: (v) => `${v.toFixed(1)} s` },
      { key: "tone", label: tKey("Ton|Klang"), min: 0, max: 1, step: 0.01, def: 0.4, format: pct },
    ] },
  { type: "circuit", name: tKey("Pedalschaltung"), hint: tKey("Bauteilgenau nachgerechnete Pedalschaltung."), internal: true,
    knobs: [
      ...Array.from({ length: 12 }, (_, i) => i + 1).map((n): Knob => ({ key: `p${n}`, label: `Poti ${n}`, min: 0, max: 1, step: 0.01, def: 0.5, format: pct })),
      { key: "levelDb", label: tKey("Pegel"), min: -24, max: 12, step: 0.5, def: 0, format: db },
    ] },
];

export const kindOf = (type: EffectType) => KINDS.find((k) => k.type === type) ?? KINDS[0];

/** Neues Modul mit Startwerten; id eindeutig in der Kette. */
export function newSlot(type: EffectType, chain: EffectSlot[], on = true, params: Record<string, number> = {}): EffectSlot {
  let n = 1;
  while (chain.some((s) => s.id === `${type}-${n}`)) n++;
  const defaults = Object.fromEntries(kindOf(type).knobs.map((k) => [k.key, k.def]));
  return { id: `${type}-${n}`, type, on, params: { ...defaults, ...params } };
}

/** Kette aus beliebigen Daten: unbekannte Module weg, fehlende Werte ergänzt, Werte begrenzt, höchstens 16. */
export function normalizeChain(raw: unknown): EffectSlot[] {
  const list = raw && typeof raw === "object" && Array.isArray((raw as EffectChain).chain) ? (raw as EffectChain).chain : null;
  // ohne „chain“: altes Format (auch teilweise, z. B. alte eigene Presets) bzw. Startkette
  if (!list) return raw && typeof raw === "object" ? chainFromLegacy(raw as LegacyParams) : defaultChain();
  const out: EffectSlot[] = [];
  for (const s of list) {
    const kind = KINDS.find((k) => k.type === s?.type);
    if (!kind || typeof s.id !== "string" || !s.id || out.some((x) => x.id === s.id) || out.length >= MAX_SLOTS) continue;
    const params = Object.fromEntries(kind.knobs.map((k) => {
      const v = Number(s.params?.[k.key]);
      return [k.key, Number.isFinite(v) ? Math.min(k.max, Math.max(k.min, v)) : k.def];
    }));
    const device = typeof s.device === "string" && /^[\w.:-]{1,80}$/.test(s.device) ? { device: s.device } : {};
    const circuit = kind.type === "circuit" && typeof s.circuit === "string" && /^[a-z0-9-]{1,40}$/.test(s.circuit) ? { circuit: s.circuit } : {};
    out.push({ id: s.id, ...device, ...circuit, type: kind.type, on: s.on === true, params });
  }
  return out;
}

/** Startkette: die sechs klassischen Module, alle aus. */
export function defaultChain(): EffectSlot[] {
  const chain: EffectSlot[] = [];
  for (const t of ["compressor", "overdrive", "eq", "chorus", "delay", "reverb"] as EffectType[]) chain.push(newSlot(t, chain, false));
  return chain;
}

/** Altes Format (feste Kette bis 00.00.05): für eigene Presets. */
type LegacyParams = Partial<Record<string, number | boolean>>;
function chainFromLegacy(p: LegacyParams): EffectSlot[] {
  const n = (k: string, d: number) => (typeof p[k] === "number" ? (p[k] as number) : d);
  const driveType: EffectType = p.driveMode === 1 ? "distortion" : p.driveMode === 2 ? "fuzz" : "overdrive";
  const chain: EffectSlot[] = [];
  const add = (type: EffectType, on: unknown, params: Record<string, number>) => chain.push(newSlot(type, chain, on === true, params));
  add("compressor", p.compressorOn, { thresholdDb: n("compThresholdDb", -24), ratio: n("compRatio", 4), attackMs: n("compAttackMs", 5),
    releaseMs: n("compReleaseMs", 150), makeupDb: n("compMakeupDb", 6) });
  add(driveType, p.driveOn, { gainDb: n("driveDb", 18), tone: n("driveTone", 0.5), levelDb: n("driveLevelDb", -6), blend: n("driveBlend", 0) });
  add("eq", p.eqOn, { bassDb: n("eqBassDb", 0), midDb: n("eqMidDb", 0), midHz: n("eqMidHz", 800), trebleDb: n("eqTrebleDb", 0) });
  add("chorus", p.chorusOn, { rateHz: n("chorusRateHz", 0.8), depthMs: n("chorusDepthMs", 3), mix: n("chorusMix", 0.5) });
  add("delay", p.delayOn, { timeMs: n("delayMs", 350), feedback: n("delayFeedback", 0.35), mix: n("delayMix", 0.3) });
  add("reverb", p.reverbOn, { size: n("reverbSize", 0.6), damping: n("reverbDamping", 0.4), mix: n("reverbMix", 0.25) });
  return normalizeChain({ chain });
}

/** Eingebaute Presets: nur die benutzten Module, in Signalreihenfolge. */
const build = (...slots: [EffectType, Record<string, number>?][]): EffectSlot[] => {
  const chain: EffectSlot[] = [];
  for (const [type, params] of slots) chain.push(newSlot(type, chain, true, params));
  return chain;
};

export const PRESETS: { name: string; chain: EffectSlot[] }[] = [
  { name: tKey("Trocken"), chain: [] },
  { name: tKey("Clean mit Hall"), chain: build(["compressor", { thresholdDb: -28, ratio: 3, makeupDb: 5 }], ["reverb", { size: 0.5, mix: 0.2 }]) },
  { name: "Crunch", chain: build(["overdrive", { gainDb: 14, tone: 0.55, levelDb: -4 }], ["eq", { midDb: 2, midHz: 900 }],
    ["reverb", { size: 0.35, mix: 0.15 }]) },
  { name: "Lead", chain: build(["compressor", { thresholdDb: -30, ratio: 4, makeupDb: 6 }], ["distortion", { gainDb: 28, tone: 0.6, levelDb: -10 }],
    ["eq", { midDb: 3, midHz: 1000 }], ["delay", { timeMs: 380, feedback: 0.3, mix: 0.22 }], ["reverb", { size: 0.45, mix: 0.18 }]) },
  { name: "Ambient", chain: build(["chorus", { rateHz: 0.5, depthMs: 4, mix: 0.5 }], ["delay", { timeMs: 450, feedback: 0.45, mix: 0.35 }],
    ["reverb", { size: 0.85, damping: 0.3, mix: 0.4 }]) },
  { name: "Bass clean", chain: build(["compressor", { thresholdDb: -24, ratio: 4, makeupDb: 6 }],
    ["eq", { bassDb: 3, midDb: -2, midHz: 500, trebleDb: -1 }]) },
  { name: "Bass Drive", chain: build(["compressor", { thresholdDb: -24, ratio: 4, makeupDb: 4 }],
    ["overdrive", { gainDb: 16, tone: 0.45, levelDb: -6, blend: 0.5 }]) },
];

/** Gleiche Kette (Typen, Reihenfolge, An/Aus, Werte) – zum Erkennen des aktiven Presets. */
export const sameChain = (a: EffectSlot[], b: EffectSlot[]) =>
  a.length === b.length && a.every((s, i) => s.type === b[i].type && s.device === b[i].device && s.circuit === b[i].circuit && s.on === b[i].on
    && kindOf(s.type).knobs.every((k) => Math.abs(s.params[k.key] - b[i].params[k.key]) < 1e-4));

/** Eigene Presets: Name -> Kette (Oberflächen-Einstellung „effects.presets“; alte Presets werden umgesetzt). */
export function userPresets(ui: UiSettings): Record<string, EffectSlot[]> {
  const raw = ui["effects.presets"];
  if (!raw || typeof raw !== "object") return {};
  return Object.fromEntries(Object.entries(raw as Record<string, unknown>).map(([name, p]) => [name, normalizeChain(p)]));
}

export function saveUserPresets(ui: UiSettings, presets: Record<string, EffectSlot[]>): UiSettings {
  const stored = Object.fromEntries(Object.entries(presets).map(([n, chain]) => [n, { chain }]));
  api.setUiSetting("effects.presets", stored);
  return { ...ui, "effects.presets": stored };
}
