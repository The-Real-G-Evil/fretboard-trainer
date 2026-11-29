// Gemeinsamer Zustand der Effektkette: Effektseite und Steuerung (MIDI, Joystick, Tasten) sehen dieselbe Kette.

import { useEffect, useState } from "react";
import { api } from "../api";
import { BUILTIN_DEVICES, readDevice, type EffectDevice } from "./devices";
import { normalizeChain, type EffectSlot } from "./effects";

let chain: EffectSlot[] | null = null;
let loading: Promise<EffectSlot[]> | null = null;
const listeners = new Set<(c: EffectSlot[]) => void>();
let pendingFull: ReturnType<typeof setTimeout> | undefined;

function publish(next: EffectSlot[]) {
  chain = next;
  listeners.forEach((fn) => fn(next));
}

/** Kette einmal vom Kern holen (danach gilt der gemeinsame Zustand). */
export function loadEffects(): Promise<EffectSlot[]> {
  loading ??= api.getEffects().then((fx) => {
    publish(normalizeChain(fx));
    return chain!;
  });
  return loading;
}

export const currentChain = () => chain;

/** Ganze Kette setzen (Reihenfolge, Module, Werte). Regler: höchstens alle 30 ms an den Kern; gesendet wird dann der
    aktuelle Stand, damit dazwischen gesetzte Einzelwerte nicht überschrieben werden. */
export function setChain(next: EffectSlot[], immediate = false) {
  publish(next);
  clearTimeout(pendingFull);
  if (immediate) void api.setEffects({ chain: next });
  else pendingFull = setTimeout(() => chain && void api.setEffects({ chain }), 30);
}

// Live-Steuerung: Einzelwerte ohne Neuaufbau im Kern, gebündelt (je Regler der letzte Wert, etwa 60-mal pro Sekunde)
const queued = new Map<string, () => void>();
let flushTimer: ReturnType<typeof setTimeout> | undefined;
function queue(key: string, send: () => void) {
  queued.set(key, send);
  flushTimer ??= setTimeout(() => {
    flushTimer = undefined;
    const sends = [...queued.values()];
    queued.clear();
    sends.forEach((s) => s());
  }, 16);
}

export function setParam(slotId: string, key: string, value: number) {
  if (!chain?.some((s) => s.id === slotId)) return;
  publish(chain.map((s) => (s.id === slotId ? { ...s, params: { ...s.params, [key]: value } } : s)));
  queue(`${slotId}/${key}`, () => void api.setEffectParam(slotId, key, value));
}

export function setOn(slotId: string, on: boolean) {
  if (!chain?.some((s) => s.id === slotId)) return;
  publish(chain.map((s) => (s.id === slotId ? { ...s, on } : s)));
  void api.setEffectOn(slotId, on);
}

/** Kette als React-Zustand (null bis geladen). */
export function useEffectChain(): EffectSlot[] | null {
  const [c, setC] = useState(chain);
  useEffect(() => {
    listeners.add(setC);
    void loadEffects();
    setC(chain);
    return () => void listeners.delete(setC);
  }, []);
  return c;
}

// ---------- Effektgeräte (eingebaut + eigene aus dem Geräteordner), ebenfalls gemeinsam

export interface UserDevices { folder: string; devices: EffectDevice[]; problems: string[] }
let userDevices: UserDevices = { folder: "", devices: [], problems: [] };
let devicesLoaded = false;
const deviceListeners = new Set<(d: UserDevices) => void>();

/** Eigene Geräte neu einlesen (Dateifehler werden gesammelt). */
export function loadUserDevices(): Promise<UserDevices> {
  devicesLoaded = true;
  return api.getEffectDevices().then((r) => {
    const devices: EffectDevice[] = [];
    const problems: string[] = [];
    for (const f of r.devices ?? []) {
      const { device, problems: p } = readDevice(f);
      if (device && !devices.some((d) => d.id === device.id)) devices.push(device);
      problems.push(...p.map((x) => `${f.file}: ${x}`));
    }
    userDevices = { folder: r.folder ?? "", devices, problems };
    deviceListeners.forEach((fn) => fn(userDevices));
    return userDevices;
  });
}

export const allDevices = (): EffectDevice[] => [...BUILTIN_DEVICES, ...userDevices.devices];

export function useUserDevices(): UserDevices {
  const [d, setD] = useState(userDevices);
  useEffect(() => {
    deviceListeners.add(setD);
    if (!devicesLoaded) void loadUserDevices();
    setD(userDevices);
    return () => void deviceListeners.delete(setD);
  }, []);
  return d;
}
