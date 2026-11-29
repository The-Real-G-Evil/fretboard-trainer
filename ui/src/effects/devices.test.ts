import core from "../../../src/audio/CircuitLibrary.cpp?raw";
import { describe, expect, it } from "vitest";
import { BUILTIN_DEVICES, MENU_CATEGORIES, categoryOfDevice, categoryOfModel, deviceOf, deviceSlot, readDevice } from "./devices";
import { KINDS, kindOf, normalizeChain } from "./effects";

describe("Effektgeräte", () => {
  it("eingebaute Geräte: eindeutig, Regler und feste Werte im Bereich des Modells", () => {
    expect(new Set(BUILTIN_DEVICES.map((d) => d.id)).size).toBe(BUILTIN_DEVICES.length);
    for (const d of BUILTIN_DEVICES) {
      const kind = kindOf(d.model);
      expect(d.controls.length, d.id).toBeGreaterThan(0);
      for (const c of d.controls) {
        const k = kind.knobs.find((x) => x.key === c.key)!;
        expect(c.min, `${d.id} ${c.key}`).toBeGreaterThanOrEqual(k.min);
        expect(c.max, `${d.id} ${c.key}`).toBeLessThanOrEqual(k.max);
        expect(c.def).toBeGreaterThanOrEqual(c.min);
        expect(c.def).toBeLessThanOrEqual(c.max);
      }
      // jeder Parameter des Modells ist entweder Regler oder fester Wert
      for (const k of kind.knobs) expect(d.controls.some((c) => c.key === k.key) || k.key in d.fixed, `${d.id} ${k.key}`).toBe(true);
    }
  });

  it("liest eine Gerätedatei, begrenzt Bereiche und ergänzt feste Werte", () => {
    const { device, problems } = readDevice({ file: "mein-od.json", manifest: {
      format: 1, name: "Mein OD", model: "overdrive", color: "#ff0000", description: "Test",
      controls: [{ param: "gainDb", label: "Drive", min: -5, max: 99, default: 50 }, { param: "laser" }, { param: "tone" }],
      fixed: { blend: 0.3 },
    } });
    expect(problems).toEqual(["Regler 2: unbekannter Parameter"]);
    expect(device).toMatchObject({ id: "user:mein-od", name: "Mein OD", model: "overdrive", color: "#ff0000", builtin: false });
    expect(device!.controls.map((c) => [c.key, c.label, c.min, c.max, c.def])).toEqual([["gainDb", "Drive", 0, 40, 40], ["tone", "Ton", 0, 1, 0.5]]);
    expect(device!.fixed).toEqual({ levelDb: -6, blend: 0.3 });
  });

  it("meldet unbrauchbare Dateien", () => {
    expect(readDevice({ file: "a.json", error: "kein gültiges JSON-Objekt" }).device).toBeUndefined();
    expect(readDevice({ file: "a.json", manifest: { name: "X", model: "laser" } }).problems[0]).toMatch(/Klangmodell/);
    expect(readDevice({ file: "a.json", manifest: { model: "fuzz" } }).problems).toEqual(["Name fehlt"]);
    expect(readDevice({ file: "a.json", manifest: { id: "Böse ID!", name: "X", model: "fuzz" } }).problems[0]).toMatch(/Kennung/);
    // ohne Farbe: Grau; ohne Regler: Hinweis, Gerät bleibt nutzbar
    const r = readDevice({ file: "nur-fest.json", manifest: { name: "Fest", model: "chorus", color: "rot" } });
    expect(r.device?.color).toBe("#8a8f98");
    expect(r.problems).toEqual(["keine Regler – das Gerät hat nur feste Werte"]);
  });

  it("Modul aus einem Gerät: Startwerte, feste Werte, Gerät bleibt in der Kette erhalten", () => {
    const fuzz = BUILTIN_DEVICES.find((d) => d.id === "builtin:grosser-fuzzball")!;
    const slot = deviceSlot(fuzz, []);
    expect(slot).toMatchObject({ id: "fuzz-1", type: "fuzz", device: "builtin:grosser-fuzzball", on: true });
    expect(slot.params).toEqual({ gainDb: 32, tone: 0.5, levelDb: -12, blend: 0 });
    const [again] = normalizeChain({ chain: [slot] });
    expect(again.device).toBe("builtin:grosser-fuzzball");
    expect(deviceOf(again, BUILTIN_DEVICES)).toBe(fuzz);
    expect(normalizeChain({ chain: [{ ...slot, device: "../../böse" }] })[0].device).toBeUndefined();
  });
  it("Pedalschaltungen: Schaltung reist mit dem Modul, Gerätedateien dürfen sie nicht nutzen", () => {
    const pedals = BUILTIN_DEVICES.filter((d) => d.circuit);
    expect(pedals.length).toBeGreaterThan(20);
    expect(new Set(pedals.map((d) => d.circuit)).size).toBe(pedals.length);
    expect(pedals.every((d) => d.category)).toBe(true);
    // jede Schaltung gibt es im Kern (src/audio/CircuitLibrary.cpp)
    const ids = [...core.matchAll(/\{ "([a-z0-9-]+)", \w+ \}/g)].map((m) => m[1]);
    for (const d of pedals) expect(ids, d.id).toContain(d.circuit);
    const slot = deviceSlot(pedals.find((d) => d.circuit === "fuzz-ge")!, []);
    expect(slot).toMatchObject({ type: "circuit", circuit: "fuzz-ge", device: "builtin:germanium-fuzz" });
    expect(slot.params.p1).toBe(1);
    const again = normalizeChain({ chain: [slot] })[0];
    expect(again.circuit).toBe("fuzz-ge");
    expect(normalizeChain({ chain: [{ ...slot, circuit: "../x" }] })[0].circuit).toBeUndefined();
    expect(normalizeChain({ chain: [{ ...slot, type: "eq" }] })[0].circuit).toBeUndefined();
    expect(readDevice({ file: "x.json", manifest: { format: 1, name: "X", model: "circuit", controls: [{ param: "p1" }] } }).device).toBeUndefined();
  });
  it("Menü: jedes Gerät und jedes Grundmodul gehört zu einer Kategorie, Verwandtes steht beisammen", () => {
    const cats = new Set(MENU_CATEGORIES.map(([c]) => c));
    for (const d of BUILTIN_DEVICES) expect(cats.has(categoryOfDevice(d)), d.id).toBe(true);
    for (const k of KINDS.filter((x) => !x.internal)) expect(cats.has(categoryOfModel(k.type)), k.type).toBe(true);
    // Overdrive: Gerät, Pedalschaltung und Grundmodul in derselben Kategorie
    const od = BUILTIN_DEVICES.filter((d) => categoryOfDevice(d) === "overdrive");
    expect(od.some((d) => !d.circuit)).toBe(true);
    expect(od.some((d) => d.circuit)).toBe(true);
    expect(categoryOfModel("overdrive")).toBe("overdrive");
    expect(categoryOfModel("reverb")).toBe("echo");
    expect(categoryOfModel("eq")).toBe("other");
  });
});
