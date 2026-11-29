import { useEffect, useLayoutEffect, useRef, useState, type ReactNode } from "react";
import { api } from "../api";
import type { Instrument } from "../instruments";
import type { UiSettings } from "../practice/settings";
import { PluginPanel } from "./PluginPanel";
import { ControlsCard } from "./ControlsCard";
import { BUILTIN_DEVICES, MENU_CATEGORIES, categoryOfDevice, categoryOfModel, deviceOf, deviceSlot, type EffectDevice,
  type MenuCategory } from "./devices";
import {
  KINDS, MAX_SLOTS, PRESETS, kindOf, newSlot, sameChain, saveUserPresets, userPresets,
  type EffectSlot, type EffectType,
} from "./effects";
import { loadUserDevices, setChain as apply, useEffectChain, useUserDevices } from "./effectsStore";
import { t } from "../i18n";

interface EffectsPageProps {
  ui: UiSettings;
  onUiChange: (ui: UiSettings) => void;
  monitoring: { on: boolean; volumeDb: number };
  onMonitoringChange: (m: { on: boolean; volumeDb: number }) => void;
  instrument: Instrument; // Bild am Anfang des Signalwegs (Gitarre bzw. Bass)
}

const CELL = 274; // Breite einer Zelle im Signalweg (Karte 260 px + Abstand)
const LINE_Y = 22; // Höhe der Signallinie über dem oberen Rand einer Zeile (Mitte der Kopfzeile)

/** Effektkette des Mithörens als Signalweg: Instrument → Module → Lautsprecher, als Schlangenlinie über mehrere
    Zeilen. Module an-/ausschalten, verschieben, hinzufügen und entfernen; Änderungen wirken sofort. */
export function EffectsPage({ ui, onUiChange, monitoring, onMonitoringChange, instrument }: EffectsPageProps) {
  // Kette und Geräte gemeinsam mit der Steuerung (MIDI, Joystick, Tasten wirken auch auf anderen Seiten)
  const chain = useEffectChain();
  const [name, setName] = useState("");
  const userDevices = useUserDevices();
  const loadDevices = loadUserDevices;

  if (!chain) return <section className="card wide-card"><p className="hint">{t("Effekte werden geladen …")}</p></section>;

  const own = userPresets(ui);
  // Kennungen aus dem Preset übernehmen: gleiche Kennung und gleicher Typ = dasselbe Modul im Kern (Fahnen laufen weiter)
  const load = (preset: EffectSlot[]) => apply(structuredClone(preset), true);
  const current = PRESETS.find((p) => sameChain(p.chain, chain))?.name
    ?? Object.entries(own).find(([, p]) => sameChain(p, chain))?.[0] ?? "";

  const savePreset = () => {
    const n = name.trim();
    if (!n) return;
    onUiChange(saveUserPresets(ui, { ...own, [n]: chain }));
    setName("");
  };
  const deletePreset = (n: string) => {
    const { [n]: _, ...rest } = own;
    onUiChange(saveUserPresets(ui, rest));
  };

  const update = (id: string, patch: Partial<EffectSlot>, immediate = false) =>
    apply(chain.map((s) => (s.id === id ? { ...s, ...patch } : s)), immediate);
  const move = (id: string, to: number) => {
    const from = chain.findIndex((s) => s.id === id);
    if (from < 0 || to < 0 || to >= chain.length || from === to) return;
    const next = [...chain];
    const [slot] = next.splice(from, 1);
    next.splice(to, 0, slot);
    apply(next, true);
  };
  const remove = (id: string) => apply(chain.filter((s) => s.id !== id), true);
  const add = (type: EffectType) => apply([...chain, newSlot(type, chain)], true);
  const devices = [...BUILTIN_DEVICES, ...userDevices.devices];
  const addDevice = (device: EffectDevice) => apply([...chain, deviceSlot(device, chain)], true);

  return (
    <>
      <section className="card wide-card fx-head">
        <label>
          <span>Preset</span>
          <select value={current} onChange={(e) => {
            const p = PRESETS.find((x) => x.name === e.target.value)?.chain ?? own[e.target.value];
            if (p) load(p);
          }}>
            {current === "" && <option value="">{t("(eigene Einstellung)")}</option>}
            <optgroup label={t("Eingebaut")}>
              {PRESETS.map((p) => <option key={p.name} value={p.name}>{t(p.name)}</option>)}
            </optgroup>
            {Object.keys(own).length > 0 && (
              <optgroup label={t("Eigene")}>
                {Object.keys(own).sort().map((n) => <option key={n} value={n}>{n}</option>)}
              </optgroup>
            )}
          </select>
        </label>
        {own[current] && <button onClick={() => deletePreset(current)}>{t("Preset löschen")}</button>}
        <span className="fx-save">
          <input type="text" placeholder={t("Name für eigenes Preset")} value={name} maxLength={40}
                 onChange={(e) => setName(e.target.value)} onKeyDown={(e) => e.key === "Enter" && savePreset()} />
          <button onClick={savePreset} disabled={!name.trim()}>{t("Speichern")}</button>
        </span>
        <button onClick={() => apply(chain.map((s) => ({ ...s, on: false })), true)}>{t("Alle aus")}</button>
        <p className="hint fx-note">
          {t("Die Effekte wirken nur auf das Mithören – die Tonerkennung bekommt weiterhin das unbearbeitete Signal.")}
          {" "}{t("Module per Griff ⠿ ziehen oder mit ◀ ▶ verschieben; das Signal läuft entlang der Linie.")}
          {!monitoring.on && (
            <> {t("Mithören ist aus:")} <button className="link-button" onClick={() => onMonitoringChange({ ...monitoring, on: true })}>{t("einschalten")}</button></>
          )}
        </p>
      </section>

      <SignalPath
        instrument={instrument}
        items={chain.map((slot, i) => (
          <Module key={slot.id} slot={slot} device={deviceOf(slot, devices)} index={i} count={chain.length}
                  onChange={(patch, immediate) => update(slot.id, patch, immediate)}
                  onMove={(to) => move(slot.id, to)} onRemove={() => remove(slot.id)} />
        ))}
        ids={chain.map((s) => s.id)}
        onDropOn={(dragId, targetIndex) => move(dragId, targetIndex)}
        addButton={<AddModule disabled={chain.length >= MAX_SLOTS} onAdd={add} devices={devices} onAddDevice={addDevice}
                              userFolder={userDevices.folder} problems={userDevices.problems} onReload={() => void loadDevices()} />}
      />

      <ControlsCard ui={ui} onUiChange={onUiChange} chain={chain} devices={devices} />

      <PluginPanel />
    </>
  );
}

/** Signalweg: Zellen in Schlangenreihenfolge, dahinter die dicke Linie (SVG, aus den gemessenen Positionen). */
function SignalPath({ instrument, items, ids, onDropOn, addButton }: {
  instrument: Instrument;
  items: ReactNode[];
  ids: string[];
  onDropOn: (dragId: string, targetIndex: number) => void;
  addButton: ReactNode;
}) {
  const board = useRef<HTMLDivElement>(null);
  const cells = useRef<(HTMLDivElement | null)[]>([]);
  const [cols, setCols] = useState(3);
  const [path, setPath] = useState("");
  const [size, setSize] = useState({ w: 0, h: 0 });
  const [dropAt, setDropAt] = useState<number | null>(null);

  // Spalten nach verfügbarer Breite
  useEffect(() => {
    if (!board.current) return;
    // n Zellen brauchen n·CELL − Abstand (14 px): so viele, wie in den Innenbereich passen
    const ro = new ResizeObserver(([e]) => setCols(Math.max(1, Math.floor((e.contentRect.width + 14) / CELL))));
    ro.observe(board.current);
    return () => ro.disconnect();
  }, []);

  const all: { key: string; node: ReactNode; kind: "source" | "module" | "add" | "sink"; index?: number }[] = [
    { key: "source", node: <Endpoint icon={instrument.id.startsWith("bass") ? <BassIcon /> : <GuitarIcon />} label={t("Instrument")} />, kind: "source" },
    ...items.map((node, i) => ({ key: ids[i], node, kind: "module" as const, index: i })),
    { key: "add", node: addButton, kind: "add" },
    { key: "sink", node: <Endpoint icon={<SpeakerIcon />} label={t("Ausgang")} />, kind: "sink" },
  ];
  const place = (i: number) => {
    const row = Math.floor(i / cols);
    const col = i % cols;
    return { row, col: row % 2 === 0 ? col : cols - 1 - col }; // ungerade Zeilen von rechts nach links
  };

  // Linie nach jedem Rendern aus den tatsächlichen Positionen (Karten sind unterschiedlich hoch)
  useLayoutEffect(() => {
    const b = board.current;
    if (!b) return;
    const measure = () => {
      // Koordinaten im Innenbereich (ohne Rand): dort liegt die Linienfläche
      const outer = b.getBoundingClientRect();
      const box = { left: outer.left + b.clientLeft, top: outer.top + b.clientTop, width: b.clientWidth, height: b.clientHeight };
      const rowTop = new Map<number, number>();
      const pts = all.map((_, i) => {
        const r = cells.current[i]?.getBoundingClientRect();
        const { row } = place(i);
        if (r) rowTop.set(row, Math.min(rowTop.get(row) ?? Infinity, r.top - box.top));
        return { row, x: r ? r.left - box.left + r.width / 2 : 0 };
      });
      const left = 8, right = box.width - 8;
      let d = "";
      pts.forEach((p, i) => {
        const y = (rowTop.get(p.row) ?? 0) + LINE_Y;
        if (i === 0) d += `M ${p.x} ${y}`;
        else if (p.row !== pts[i - 1].row) {
          // Wende außen am Rand: hinaus, hinunter, wieder hinein
          const prevY = (rowTop.get(pts[i - 1].row) ?? 0) + LINE_Y;
          const edge = pts[i - 1].row % 2 === 0 ? right : left;
          d += ` L ${edge} ${prevY} L ${edge} ${y} L ${p.x} ${y}`;
        } else d += ` L ${p.x} ${y}`;
      });
      setPath(d);
      setSize((prev) => (prev.w === box.width && prev.h === box.height ? prev : { w: box.width, h: box.height }));
    };
    measure();
    const ro = new ResizeObserver(measure);
    ro.observe(b);
    return () => ro.disconnect();
  });

  return (
    <section className="card wide-card fx-board" ref={board}>
      <svg className="fx-line" width={size.w} height={size.h} aria-hidden>
        <path d={path} />
      </svg>
      <div className="fx-path" style={{ gridTemplateColumns: `repeat(${cols}, ${CELL - 14}px)` }}>
        {all.map((item, i) => {
          const { row, col } = place(i);
          const droppable = item.kind === "module";
          return (
            <div key={item.key} ref={(el) => { cells.current[i] = el; }}
                 className={`fx-cell fx-${item.kind} ${dropAt === item.index && droppable ? "drop" : ""}`}
                 style={{ gridRow: row + 1, gridColumn: col + 1 }}
                 onDragOver={droppable ? (e) => { e.preventDefault(); setDropAt(item.index!); } : undefined}
                 onDragLeave={droppable ? () => setDropAt(null) : undefined}
                 onDrop={droppable ? (e) => {
                   e.preventDefault();
                   setDropAt(null);
                   const id = e.dataTransfer.getData("text/fx-module");
                   if (id) onDropOn(id, item.index!);
                 } : undefined}>
              {item.node}
            </div>
          );
        })}
      </div>
    </section>
  );
}

function Module({ slot, device, index, count, onChange, onMove, onRemove }: {
  slot: EffectSlot;
  device?: EffectDevice; // Gerät des Moduls: Name, Farbe und nur dessen Regler
  index: number;
  count: number;
  onChange: (patch: Partial<EffectSlot>, immediate?: boolean) => void;
  onMove: (to: number) => void;
  onRemove: () => void;
}) {
  const kind = kindOf(slot.type);
  const missing = !!slot.device && !device; // Gerätedatei entfernt: Grundmodul mit allen Reglern
  const title = device ? (device.builtin ? t(device.name) : device.name) : t(kind.name);
  const hint = device ? (device.builtin ? t(device.description) : device.description) : t(kind.hint);
  const knobs = device ? device.controls : kind.knobs;
  return (
    <section className={`card fx-unit ${slot.on ? "on" : ""} ${device ? "device" : ""}`} title={hint}
             style={device ? { borderTopColor: device.color } : undefined}>
      <header>
        <span className="fx-grip" draggable title={t("Ziehen zum Verschieben")}
              onDragStart={(e) => { e.dataTransfer.setData("text/fx-module", slot.id); e.dataTransfer.effectAllowed = "move"; }}>⠿</span>
        <button className={`fx-switch ${slot.on ? "on" : ""}`} aria-pressed={slot.on} title={slot.on ? t("Ausschalten") : t("Einschalten")}
                onClick={() => onChange({ on: !slot.on }, true)}>
          <span className="fx-led" />{title}
        </button>
        <span className="fx-tools">
          <button title={t("Früher in der Kette")} disabled={index === 0} onClick={() => onMove(index - 1)}>◀</button>
          <button title={t("Später in der Kette")} disabled={index === count - 1} onClick={() => onMove(index + 1)}>▶</button>
          <button title={t("Entfernen")} onClick={onRemove}>✕</button>
        </span>
      </header>
      {device && <span className="fx-model">{t(kind.name)}</span>}
      {missing && <span className="fx-model bad">{t("Gerät nicht gefunden – {model}", { model: t(kind.name) })}</span>}
      {knobs.map((k) => (
        <label key={k.key} className="fx-knob">
          <span className="fx-knob-head"><span>{device ? k.label : t(k.label)}</span><span className="fx-value">{k.format(slot.params[k.key])}</span></span>
          <input type="range" min={k.min} max={k.max} step={k.step} value={slot.params[k.key]}
                 onChange={(e) => onChange({ params: { ...slot.params, [k.key]: Number(e.target.value) } })} />
        </label>
      ))}
    </section>
  );
}

/** „+ Effekt“: Bibliothek – erst die Kategorien, darin Effektgeräte (eingebaut und eigene), Pedalschaltungen und
    Grundmodule. */
function AddModule({ disabled, onAdd, devices, onAddDevice, userFolder, problems, onReload }: {
  disabled: boolean;
  onAdd: (type: EffectType) => void;
  devices: EffectDevice[];
  onAddDevice: (d: EffectDevice) => void;
  userFolder: string;
  problems: string[];
  onReload: () => void;
}) {
  const [open, setOpen] = useState(false);
  const [category, setCategory] = useState<MenuCategory | null>(null); // null = Übersicht der Kategorien
  const [up, setUp] = useState(false); // nach oben aufklappen, wenn unten zu wenig Platz ist
  const [maxHeight, setMaxHeight] = useState(420); // höchstens so hoch wie der freie Platz (sonst in sich scrollen)
  const box = useRef<HTMLDivElement>(null);
  const toggle = () => {
    const r = box.current?.getBoundingClientRect();
    if (r) {
      const below = window.innerHeight - r.bottom, above = r.top;
      const openUp = below < 420 && above > below;
      setUp(openUp);
      setMaxHeight(Math.max(160, (openUp ? above : below) - 24));
    }
    setCategory(null);
    setOpen(!open);
  };
  const close = () => {
    setOpen(false);
    setCategory(null);
  };

  // Klick daneben oder Esc schließt die Liste
  useEffect(() => {
    if (!open) return;
    const onDown = (e: PointerEvent) => { if (!box.current?.contains(e.target as Node)) close(); };
    // Esc: aus einer Kategorie zurück zur Übersicht, dort schließen
    const onKey = (e: KeyboardEvent) => {
      if (e.key !== "Escape") return;
      setCategory((c) => {
        if (c === null) setOpen(false);
        return null;
      });
    };
    document.addEventListener("pointerdown", onDown);
    document.addEventListener("keydown", onKey);
    return () => {
      document.removeEventListener("pointerdown", onDown);
      document.removeEventListener("keydown", onKey);
    };
  }, [open]);

  return (
    <div className="fx-add" ref={box}>
      <button className="fx-add-button" disabled={disabled} aria-expanded={open} onClick={toggle}
              title={disabled ? t("Höchstens {n} Module", { n: MAX_SLOTS }) : t("Effekt hinzufügen")}>+</button>
      <span className="hint">{t("Effekt hinzufügen")}</span>
      {open && (
        <ul className={`card fx-library ${up ? "up" : ""}`} role="menu" style={{ maxHeight }}>
          {category === null ? (
            <>
              <li className="fx-library-group">{t("Kategorien")}</li>
              {MENU_CATEGORIES.map(([cat, label]) => {
                const n = devices.filter((d) => categoryOfDevice(d) === cat).length
                  + KINDS.filter((k) => !k.internal && categoryOfModel(k.type) === cat).length;
                return n === 0 ? null : (
                  <li key={cat}>
                    <button role="menuitem" className="fx-library-category" onClick={() => setCategory(cat)}>
                      <strong>{t(label)}</strong>
                      <span className="hint">{t("{n} Effekte", { n })}</span>
                      <span className="fx-library-chevron" aria-hidden="true">›</span>
                    </button>
                  </li>
                );
              })}
              <li className="fx-library-foot">
                <span className="hint">{t("Eigene Geräte: JSON-Dateien im Geräteordner (Format in EFFEKTGERAETE.md).")}</span>
                <span className="fx-library-actions">
                  <button disabled={!userFolder} onClick={() => void api.revealPath(userFolder)}>{t("Ordner öffnen")}</button>
                  <button onClick={onReload}>{t("Neu einlesen")}</button>
                </span>
                {problems.length > 0 && (
                  <details>
                    <summary className="bad">{t("{n} Hinweise zu Gerätedateien", { n: problems.length })}</summary>
                    <ul>{problems.map((p) => <li key={p}>{p}</li>)}</ul>
                  </details>
                )}
              </li>
            </>
          ) : (
            <CategoryList category={category} devices={devices} onBack={() => setCategory(null)}
              onAdd={(type) => { onAdd(type); close(); }} onAddDevice={(d) => { onAddDevice(d); close(); }} />
          )}
        </ul>
      )}
    </div>
  );
}

/** Inhalt einer Kategorie: Geräte, Pedalschaltungen, Grundmodule; „Zurück“ oben und unten. */
function CategoryList({ category, devices, onBack, onAdd, onAddDevice }: {
  category: MenuCategory;
  devices: EffectDevice[];
  onBack: () => void;
  onAdd: (type: EffectType) => void;
  onAddDevice: (d: EffectDevice) => void;
}) {
  const label = MENU_CATEGORIES.find(([c]) => c === category)?.[1] ?? "";
  const inCat = devices.filter((d) => categoryOfDevice(d) === category);
  const plain = inCat.filter((d) => !d.circuit), circuits = inCat.filter((d) => d.circuit);
  const kinds = KINDS.filter((k) => !k.internal && categoryOfModel(k.type) === category);
  const back = (where: string) => (
    <li className={`fx-library-back ${where}`}>
      <button role="menuitem" onClick={onBack}>‹ {t("Zurück")}</button>
    </li>
  );
  return (
    <>
      {back("top")}
      <li className="fx-library-title">{t(label)}</li>
      {plain.length > 0 && <li className="fx-library-group">{t("Geräte")}</li>}
      {plain.map((d) => (
        <li key={d.id}>
          <button role="menuitem" onClick={() => onAddDevice(d)}>
            <strong><span className="fx-dot" style={{ background: d.color }} />{d.builtin ? t(d.name) : d.name}
              <span className="hint"> · {t(kindOf(d.model).name)}{d.builtin ? "" : ` · ${t("eigenes Gerät")}`}</span></strong>
            <span className="hint">{d.builtin ? t(d.description) : d.description}</span>
          </button>
        </li>
      ))}
      {circuits.length > 0 && <li className="fx-library-group">{t("Pedalschaltungen (bauteilgenau)")}</li>}
      {circuits.map((d) => (
        <li key={d.id}>
          <button role="menuitem" onClick={() => onAddDevice(d)}>
            <strong><span className="fx-dot" style={{ background: d.color }} />{t(d.name)}</strong>
            <span className="hint">{t(d.description)}</span>
          </button>
        </li>
      ))}
      {kinds.length > 0 && <li className="fx-library-group">{t("Grundmodule")}</li>}
      {kinds.map((k) => (
        <li key={k.type}>
          <button role="menuitem" onClick={() => onAdd(k.type)}>
            <strong>{t(k.name)}</strong>
            <span className="hint">{t(k.hint)}</span>
          </button>
        </li>
      ))}
      {back("bottom")}
    </>
  );
}

function Endpoint({ icon, label }: { icon: ReactNode; label: string }) {
  return (
    <div className="fx-endpoint">
      <span className="fx-endpoint-icon">{icon}</span>
      <span className="hint">{label}</span>
    </div>
  );
}

// Kleine Bilder für Anfang und Ende des Signalwegs (eigene Zeichnungen)
function GuitarIcon() {
  return (
    <svg viewBox="0 0 64 44" width="64" height="44" aria-hidden>
      <path d="M8 30c0-6 5-9 10-9 3 0 5-3 8-3s6 2 6 6-3 5-3 8 2 5 2 7-4 4-9 4c-4 0-6-2-9-2-3 0-5 2-8 0s-4-6-4-11z" className="fx-ico-body" />
      <circle cx="21" cy="31" r="3.5" className="fx-ico-hole" />
      <path d="M28 26 L56 8" className="fx-ico-neck" />
      <path d="M54 4 l6 4 -3 4 -6 -4z" className="fx-ico-head" />
    </svg>
  );
}

function BassIcon() {
  return (
    <svg viewBox="0 0 64 44" width="64" height="44" aria-hidden>
      <path d="M4 30c0-7 6-10 11-10 3 0 5-3 8-3s5 2 5 5-2 5-2 8 2 4 2 7-4 5-9 5c-4 0-6-2-9-2s-5 2-8 0-4-5-4-10z" className="fx-ico-body" />
      <rect x="13" y="27" width="9" height="3" rx="1.5" className="fx-ico-hole" />
      <path d="M25 25 L58 5" className="fx-ico-neck" />
      <path d="M56 1 l7 4 -3 5 -7 -4z" className="fx-ico-head" />
    </svg>
  );
}

function SpeakerIcon() {
  return (
    <svg viewBox="0 0 44 44" width="44" height="44" aria-hidden>
      <rect x="4" y="3" width="36" height="38" rx="4" className="fx-ico-body" />
      <circle cx="22" cy="24" r="11" className="fx-ico-hole" />
      <circle cx="22" cy="24" r="4" className="fx-ico-head" />
      <circle cx="22" cy="9" r="2.5" className="fx-ico-head" />
    </svg>
  );
}
