import { describe, expect, it } from "vitest";
import {
  ControlDispatcher, comboOf, learnFromMidi, learnFromPads, midiInput, padAxis, padName, readBindings, scaleToKnob,
  stepPreset, type ControlBinding,
} from "./controls";
import { BUILTIN_DEVICES, deviceSlot } from "./devices";
import { kindOf, newSlot } from "./effects";

const wah = newSlot("wah", []);
const drive = newSlot("overdrive", [wah]);
const chain = [wah, drive];
const cc = (number: number, channel = 1) => ({ kind: "midi" as const, type: "cc" as const, channel, number });

describe("Zuordnungen lesen", () => {
  it("verwirft Unbrauchbares und Regler an Schaltern", () => {
    const ui = { "effects.controls": [
      { id: "a", source: cc(11), target: { kind: "param", slot: wah.id, key: "position" } },
      { id: "b", source: { kind: "key", combo: "Ctrl+1" }, target: { kind: "param", slot: wah.id, key: "position" } }, // Taste kann keinen Regler stellen
      { id: "c", source: { kind: "midi", type: "cc", channel: 17, number: 1 }, target: { kind: "next" } }, // Kanal ungültig
      { id: "d", source: { kind: "button", pad: "Pad", index: 0 }, target: { kind: "toggle", slot: drive.id } },
      { id: "d", source: { kind: "key", combo: "F2" }, target: { kind: "prev" }, invert: "ja" },
      "Unsinn",
    ] };
    const b = readBindings(ui);
    expect(b.map((x) => x.target.kind)).toEqual(["param", "toggle", "prev"]);
    expect(new Set(b.map((x) => x.id)).size).toBe(3);
    expect(b[2].invert).toBeUndefined();
    expect(readBindings({})).toEqual([]);
  });
});

describe("Regler stellen", () => {
  const knob = kindOf("wah").knobs[0];
  it("bildet 0 … 1 auf den Bereich ab, auf Schritte gerundet", () => {
    expect(scaleToKnob(0, knob)).toBe(knob.min);
    expect(scaleToKnob(1, knob)).toBe(knob.max);
    expect(scaleToKnob(1, knob, true)).toBe(knob.min);
    const gain = kindOf("overdrive").knobs.find((k) => k.key === "gainDb")!;
    expect(scaleToKnob(0.51, gain)).toBe(20); // Schritt 1 dB
  });

  it("nimmt bei Geräten deren Reglerbereich", () => {
    const device = BUILTIN_DEVICES.find((d) => d.controls.some((c) => c.min > kindOf(d.model).knobs.find((k) => k.key === c.key)!.min
      || c.max < kindOf(d.model).knobs.find((k) => k.key === c.key)!.max));
    expect(device).toBeTruthy();
    const slot = deviceSlot(device!, []);
    const control = device!.controls.find((c) => c.min > kindOf(device!.model).knobs.find((k) => k.key === c.key)!.min
      || c.max < kindOf(device!.model).knobs.find((k) => k.key === c.key)!.max)!;
    const d = new ControlDispatcher();
    const b: ControlBinding[] = [{ id: "x", source: cc(7), target: { kind: "param", slot: slot.id, key: control.key } }];
    const [a] = d.handle({ source: cc(7), value: 1 }, b, [slot], BUILTIN_DEVICES);
    expect(a).toEqual({ kind: "param", slot: slot.id, key: control.key, value: control.max });
  });
});

describe("Auslösen", () => {
  const bindings: ControlBinding[] = [
    { id: "pedal", source: cc(11), target: { kind: "param", slot: wah.id, key: "position" } },
    { id: "fs", source: cc(64), target: { kind: "toggle", slot: drive.id } },
    { id: "next", source: { kind: "key", combo: "Ctrl+Right" }, target: { kind: "next" } },
    { id: "gone", source: { kind: "key", combo: "F9" }, target: { kind: "toggle", slot: "fehlt-1" } },
  ];

  it("Regler folgen dem Wert, gleiche Werte nicht doppelt, anderer Kanal zählt nicht", () => {
    const d = new ControlDispatcher();
    expect(d.handle({ source: cc(11), value: 0.5 }, bindings, chain, [])).toHaveLength(1);
    expect(d.handle({ source: cc(11), value: 0.5 }, bindings, chain, [])).toHaveLength(0);
    expect(d.handle({ source: cc(11, 2), value: 0.7 }, bindings, chain, [])).toHaveLength(0);
  });

  it("stufenlose Quelle schaltet nur beim Überschreiten der Mitte nach oben (Fußschalter 127/0)", () => {
    const d = new ControlDispatcher();
    const fs = (v: number) => d.handle({ source: cc(64), value: v }, bindings, chain, []).length;
    expect([fs(1), fs(1), fs(0), fs(0.3), fs(0.9)]).toEqual([1, 0, 0, 0, 1]);
  });

  it("Startstellung merken, ohne auszulösen", () => {
    const d = new ControlDispatcher();
    d.prime(cc(64), 1, bindings);
    expect(d.handle({ source: cc(64), value: 1 }, bindings, chain, [])).toHaveLength(0);
  });

  it("Tasten lösen jedes Mal aus; fehlendes Modul ruht", () => {
    const d = new ControlDispatcher();
    const key = (combo: string) => d.handle({ source: { kind: "key", combo }, value: 1 }, bindings, chain, []);
    expect(key("Ctrl+Right")).toEqual([{ kind: "next" }]);
    expect(key("Ctrl+Right")).toEqual([{ kind: "next" }]);
    expect(key("F9")).toEqual([]);
  });

  it("nächstes/voriges Preset läuft im Kreis", () => {
    const names = ["A", "B", "C"];
    expect(stepPreset(names, "C", 1)).toBe("A");
    expect(stepPreset(names, "A", -1)).toBe("C");
    expect(stepPreset(names, "", 1)).toBe("A");
    expect(stepPreset(names, "", -1)).toBe("C");
    expect(stepPreset([], "", 1)).toBeUndefined();
  });
});

describe("Tastenkombinationen", () => {
  const ev = (key: string, code: string, mods: Partial<Record<"ctrlKey" | "altKey" | "shiftKey" | "metaKey", boolean>> = {}) =>
    ({ key, code, ctrlKey: false, altKey: false, shiftKey: false, metaKey: false, ...mods });
  it("Tastenposition statt Zeichen, feste Reihenfolge der Umschalttasten", () => {
    expect(comboOf(ev("!", "Digit1", { shiftKey: true, ctrlKey: true }))).toBe("Ctrl+Shift+1");
    expect(comboOf(ev("a", "KeyA"))).toBe("A");
    expect(comboOf(ev("1", "Numpad1"))).toBe("Num1");
    expect(comboOf(ev("ArrowRight", "ArrowRight", { altKey: true }))).toBe("Alt+ArrowRight");
    expect(comboOf(ev(" ", "Space"))).toBe("Space");
    expect(comboOf(ev("Control", "ControlLeft", { ctrlKey: true }))).toBeNull();
  });
});

describe("Lernen", () => {
  it("MIDI: Regler für alles, Noten und Programme nur für Schalter", () => {
    expect(learnFromMidi({ type: "cc", channel: 3, number: 11, value: 40 }, true)).toEqual(cc(11, 3));
    expect(learnFromMidi({ type: "note", channel: 1, number: 60, value: 90 }, true)).toBeNull();
    expect(learnFromMidi({ type: "note", channel: 1, number: 60, value: 90 }, false)).toEqual({ kind: "midi", type: "note", channel: 1, number: 60 });
    expect(learnFromMidi({ type: "note", channel: 1, number: 60, value: 0 }, false)).toBeNull();
    expect(midiInput({ type: "cc", channel: 1, number: 1, value: 127 })?.value).toBe(1);
    expect(midiInput({ type: "pc", channel: 1, number: 4, value: 127 })?.value).toBe(1);
  });

  it("Gamepad: deutlich bewegte Achse bzw. neu gedrückte Taste", () => {
    const base = [{ id: "Pad", axes: [0, 0.05, -1], buttons: [0, 1] }];
    expect(learnFromPads(base, [{ id: "Pad", axes: [0.1, 0.1, -1], buttons: [0, 1] }], true)).toBeNull(); // Zittern
    expect(learnFromPads(base, [{ id: "Pad", axes: [0, 0.05, -0.2], buttons: [0, 1] }], true)).toEqual({ kind: "axis", pad: "Pad", index: 2 });
    expect(learnFromPads(base, [{ id: "Pad", axes: [0, 0, -1], buttons: [0, 1] }], false)).toBeNull(); // Taste 1 war schon gedrückt
    expect(learnFromPads(base, [{ id: "Pad", axes: [0, 0, -1], buttons: [1, 1] }], false)).toEqual({ kind: "button", pad: "Pad", index: 0 });
    expect(learnFromPads(base, [{ id: "Pad", axes: [0, 0, -1], buttons: [0.6, 1] }], true)).toEqual({ kind: "axis", pad: "Pad", index: 32 });
  });

  it("Gamepad: Achse erst nach deutlicher Bewegung, nicht wegen ihrer Ruhestellung", () => {
    const base = [{ id: "Pad", axes: [0, -1], buttons: [0] }];
    // knapp unter der Schwelle (0,4 von 2): noch nicht
    expect(learnFromPads(base, [{ id: "Pad", axes: [0.4, -1], buttons: [0] }], true)).toBeNull();
    expect(learnFromPads(base, [{ id: "Pad", axes: [0.6, -1], buttons: [0] }], true)).toEqual({ kind: "axis", pad: "Pad", index: 0 });
    // neu aufgetauchter Joystick, dessen Achse in Ruhe auf -1 steht (Pedal, Schubregler): nicht sofort nehmen
    const now = [{ id: "Pad", axes: [0, -1], buttons: [0] }, { id: "Pedal", axes: [-1, 1], buttons: [0] }];
    expect(learnFromPads(base, now, true)).toBeNull();
    // eine Taste an einem neu aufgetauchten Gamepad zählt aber (es wird oft erst durch den Tastendruck sichtbar)
    expect(learnFromPads(base, [{ id: "Pedal", axes: [-1], buttons: [1] }], false)).toEqual({ kind: "button", pad: "Pedal", index: 0 });
  });

  it("Achsenwerte und Gerätenamen", () => {
    const pad = { id: "x", axes: [-1, 1], buttons: [0.25] };
    expect([padAxis(pad, 0), padAxis(pad, 1), padAxis(pad, 32)]).toEqual([0, 1, 0.25]);
    expect(padName("Xbox 360 Controller (XInput STANDARD GAMEPAD)")).toBe("Xbox 360 Controller (XInput STANDARD GAMEPAD)");
    expect(padName("USB Pedal (Vendor: 0079 Product: 0006)")).toBe("USB Pedal");
  });
});
