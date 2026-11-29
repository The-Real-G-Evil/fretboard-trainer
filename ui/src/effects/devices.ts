// Effektgeräte: ein Klangmodell (Grundmodul) mit eigenem Namen, eigener Farbe und eigenen Reglern.
// Eingebaute Geräte stehen hier; eigene liegen als JSON-Dateien im Ordner Dokumente/Fretboard Trainer/Effektgeraete
// (Format: EFFEKTGERAETE.md).

import { t, tKey } from "../i18n";
import { KINDS, kindOf, newSlot, type EffectSlot, type EffectType, type Knob } from "./effects";

/** Regler eines Geräts: Bereich und Startwert innerhalb des Modells, Beschriftung wie auf dem Gerät (nicht übersetzt). */
export type DeviceControl = Knob;

export interface EffectDevice {
  id: string; // „builtin:…“ bzw. „user:…“
  name: string;
  description: string;
  color: string;
  model: EffectType;
  circuit?: string; // Pedalschaltung (Modell „circuit“), vom Kern bauteilgenau nachgerechnet
  category?: PedalCategory; // Gruppe in der Bibliothek (nur Pedalschaltungen)
  controls: DeviceControl[]; // sichtbare Regler (Teilmenge des Modells, eigene Bereiche)
  fixed: Record<string, number>; // verdeckte Regler mit festem Wert
  author?: string;
  builtin: boolean;
}

export type PedalCategory = "booster" | "overdrive" | "distortion" | "fuzz" | "wah" | "modulation" | "dynamics" | "echo";
export const PEDAL_CATEGORIES: [PedalCategory, string][] = [
  ["booster", "Booster"], ["overdrive", "Overdrive"], ["distortion", "Distortion"], ["fuzz", "Fuzz"], ["wah", "Wah"],
  ["modulation", "Modulation"], ["dynamics", "Dynamik"], ["echo", "Delay & Hall"],
];

/** Kategorien im Menü „Effekt hinzufügen“: die der Pedalschaltungen und „Weitere“ für den Rest. */
export type MenuCategory = PedalCategory | "other";
export const MENU_CATEGORIES: [MenuCategory, string][] = [...PEDAL_CATEGORIES, ["other", "Weitere"]];

/** Kategorie eines Modelltyps (für Grundmodule und Geräte, die keine Pedalschaltung sind). */
export function categoryOfModel(type: EffectType): MenuCategory {
  switch (type) {
    case "overdrive": return "overdrive";
    case "distortion": return "distortion";
    case "fuzz": return "fuzz";
    case "wah": return "wah";
    case "compressor": return "dynamics";
    case "chorus": case "phaser": case "flanger": return "modulation";
    case "delay": case "reverb": return "echo";
    default: return "other";
  }
}

/** Kategorie eines Geräts im Menü. */
export const categoryOfDevice = (d: EffectDevice): MenuCategory =>
  d.circuit ? d.category ?? "other" : categoryOfModel(d.model);

export interface DeviceFile {
  file: string;
  manifest?: unknown;
  error?: string;
}

const COLOR = /^#[0-9a-fA-F]{6}$/;
const ID = /^[a-z0-9][a-z0-9-]{0,47}$/;
const text = (v: unknown, max: number) => (typeof v === "string" && v.trim() ? v.trim().slice(0, max) : undefined);

/** Gerätedatei lesen und prüfen; Fehler einzelner Regler landen in problems. */
export function readDevice(file: DeviceFile): { device?: EffectDevice; problems: string[] } {
  const problems: string[] = [];
  if (file.error || !file.manifest || typeof file.manifest !== "object")
    return { problems: [file.error ?? t("keine Gerätedatei")] };
  const m = file.manifest as Record<string, unknown>;
  const model = KINDS.find((k) => k.type === m.model && !k.internal);
  if (!model) return { problems: [t("unbekanntes Klangmodell „{model}“", { model: String(m.model ?? "") })] };
  const id = text(m.id, 48) ?? file.file.replace(/\.json$/i, "").toLowerCase().replace(/[^a-z0-9-]+/g, "-");
  if (!ID.test(id)) return { problems: [t("ungültige Kennung „{id}“ (Kleinbuchstaben, Ziffern, Bindestrich)", { id })] };
  const name = text(m.name, 40);
  if (!name) return { problems: [t("Name fehlt")] };

  const controls: DeviceControl[] = [];
  for (const [i, c] of (Array.isArray(m.controls) ? m.controls : []).entries()) {
    const knob = c && typeof c === "object" ? model.knobs.find((k) => k.key === (c as Record<string, unknown>).param) : undefined;
    if (!knob) {
      problems.push(t("Regler {n}: unbekannter Parameter", { n: i + 1 }));
      continue;
    }
    if (controls.some((x) => x.key === knob.key)) continue;
    const cc = c as Record<string, unknown>;
    const num = (v: unknown, d: number) => (typeof v === "number" && Number.isFinite(v) ? Math.min(knob.max, Math.max(knob.min, v)) : d);
    const min = num(cc.min, knob.min);
    const max = Math.max(min, num(cc.max, knob.max));
    controls.push({ ...knob, label: text(cc.label, 24) ?? t(knob.label), min, max, def: Math.min(max, Math.max(min, num(cc.default, knob.def))) });
  }
  const fixedRaw = m.fixed && typeof m.fixed === "object" ? (m.fixed as Record<string, unknown>) : {};
  const fixed: Record<string, number> = {};
  for (const knob of model.knobs) {
    if (controls.some((c) => c.key === knob.key)) continue;
    const v = fixedRaw[knob.key];
    fixed[knob.key] = typeof v === "number" && Number.isFinite(v) ? Math.min(knob.max, Math.max(knob.min, v)) : knob.def;
  }
  if (controls.length === 0) problems.push(t("keine Regler – das Gerät hat nur feste Werte"));
  return {
    device: {
      id: `user:${id}`, name, description: text(m.description, 400) ?? "", color: COLOR.test(String(m.color)) ? String(m.color) : "#8a8f98",
      model: model.type, controls, fixed, author: text(m.author, 60), builtin: false,
    },
    problems,
  };
}

/** Modul für die Kette: Werte aus den Startwerten der Regler und den festen Werten. */
export function deviceSlot(device: EffectDevice, chain: EffectSlot[]): EffectSlot {
  const params = { ...device.fixed, ...Object.fromEntries(device.controls.map((c) => [c.key, c.def])) };
  return { ...newSlot(device.model, chain, true, params), device: device.id, ...(device.circuit ? { circuit: device.circuit } : {}) };
}

// ---------- Eingebaute Geräte (eigene Namen; „angelehnt an“ beschreibt nur die Klangrichtung)

type Ctl = [param: string, label: string, def: number, min?: number, max?: number];
function builtin(id: string, name: string, description: string, color: string, model: EffectType,
  controls: Ctl[], fixed: Record<string, number> = {}): EffectDevice {
  const kind = kindOf(model);
  const ctl = controls.map(([param, label, def, min, max]): DeviceControl => {
    const k = kind.knobs.find((x) => x.key === param)!;
    return { ...k, label, def, min: min ?? k.min, max: max ?? k.max };
  });
  const rest = Object.fromEntries(kind.knobs.filter((k) => !controls.some(([p]) => p === k.key)).map((k) => [k.key, fixed[k.key] ?? k.def]));
  return { id: `builtin:${id}`, name, description, color, model, controls: ctl, fixed: rest, builtin: true };
}

/** Pedalschaltung: Regler sind die Potis der Schaltung (p1, p2, … in der Reihenfolge auf dem Gerät). */
function pedal(id: string, name: string, description: string, color: string, circuit: string, controls: Ctl[],
  category: PedalCategory): EffectDevice {
  return { ...builtin(id, name, description, color, "circuit", controls), circuit, category };
}

export const BUILTIN_DEVICES: EffectDevice[] = [
  builtin("gruener-mittenschieber", tKey("Grüner Mittenschieber"),
    tKey("Angelehnt an die grünen Overdrive-Pedale der späten 70er: betonte Mitten, die Tiefen bleiben sauber. Klassisch vor einem leicht angezerrten Verstärker."),
    "#2f9e5b", "overdrive", [["gainDb", "Drive", 14, 0, 30], ["tone", "Tone", 0.5], ["levelDb", "Level", -4]], { blend: 0 }),
  builtin("schwarze-saege", tKey("Schwarze Säge"),
    tKey("Angelehnt an die schwarzen Distortion-Pedale der 80er: kräftig, rau, mit einem Filter von dunkel bis offen."),
    "#5a5f69", "distortion", [["gainDb", "Distortion", 28], ["tone", "Filter", 0.45], ["levelDb", "Volume", -10]], { blend: 0 }),
  builtin("grosser-fuzzball", tKey("Großer Fuzzball"),
    tKey("Angelehnt an die großen Fuzz-Kisten der 70er: dicker Sustain, Klangregelung mit Mittensenke."),
    "#b8462e", "fuzz", [["gainDb", "Sustain", 32, 10, 40], ["tone", "Tone", 0.5], ["levelDb", "Volume", -12]], { blend: 0 }),
  builtin("bass-druckmacher", tKey("Bass-Druckmacher"),
    tKey("Overdrive für Bass: Clean-Anteil hält das Fundament, die Verzerrung bringt Biss."),
    "#6b4fbb", "overdrive", [["gainDb", "Drive", 16, 0, 30], ["blend", "Blend", 0.5], ["levelDb", "Level", -6]], { tone: 0.45 }),
  builtin("bass-unterbau", tKey("Bass-Unterbau"),
    tKey("Octaver für Bass: eine und zwei Oktaven tiefer. Einzelne Töne spielen, keine Akkorde."),
    "#2c5d8f", "octaver", [["dry", "Direct", 1], ["down1", "Oct 1", 0.7], ["down2", "Oct 2", 0], ["tone", "Tone", 0.4]], { up: 0 }),
  builtin("weinender-fuss", tKey("Weinender Fuß"),
    tKey("Klassisches Wah-Pedal: Pedalstellung von Hand (später auch per MIDI oder Joystick)."),
    "#6b6e76", "wah", [["position", "Pedal", 0.5], ["resonance", "Q", 4, 1, 8]], { auto: 0, sensitivity: 0.5, levelDb: 0 }),
  builtin("huellkurven-quak", tKey("Hüllkurven-Quak"),
    tKey("Auto-Wah: das Filter öffnet sich mit dem Anschlag – funkig für Bass und Gitarre."),
    "#d9a21b", "wah", [["sensitivity", "Sens", 0.5], ["resonance", "Q", 5, 1, 9], ["position", "Range", 0.1, 0, 0.6]], { auto: 1, levelDb: 0 }),
  builtin("duesenjet", tKey("Düsenjet"),
    tKey("Flanger mit kräftiger Rückkopplung für den typischen Düsenjet-Klang."),
    "#7d8b99", "flanger", [["rateHz", "Rate", 0.2], ["depthMs", "Depth", 2.5], ["feedback", "Regen", 0.7], ["mix", "Mix", 0.5]], { delayMs: 1 }),
  builtin("orange-wirbel", tKey("Oranger Wirbel"),
    tKey("Angelehnt an die kleinen Phaser mit einem einzigen Regler: nur das Tempo, der Rest ist fest eingestellt."),
    "#e5761b", "phaser", [["rateHz", "Speed", 0.6, 0.05, 4]], { depth: 0.75, feedback: 0.35, mix: 0.5 }),
  builtin("studio-sustainer", tKey("Studio-Sustainer"),
    tKey("Kompressor mit zwei Reglern: Sustain und Pegel; Verhältnis und Zeiten sind passend voreingestellt."),
    "#4a90a8", "compressor", [["thresholdDb", "Sustain", -28, -50, -5], ["makeupDb", "Level", 8]], { ratio: 4, attackMs: 8, releaseMs: 200 }),
  builtin("bandecho", tKey("Bandecho"),
    tKey("Warmes Echo mit gedämpften Wiederholungen, wie von einer Bandmaschine."),
    "#8a6b3f", "delay", [["timeMs", "Time", 330, 80, 900], ["feedback", "Repeats", 0.4], ["mix", "Mix", 0.3]]),

  // Bauteilgenau nachgerechnete Schaltungen (Netzlisten im Kern: src/audio/CircuitLibrary.cpp)
  pedal("mittenbuckel-od", tKey("Mittenbuckel-Overdrive"),
    tKey("Bauteilgenau nachgerechnet: Operationsverstärker mit Dioden in der Gegenkopplung, betonte Mitten um 720 Hz, weiche asymmetrische Begrenzung."),
    "#3d8f5a", "od-mitte", [["p1", "Drive", 0.5], ["p2", "Tone", 0.5], ["p3", "Level", 0.5]], "overdrive"),
  pedal("filter-distortion", tKey("Filter-Distortion"),
    tKey("Bauteilgenau nachgerechnet: langsamer Operationsverstärker mit sehr viel Verstärkung, Siliziumdioden gegen Masse, Filter von offen bis dunkel."),
    "#3c3f45", "dist-filter", [["p1", "Distortion", 0.5], ["p2", "Filter", 0.3], ["p3", "Volume", 0.6]], "distortion"),
  pedal("germanium-fuzz", tKey("Germanium-Fuzz"),
    tKey("Bauteilgenau nachgerechnet: zwei Germaniumtransistoren mit Rückkopplung – rund, asymmetrisch, mit dem typischen Aufreißen beim Anschlag."),
    "#b9bdc4", "fuzz-ge", [["p1", "Fuzz", 1], ["p2", "Volume", 0.7]], "fuzz"),
  pedal("plus-zerre", tKey("Plus-Zerre"),
    tKey("Ein Operationsverstärker mit viel Verstärkung, danach Siliziumdioden gegen Masse: rau und direkt."),
    "#e0c13a", "plus-250", [["p1", "Gain", 0.5], ["p2", "Level", 0.5]], "overdrive"),
  pedal("plus-zerre-grau", tKey("Plus-Zerre grau"),
    tKey("Wie die Plus-Zerre, mit Tiefpass am Eingang und weicherem Höhenverlauf."),
    "#8d9299", "plus-250g", [["p1", "Gain", 0.5], ["p2", "Level", 0.5]], "overdrive"),
  pedal("plus-zerre-308", tKey("Plus-Zerre 308"),
    tKey("Wie die Plus-Zerre mit dem langsamen LM308: körniger, mit weniger Höhen."),
    "#c9a227", "plus-308", [["p1", "Gain", 0.5], ["p2", "Level", 0.5]], "overdrive"),
  pedal("goldene-endstufe", tKey("Goldene Endstufe"),
    tKey("Zwei kleine Leistungsverstärker hintereinander: dreckig, laut, ohne Klangregelung."),
    "#d4a017", "lm386-gold", [["p1", "Output", 0.5]], "overdrive"),
  pedal("zweistufen-blues", tKey("Zweistufen-Blues"),
    tKey("Zwei Verstärkerstufen, die zweite mit Dioden in der Gegenkopplung: transparenter Crunch."),
    "#2f6db5", "bb-breaker", [["p1", "Gain", 0.5], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "overdrive"),
  pedal("leuchtdioden-crunch", tKey("Leuchtdioden-Crunch"),
    tKey("Zwei Verstärkerstufen, rote Leuchtdioden als Begrenzer: offen, viel Lautstärke-Reserve."),
    "#c0392b", "crunch", [["p1", "Gain", 0.5], ["p2", "Tone", 0.5], ["p3", "Presence", 0.5], ["p4", "Volume", 0.5]], "overdrive"),
  pedal("bass-hoehen-vorstufe", tKey("Bass-Höhen-Vorstufe"),
    tKey("Vorstufe mit Dioden-Clipping und aktiver Bass-/Höhenregelung – vom Booster bis zum Overdrive."),
    "#2c3e50", "bb-preamp", [["p1", "Gain", 0.4], ["p2", "Bass", 0.5], ["p3", "Treble", 0.5], ["p4", "Volume", 0.5]], "overdrive"),
  pedal("kapellenton", tKey("Kapellenton"),
    tKey("Ein Transistor, zwei Emitter-Netzwerke und Germaniumdioden: warm und weich."),
    "#3a5fa8", "chapel", [["p1", "Nature", 0.5], ["p2", "Structure", 0.5], ["p3", "Volume", 0.5]], "overdrive"),
  pedal("kurbler", tKey("Kurbler"),
    tKey("Ein Transistor, asymmetrische Germaniumdioden, nur ein Regler: simpel und kratzig."),
    "#b08d3c", "cranker", [["p1", "Gain", 0.5]], "overdrive"),
  pedal("mittenregler-zerre", tKey("Mittenregler-Zerre"),
    tKey("Zwei Verstärkerstufen, Dioden gegen Masse und eine Klangregelung mit Mitten wie am Röhrenverstärker."),
    "#3b3b3b", "guv", [["p1", "Gain", 0.5], ["p2", "Treble", 0.5], ["p3", "Mids", 0.5], ["p4", "Bass", 0.5], ["p5", "Volume", 0.5]], "overdrive"),
  pedal("ein-transistor-antrieb", tKey("Ein-Transistor-Antrieb"),
    tKey("Eine einzige Transistorstufe: der Klassiker unter den Selbstbau-Boostern, leicht angezerrt."),
    "#7f8c8d", "mdrive", [["p1", "Gain", 0.5], ["p2", "Output", 0.5]], "overdrive"),
  pedal("dreistufen-jfet", tKey("Dreistufen-JFET"),
    tKey("Drei Feldeffekttransistor-Stufen wie ein Röhren-Vorverstärker: britischer Crunch."),
    "#d8c8a0", "plexi", [["p1", "Gain", 0.5], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "overdrive"),
  pedal("strahl", tKey("Strahl"),
    tKey("Operationsverstärker mit Dioden und Gain in der Gegenkopplung, getrennte Bass- und Höhenregler."),
    "#e67e22", "ray", [["p3", "Gain", 0.5], ["p1", "Bass", 0.5], ["p2", "Treble", 0.5], ["p4", "Volume", 0.5]], "overdrive"),
  pedal("katze", tKey("Katze"),
    tKey("Zwei Verstärkerstufen ohne Dioden: die Operationsverstärker selbst begrenzen – hart und laut."),
    "#6c3483", "cat", [["p1", "Gain", 0.5], ["p2", "Volume", 0.5]], "distortion"),
  pedal("braunauge", tKey("Braunauge"),
    tKey("Fünf Stufen mit Leuchtdioden- und Diodenbegrenzung, Tight-Filter: hohe Verzerrung mit festem Bass."),
    "#6e4b2a", "browneye", [["p1", "Gain", 0.5], ["p2", "Treble", 0.5], ["p3", "Bass", 0.5], ["p4", "Tight", 0.5], ["p5", "Pressure", 0.5], ["p6", "Volume", 0.5]], "distortion"),
  pedal("sustain-turm-amerika", tKey("Sustain-Turm Amerika"),
    tKey("Vier Transistorstufen mit Dioden-Clipping und Tone-Regler (Variante Amerika): straff und mittig."),
    "#9b2c2c", "muff-american", [["p1", "Sustain", 0.6], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("sustain-turm-gruen", tKey("Sustain-Turm Grün"),
    tKey("Vier Transistorstufen mit Dioden-Clipping und Tone-Regler (Variante Grün): dunkel und dick."),
    "#2e7d32", "muff-green", [["p1", "Sustain", 0.6], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("sustain-turm-widder", tKey("Sustain-Turm Widder"),
    tKey("Vier Transistorstufen mit Dioden-Clipping und Tone-Regler (Variante Widder): rau mit viel Sustain."),
    "#8e44ad", "muff-ramshead", [["p1", "Sustain", 0.6], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("sustain-turm-dreieck", tKey("Sustain-Turm Dreieck"),
    tKey("Vier Transistorstufen mit Dioden-Clipping und Tone-Regler (Variante Dreieck): offen und lebendig."),
    "#2471a3", "muff-triangle", [["p1", "Sustain", 0.6], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("sustain-turm-v3", tKey("Sustain-Turm V3"),
    tKey("Vier Transistorstufen mit Dioden-Clipping und Tone-Regler (Variante V3): glatt und kraftvoll."),
    "#b03a2e", "muff-v3", [["p1", "Sustain", 0.6], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("sustain-turm-violett", tKey("Sustain-Turm Violett"),
    tKey("Vier Transistorstufen mit Dioden-Clipping und Tone-Regler (Variante Violett): weich mit vollen Tiefen."),
    "#7d3c98", "muff-violet", [["p1", "Sustain", 0.6], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("silizium-gesicht", tKey("Silizium-Gesicht"),
    tKey("Zwei Siliziumtransistoren mit Rückkopplung: der runde Fuzz-Klassiker, heller und bissiger als Germanium."),
    "#c0392b", "face-si", [["p1", "Fuzz", 1.0], ["p2", "Volume", 0.6]], "fuzz"),
  pedal("germanium-gesicht-69", tKey("Germanium-Gesicht 69"),
    tKey("Germanium-Fuzz mit Bias- und Contour-Regler: vom satten Sustain bis zum spuckenden Zerfall."),
    "#2c7a7b", "face-69", [["p1", "Fuzz", 1.0], ["p2", "Volume", 0.6], ["p3", "Bias", 0.3], ["p4", "Contour", 0.3]], "fuzz"),
  pedal("leichtes-fuzz", tKey("Leichtes Fuzz"),
    tKey("Ein Silizium- und ein Germaniumtransistor, nur ein Volume-Regler: einfach und kräftig."),
    "#7f8c8d", "easy", [["p1", "Volume", 0.6]], "fuzz"),
  pedal("bieger-zwei", tKey("Bieger II"),
    tKey("Drei Germaniumtransistoren: der rau-singende Fuzz der 60er mit viel Sustain."),
    "#95a5a6", "bender-2", [["p1", "Attack", 0.8], ["p2", "Volume", 0.6]], "fuzz"),
  pedal("bieger-drei", tKey("Bieger III"),
    tKey("Germanium-Darlington, Diodenbegrenzung und Tone-Regler: fetter und kontrollierter."),
    "#bdc3c7", "bender-3", [["p1", "Gain", 0.7], ["p2", "Tone", 0.5], ["p3", "Volume", 0.6]], "fuzz"),
  pedal("chef-fuzz", tKey("Chef-Fuzz"),
    tKey("Zwei Transistoren mit Diodenbegrenzung gegen Masse: kratzig, kompakt, mit kräftigem Anschlag."),
    "#d35400", "boss-fuzz", [["p1", "Attack", 0.7], ["p2", "Volume", 0.6]], "fuzz"),
  pedal("rechteckwelle", tKey("Rechteckwelle"),
    tKey("Bipolar- und JFET-Stufe mit Germaniumdioden: zerrt bis zur Rechteckwelle, Balance blendet die Begrenzung."),
    "#16a085", "square", [["p1", "Distortion", 0.5], ["p2", "Balance", 0.6]], "fuzz"),
  pedal("fabrik", tKey("Fabrik"),
    tKey("Germanium-Fuzz mit fünf Reglern: Versorgung, Drive, Kompression, Gate und Lautstärke – vom Brummen bis zum Abreißen."),
    "#8e6e53", "factory", [["p1", "Stab", 0.5], ["p2", "Drive", 0.5], ["p3", "Comp", 0.5], ["p4", "Gate", 0.3], ["p5", "Vol", 0.6]], "fuzz"),
  pedal("fuchs-oktave", tKey("Fuchs-Oktave"),
    tKey("Fuzz mit Oktave nach oben durch Gleichrichtung: hoch und glockig, am besten am Hals gespielt."),
    "#e74c3c", "foxx", [["p1", "Sustain", 0.7], ["p2", "Tone", 0.5], ["p3", "Volume", 0.6]], "fuzz"),
  pedal("durcheinander", tKey("Durcheinander"),
    tKey("Oktav-Fuzz mit Texture-Regler und Mischung mit dem Original: verdreht und schmatzend."),
    "#6c5ce7", "scrambler", [["p1", "Texture", 0.5], ["p2", "Balance", 0.6], ["p3", "Volume", 0.6]], "fuzz"),
  pedal("lineal", tKey("Lineal"),
    tKey("Ein Transistor, sauber und linear: hebt den Pegel, ohne den Klang zu verändern."),
    "#3498db", "lineal", [["p1", "Output", 0.5]], "booster"),
  pedal("vogel", tKey("Vogel"),
    tKey("Höhenbooster mit einem Transistor: schneidet die Tiefen ab und hebt die Höhen."),
    "#f1c40f", "birdie", [["p1", "Output", 0.5]], "booster"),
  pedal("kontrolle", tKey("Kontrolle"),
    tKey("Zwei OPV-Stufen; Fat blendet von neutral bis zur kräftigen Tiefenanhebung."),
    "#34495e", "control", [["p1", "Fat", 0.5]], "booster"),
  pedal("schwert", tKey("Schwert"),
    tKey("Zwei JFET-Stufen an 18 V: viel Lautstärke-Reserve, warm und offen."),
    "#2c3e50", "katana", [["p1", "Output", 0.5]], "booster"),
  pedal("mai", tKey("Mai"),
    tKey("Ein Transistor mit Höhenfilter am Eingang: leicht mittiger Höhenbooster."),
    "#27ae60", "may", [["p1", "Volume", 0.5]], "booster"),
  pedal("ehrenkreuz", tKey("Ehrenkreuz"),
    tKey("OPV-Booster mit bis zu 22-facher Verstärkung: sauber bis leicht angezerrt."),
    "#c0392b", "mc4", [["p1", "Gain", 0.5]], "booster"),
  pedal("maulwurf", tKey("Maulwurf"),
    tKey("Ein Transistor mit gedämpften Höhen: hebt vor allem die Tiefen – für Bass."),
    "#6e4b2a", "molie", [["p1", "Output", 0.5]], "booster"),
  pedal("reichweite", tKey("Reichweite"),
    tKey("Germanium-Höhenbooster der 60er: ein Transistor, 3,3 nF am Eingang, glasige Höhen."),
    "#bfa34b", "range", [["p1", "Volume", 0.7]], "booster"),
  pedal("feldplatte", tKey("Feldplatte"),
    tKey("MOSFET-Booster mit Gain über den Source-Bypass: weich und röhrenähnlich."),
    "#5d6d7e", "mos", [["p1", "Gain", 0.5]], "booster"),
  pedal("harter-brocken", tKey("Harter Brocken"),
    tKey("MOSFET-Stufe mit Volume als Source-Widerstand: kräftiger Booster mit Biss."),
    "#1b2631", "hardone", [["p1", "Volume", 0.5]], "booster"),
  pedal("puffer", tKey("Puffer"),
    tKey("JFET-Puffer: entkoppelt das Instrument von langen Kabeln, der Klang bleibt."),
    "#aab7b8", "buffer", [["levelDb", "Level", 0]], "booster"),
  pedal("plus-zerre-v2", tKey("Plus-Zerre v2"),
    tKey("Die Plus-Zerre in der zweiten Fassung: etwas mehr Bass und offener."),
    "#f4d03f", "plus-v2", [["p1", "Gain", 0.5], ["p2", "Level", 0.5]], "distortion"),
  pedal("schwarzkasten", tKey("Schwarzkasten"),
    tKey("Transistor-Vorstufe, OPV, Dioden und Tone-Blende: der orange Distortion-Klassiker."),
    "#e67e22", "ds-one", [["p1", "Dist", 0.5], ["p2", "Tone", 0.5], ["p3", "Volume", 0.5]], "distortion"),
  pedal("elektra", tKey("Elektra"),
    tKey("Ein Transistor, zwei Siliziumdioden gegen Masse: einfacher, roher Verzerrer."),
    "#a93226", "electra", [["p1", "Volume", 0.5]], "distortion"),
  pedal("lius", tKey("Lius"),
    tKey("Ein Transistor mit Gain im Emitter und Dioden gegen Masse: kompakt und knackig."),
    "#1abc9c", "lius", [["p1", "Gain", 0.5], ["p2", "Volume", 0.5]], "distortion"),
  pedal("rossverzerrer", tKey("Rossverzerrer"),
    tKey("OPV mit Germaniumdioden gegen Masse: weicher als die Plus-Zerre, mit runder Begrenzung."),
    "#7b241c", "ross-dist", [["p1", "Gain", 0.5], ["p2", "Volume", 0.5]], "distortion"),
  pedal("maximalverzerrer", tKey("Maximalverzerrer"),
    tKey("Transistor-Vorstufe und Leistungsverstärker LM386 mit Drei-Band-Klangregelung (vereinfacht nachgebaut)."),
    "#922b21", "distmax", [["p1", "Gain", 0.5], ["p2", "High", 0.5], ["p3", "Low", 0.5], ["p4", "Mid", 0.5], ["p5", "Volume", 0.5]], "distortion"),
  pedal("gelassenheit", tKey("Gelassenheit"),
    tKey("OPV mit MOSFETs als Begrenzer und Voice-Regler: dynamisch, nah am Röhrenverstärker."),
    "#d4ac0d", "zen", [["p3", "Gain", 0.5], ["p1", "Voice", 0.5], ["p2", "Tone", 0.5], ["p4", "Volume", 0.5]], "overdrive"),
  pedal("lama", tKey("Lama"),
    tKey("Zwei ungepufferte CMOS-Inverter als Verstärker: weich komprimiert, röhrenähnlich."),
    "#d7bde2", "llama", [["p1", "Gain", 0.5], ["p2", "Volume", 0.5]], "overdrive"),
  pedal("klagendes-wah", tKey("Klagendes Wah"),
    tKey("Wah-Pedal mit echter Spule, bauteilgenau: Pedal per Hand, MIDI oder Joystick."),
    "#1c1c1c", "wah-cry", [["p1", "Pedal", 0.5]], "wah"),
  pedal("singendes-wah", tKey("Singendes Wah"),
    tKey("Der zweite Wah-Klassiker: ohne Eingangspuffer, etwas andere Werte, schmalerer Bereich."),
    "#4a235a", "wah-vox", [["p1", "Pedal", 0.5]], "wah"),
  pedal("kleiner-kreisel", tKey("Kleiner Kreisel"),
    tKey("Zwei JFET-Allpassstufen mit eigenem LFO: der sanfte, schwebende Phaser mit nur einem Regler."),
    "#e67e22", "phase-2", [["p1", "Speed", 0.4]], "modulation"),
  pedal("grosser-kreisel", tKey("Großer Kreisel"),
    tKey("Vier JFET-Allpassstufen mit Rückkopplung: kräftiger, singender Phaser mit Tiefe-Regler."),
    "#d35400", "phase-4", [["p1", "Rate", 0.4], ["p2", "Depth", 0.5]], "modulation"),
  pedal("schutzengel", tKey("Schutzengel"),
    tKey("Chorus mit Echo-Chip bei kürzester Verzögerung: das Signal schwebt und verdoppelt sich."),
    "#85c1e9", "chorus-angel", [["p1", "Speed", 0.4], ["p2", "Depth", 0.5]], "modulation"),
  pedal("wellengang", tKey("Wellengang"),
    tKey("Tremolo mit Lichtschranke aus LED und Fotowiderstand: Wellenform von weich bis hart, Symmetrie und Pausen einstellbar."),
    "#1f618d", "trem-wave", [["p1", "Speed", 0.5], ["p2", "Depth", 0.8], ["p3", "Smooth", 0.5], ["p4", "Symmetry", 0.5], ["p5", "Space", 0.5]], "modulation"),
  pedal("zitterkasten", tKey("Zitterkasten"),
    tKey("Einfaches Transistor-Tremolo der 60er: der Verstärker zerrt früh, das Zittern ist ruppig."),
    "#a04000", "trem-kay", [["p1", "Speed", 0.5]], "modulation"),
  pedal("pulsschlag", tKey("Pulsschlag"),
    tKey("Tremolo mit Transistor-Multivibrator: pulsierend, mit Rate, Tiefe und Lautstärke."),
    "#c0392b", "trem-puls", [["p1", "Rate", 0.5], ["p2", "Depth", 0.6], ["p3", "Volume", 0.5]], "modulation"),
  pedal("dynamo", tKey("Dynamo"),
    tKey("Kompressor mit Steilheitsverstärker (OTA): der klassische, knackige Sustain mit Sensitivity und Output."),
    "#e74c3c", "comp-dyna", [["p1", "Sensitivity", 0.5], ["p2", "Output", 0.5]], "dynamics"),
  pedal("pressluft", tKey("Pressluft"),
    tKey("Wie der Dynamo, mit gefilterter Versorgung und anderem Eingang: etwas runder."),
    "#7f8c8d", "comp-ross", [["p1", "Sensitivity", 0.5], ["p2", "Output", 0.5]], "dynamics"),
  pedal("sparpresse", tKey("Sparpresse"),
    tKey("Kompressor mit Lichtschranke in der Gegenkopplung: weich, langsam und natürlich (Bass-Bestückung)."),
    "#f4d03f", "comp-cheap", [["p1", "Sustain", 0.5], ["p2", "Volume", 0.5]], "dynamics"),
  pedal("zwinge", tKey("Zwinge"),
    tKey("JFET-Kompressor mit Germaniumdiode: drückt erst bei kräftigem Anschlag, leise Töne bleiben unverändert."),
    "#566573", "comp-squeeze", [["p1", "Volume", 0.5]], "dynamics"),
  pedal("daumenschraube", tKey("Daumenschraube"),
    tKey("Kompressor mit OTA und Spitzengleichrichter: Threshold, Ratio, Attack, Release und Level einzeln einstellbar."),
    "#2e4053", "comp-engineer", [["p1", "Threshold", 0.5], ["p2", "Ratio", 0.7], ["p3", "Attack", 0.3], ["p4", "Release", 0.5], ["p5", "Level", 0.5]], "dynamics"),
  pedal("tuersteher", tKey("Türsteher"),
    tKey("Noisegate: schließt bei Stille, öffnet beim Anschlag, Haltezeit etwa 0,15 s."),
    "#17202a", "noisegate", [["p1", "Threshold", 0.3]], "dynamics"),
  pedal("blauecho", tKey("Blauecho"),
    tKey("Echo mit Echo-Chip: 60 bis 630 ms, Feedback und Mix – je länger, desto dunkler."),
    "#2874a6", "delay-blue", [["p1", "Delay", 0.4], ["p2", "Feedback", 0.4], ["p3", "Mix", 0.5]], "echo"),
  pedal("bandschleife", tKey("Bandschleife"),
    tKey("Echo mit Echo-Chip und dunkleren Filtern: klingt nach Band, mit Repeat, Level und Tone."),
    "#a9cce3", "delay-faux", [["p1", "Delay", 0.4], ["p2", "Repeat", 0.4], ["p3", "Level", 0.5], ["p4", "Tone", 0.5]], "echo"),
  pedal("hallraum", tKey("Hallraum"),
    tKey("Hall mit eingebautem Hallmodul: Decay und Mix."),
    "#5dade2", "reverb-3", [["p1", "Decay", 0.5], ["p2", "Mix", 0.4]], "echo"),
];

/** Gerät eines Moduls (eingebaut oder eigenes), sonst undefined (Grundmodul oder Gerät nicht mehr vorhanden). */
export const deviceOf = (slot: EffectSlot, devices: EffectDevice[]) =>
  slot.device ? devices.find((d) => d.id === slot.device) : undefined;
