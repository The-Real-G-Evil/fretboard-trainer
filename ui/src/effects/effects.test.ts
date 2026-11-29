import { describe, expect, it } from "vitest";
import { defaultChain, KINDS, newSlot, normalizeChain, PRESETS, sameChain, userPresets } from "./effects";

describe("Effekte", () => {
  it("Startwerte und Presets liegen in den Bereichen der Regler", () => {
    for (const k of KINDS) for (const knob of k.knobs) {
      expect(knob.def).toBeGreaterThanOrEqual(knob.min);
      expect(knob.def).toBeLessThanOrEqual(knob.max);
    }
    for (const p of PRESETS) {
      expect(normalizeChain({ chain: p.chain }), p.name).toEqual(p.chain);
    }
    expect(new Set(PRESETS.map((p) => p.name)).size).toBe(PRESETS.length);
  });

  it("vergibt eindeutige Kennungen, auch für denselben Effekt mehrfach", () => {
    const chain = [newSlot("delay", [])];
    chain.push(newSlot("delay", chain));
    expect(chain.map((s) => s.id)).toEqual(["delay-1", "delay-2"]);
  });

  it("bereinigt Ketten: unbekannte Module, doppelte Kennungen, Werte außerhalb, höchstens 16", () => {
    const chain = normalizeChain({ chain: [
      { id: "a", type: "fuzz", on: true, params: { gainDb: 99 } },
      { id: "a", type: "eq", on: true, params: {} },
      { id: "b", type: "laser", on: true, params: {} },
      ...Array.from({ length: 20 }, (_, i) => ({ id: `c${i}`, type: "chorus", on: false, params: {} })),
    ] });
    expect(chain).toHaveLength(16);
    expect(chain[0]).toEqual({ id: "a", type: "fuzz", on: true, params: { gainDb: 40, tone: 0.5, levelDb: -12, blend: 0 } });
    expect(chain[1].type).toBe("chorus");
  });

  it("setzt alte Einstellungen und alte eigene Presets um", () => {
    const old = normalizeChain({ compressorOn: false, driveOn: true, driveMode: 2, driveDb: 20, reverbOn: true });
    expect(old.map((s) => s.type)).toEqual(["compressor", "fuzz", "eq", "chorus", "delay", "reverb"]);
    expect(old[1]).toMatchObject({ on: true, params: { gainDb: 20 } });
    expect(old[5].on).toBe(true);
    expect(userPresets({ "effects.presets": { Mein: { reverbOn: true } } }).Mein[5].on).toBe(true);
    expect(normalizeChain(undefined)).toEqual(defaultChain());
  });

  it("erkennt das aktive Preset", () => {
    const lead = PRESETS.find((p) => p.name === "Lead")!.chain;
    expect(sameChain(lead, structuredClone(lead))).toBe(true);
    const changed = structuredClone(lead);
    changed[1].params.gainDb = 15;
    expect(sameChain(lead, changed)).toBe(false);
    expect(sameChain(lead, [...lead].reverse())).toBe(false);
  });
});
