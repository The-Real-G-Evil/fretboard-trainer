// Typisierte Bridge-API (SPEC Abschnitt 9, Phase-1-Teilmenge).

import type { EffectChain } from "./effects/effects";
import type { DeviceFile } from "./effects/devices";
import { callNative, onEvent } from "./juce";

export interface DeviceType {
  name: string;
  inputs: string[];
  outputs: string[];
  separateInputsAndOutputs: boolean;
}

export interface DeviceConfig {
  type: string;
  inputDevice: string;
  outputDevice: string;
  sampleRate: number;
  bufferSize: number;
  inputChannel: number;
}

export interface DeviceInfo {
  types: DeviceType[];
  current: DeviceConfig;
  inputChannels: string[];
  sampleRates: number[];
  bufferSizes: number[];
  latencyMs?: number;
  /** Eingang läuft über ein eigenes Gerät mit Taktausgleich (Ein- und Ausgang getrennt). */
  splitInput?: boolean;
  drift?: { ppm: number; underruns: number };
  error: string;
}

/** Neu eingestecktes Audiogerät, das auf Antwort wartet; watch = Erkennung eingeschaltet. */
export interface DeviceNotice {
  pending: string;
  watch: boolean;
}

export type AudioDeviceState = "deviceDetected" | "deviceGone" | "switched" | "inputLost" | "inputRestored" | "listChanged"
  | "channelSwitched";

export interface AudioDeviceEvent {
  state: AudioDeviceState;
  device: string;
  fallback?: string;
  firstUse?: boolean; // Gerät hat noch keinen eigenen Pegel (erstmals benutzt)
  from?: number; // channelSwitched: gestörter Kanal (ab 0)
  to?: number; // channelSwitched: jetzt verwendeter Kanal (ab 0)
}

export interface NoiseGateParams {
  thresholdDb: number;
  attackMs: number;
  holdMs: number;
  releaseMs: number;
  hysteresisDb: number;
}

export interface MidiInputs { devices: { id: string; name: string }[]; current: string }
export interface MidiInEvent { type: "cc" | "note" | "pc"; channel: number; number: number; value: number }

export interface DetectionConfig {
  minHz: number;
  maxHz: number;
  centsTolerance: number;
}

export interface AppSettings {
  version?: string; // z. B. "00.00.01" (VV.BB.II)
  instrument: string;
  inputGainDb: number;
  monitoring: { on: boolean; volumeDb: number };
  noiseGate: NoiseGateParams;
  detection: DetectionConfig;
}

export interface LevelEvent {
  rmsDb: number;
  peakDb: number;
  gateOpen: boolean;
}

/** hz = 0 und midi = -1: kein (stimmhafter) Ton */
export interface PitchEvent {
  hz: number;
  midi: number;
  cents: number;
  confidence: number;
}

/** timeMs auf derselben Stream-Uhr wie NoteEvent.timeMs; latencyMs = Ein- + Ausgangslatenz */
export interface BeatEvent {
  index: number;
  timeMs: number;
  accent: boolean;
  latencyMs: number;
}

export interface NoteEvent {
  midi: number;
  cents: number;
  timeMs: number;
  onsetType: "pick" | "legato";
  corrected?: boolean; // anhand des erwarteten Tons korrigiert (Oktave, mitklingende Saite)
  levelDb?: number; // Spitzenpegel der Note (dBFS)
  riseDb?: number; // Anstieg gegenüber dem Pegel davor
}

/** Aufnahme: Zielordner und MIDI-Ausgänge. */
export interface RecordingInfo {
  folder: string;
  midiOutputs: { id: string; name: string }[];
  capturing?: boolean;
}

export type AudioFormat = "wav" | "flac" | "ogg" | "mp3";

export interface CaptureOptions {
  dry: boolean;
  wet: boolean;
  formats: AudioFormat[];
  kbps: number;
  midi: { id: string; channel: number } | null;
}

export interface CaptureResult {
  files: string[];
  errors: string[];
  seconds: number;
}

/** Kurse (Module): gefundene Modulordner und Module. */
export interface ModuleFolder {
  path: string;
  exists: boolean;
  builtin: boolean; // Standardordner (Dokumente\Fretboard Trainer\Module)
}

export interface ModulesInfo {
  folders: ModuleFolder[];
  modules: { path: string; folder: string; manifest?: unknown; error?: string }[];
}

export interface CourseProgress {
  key: string; // "<Modul>/<Übung>"
  sessions: number;
  bestRate: number; // 0–1 (Endwert, sonst live)
  lastPracticed: string;
}

/** VST3-Plugins im Mithör-Weg. */
export interface PluginInfo {
  id: string;
  name: string;
  vendor: string;
  category: string;
}

export interface RackSlot {
  name: string;
  vendor: string;
  enabled: boolean;
  latencyMs: number;
  hasEditor: boolean;
}

export interface PluginState {
  scanned: boolean;
  scanning: boolean;
  available: PluginInfo[];
  rack: RackSlot[];
  latencyMs: number;
  error?: string;
}

export type PluginScanEvent = { progress: number; current: string; done?: undefined } | ({ done: true } & PluginState);

/** Akkordprüfung nach einem Anschlag (nur wenn mehrere Töne erwartet werden), je erwartetem Ton. */
export interface ChordTone {
  midi: number;
  present: boolean; // neu angeschlagen
  strength: number; // relativ zum stärksten Akkordton (0–1)
  shared: boolean; // nicht einzeln prüfbar (z. B. Oktavverdopplung)
}

export interface ChordEvent {
  timeMs: number; // Anschlag, gleiche Uhr wie NoteEvent.timeMs
  tones: ChordTone[];
}

export interface DetectionTuning {
  minRiseDb: number;
  strongFluxFactor: number;
  fluxMultiplier: number;
  stableFrames: number;
  legatoFrames: number;
}

export type AlignKind = "correct" | "wrongType" | "wrongPitch" | "missing" | "extra";

export interface TakeScore {
  accuracy: number;
  expected: number;
  correct: number;
  wrongType: number;
  wrongPitch: number;
  missing: number;
  extra: number;
  alignment: { kind: AlignKind; expected: number; detected: number }[];
  detected: NoteEvent[];
}

export interface CalibrationTake {
  id: string;
  instrument: string;
  exerciseId: string;
  title: string;
  kind: "notes" | "silence";
  level: number;
  createdAt: string;
  durationSec: number;
  minHz: number;
  maxHz: number;
  expected: { midi: number; type: "pick" | "legato" }[];
  score?: TakeScore;
  noise?: { peakDb: number; typicalPeakDb?: number; rmsDb: number; suggestedGateDb: number; quiet?: boolean };
  peakDb?: number;
  missingFile?: boolean;
  error?: string;
}

export interface CalibrationState {
  takes: CalibrationTake[];
  instrument: string;
  tuning: DetectionTuning;
  defaultTuning: DetectionTuning;
  busy: boolean;
}

export interface TuningEvaluation {
  tuning: DetectionTuning;
  totalCost: number;
  takes: { id: string; accuracy: number }[];
}

export interface OptimizeResult {
  combinations: number;
  current: TuningEvaluation;
  best: TuningEvaluation;
  error?: string;
}

export interface SaveTakeInfo {
  instrument: string;
  exerciseId: string;
  title: string;
  kind: "notes" | "silence";
  level: number;
  minHz: number;
  maxHz: number;
  notes: { midi: number; type: "pick" | "legato" }[];
}

export interface NoteStatRow {
  midi: number;
  string: number;
  fret: number;
  attempts: number;
  hits: number;
  avgReactionMs: number;
  avgTimingAbsMs: number;
  lastPracticed: string;
}

export interface SessionRow {
  id: number;
  startedAt: string;
  difficulty: string;
  mode: string;
  tempo: string;
  bpm: number;
  durationSec: number;
  score: number;
  hits: number;
  misses: number;
  avgReactionMs: number;
  avgTimingAbsMs: number;
  dynamicsWindowDb?: number; // nur mit Lautstärke-Bewertung
  source?: string; // "random" | "gp" | "scale" | "course"
  gpFile?: string; // Liedname
  levelRated?: number;
  levelInWindowRate?: number;
  levelSpreadDb?: number;
  finalHits?: number; // Endwert der Nachanalyse
  finalTotal?: number;
}

/** Erwartete Note eines Durchgangs für die Nachanalyse. */
export interface ReviewItemIn {
  midis: number[];
  timeMs?: number; // fällig um (Stream-Uhr, Anschlag inkl. Latenz); ohne: nur die Reihenfolge zählt
  atMs?: number; // live gewertet um (Stream-Uhr); schneidet bei gekürzter Aufnahme die nicht aufgenommenen Noten ab
  live: "hit" | "miss";
}

export interface ReviewPayload {
  run?: number; // Lauf-Nummer aus runRecordingStart (sonst der letzte Mitschnitt)
  mode: string;
  toleranceMs: number; // 0 = ohne Zeitbewertung
  items: ReviewItemIn[];
  liveHits: number;
  liveMisses: number;
}

export interface ReviewSummary {
  sessionId?: number;
  finalHits?: number;
  finalTotal?: number;
  liveHits?: number;
  liveTotal?: number;
  skipped?: boolean;
  error?: string;
}

export type ReviewVerdict = "hit" | "early" | "late" | "octave" | "wrong" | "missed";

export interface ReviewItem {
  midis: number[];
  timeSec?: number; // Aufnahme-Zeit
  live: "hit" | "miss";
  verdict: ReviewVerdict;
  segment: number; // -1 = verpasst
  timingErrorMs?: number;
}

export interface ReviewSegment {
  start: number;
  end: number;
  midi: number;
  cents: number;
  pick: boolean;
}

export interface Review {
  sessionId: number;
  mode: string;
  toleranceMs: number;
  durationSec: number;
  truncated: boolean;
  items: ReviewItem[];
  segments: ReviewSegment[];
  extra: number[]; // Segmente, die zusätzlich gespielt wurden (Fehlversuche)
  peaks: number[]; // Wellenform, 0–1
  liveHits: number;
  liveTotal: number;
  finalHits: number;
  finalTotal: number;
}

export interface StatsData {
  notes: NoteStatRow[];
  sessions: SessionRow[];
  confusions: { expectedMidi: number; playedMidi: number; count: number }[];
  levels?: { midi: number; avgDevDb: number; count: number }[]; // Ø Lautstärke-Abweichung je Ton
  error?: string;
}

/** Position der Liedwiedergabe im Kern; tick galt zur Stream-Zeit streamMs. */
export interface SongPosition {
  tick: number;
  streamMs: number;
  playing: boolean;
  halted: boolean; // Warte-Modus: hält an einer Note
  countIn: boolean;
  finished: boolean;
  pass: number; // Durchlauf beim Wiederholen
  released: number;
  latencyMs: number; // Ein- plus Ausgangslatenz des Geräts
}

export interface SoundFontInfo {
  name: string;
  path: string;
  builtin: boolean;
}

export interface SongFile {
  path: string;
  name: string;
  data?: string; // Base64
  error?: string;
}

export interface AttemptRecord {
  expectedMidi: number;
  string: number;
  fret: number;
  playedMidi?: number;
  cents?: number;
  reactionMs?: number;
  timingMs?: number;
  onsetType?: string;
  correct: boolean;
  noteTimeMs?: number; // Stream-Zeit des gewerteten Tons (nur für die Diagnose-Aufnahme)
  levelDb?: number; // Pegel des Treffers
  levelDevDb?: number; // Abweichung vom Bezug (nur mit Lautstärke-Bewertung)
  bar?: number; // Takt im Lied (0-basiert)
}

export interface BarStat {
  bar: number;
  attempts: number;
  hits: number;
}

export const api = {
  getAudioDevices: () => callNative<DeviceInfo>("getAudioDevices"),
  setAudioDevice: (cfg: Partial<DeviceConfig>) => callNative<DeviceInfo>("setAudioDevice", cfg),
  setInputGain: (db: number) => callNative<void>("setInputGain", db),
  getDeviceNotice: () => callNative<DeviceNotice>("getDeviceNotice"),
  /** Das neu eingesteckte Gerät als Eingang nehmen (Ergebnis zusätzlich als Event „switched“). */
  useNewDevice: () => callNative<DeviceInfo>("useNewDevice"),
  dismissNewDevice: () => callNative<void>("dismissNewDevice"),
  onAudioDevice: (fn: (e: AudioDeviceEvent) => void) => onEvent<AudioDeviceEvent>("audioDevice", fn),
  setMonitoring: (on: boolean, volumeDb: number) => callNative<void>("setMonitoring", on, volumeDb),
  setNoiseGate: (p: NoiseGateParams) => callNative<void>("setNoiseGate", p),
  getEffects: () => callNative<EffectChain>("getEffects"),
  getModules: () => callNative<ModulesInfo>("getModules"),
  addModuleFolder: () => callNative<ModulesInfo | null>("addModuleFolder"),
  removeModuleFolder: (path: string) => callNative<ModulesInfo>("removeModuleFolder", path),
  revealPath: (path: string) => callNative<boolean>("revealPath", path),
  openSupportPage: () => callNative<boolean>("openSupportPage"),
  /** Vollbild ohne Fensterleiste umschalten; liefert, ob jetzt Vollbild ist. */
  toggleFullscreen: () => callNative<boolean>("toggleFullscreen"),
  /** Installer bzw. Release-Seite des Projekts auf GitHub im Browser öffnen (andere Adressen lehnt der Kern ab). */
  openDownload: (url: string) => callNative<boolean>("openDownload", url),
  getRecordingInfo: () => callNative<RecordingInfo>("getRecordingInfo"),
  chooseRecordingFolder: () => callNative<{ folder: string } | null>("chooseRecordingFolder"),
  startCapture: (o: CaptureOptions) => callNative<{ base?: string; startMs?: number; error?: string }>("startCapture", o),
  stopCapture: () => callNative<CaptureResult>("stopCapture"),
  saveRecordingScore: (variant: string, base64: string) =>
    callNative<{ path?: string; error?: string }>("saveRecordingScore", variant, base64),
  getCourseProgress: () => callNative<{ progress?: CourseProgress[]; error?: string }>("getCourseProgress"),
  getPlugins: () => callNative<PluginState>("getPlugins"),
  scanPlugins: () => callNative<PluginState>("scanPlugins"),
  addPlugin: (id: string) => callNative<PluginState>("addPlugin", id),
  removePlugin: (slot: number) => callNative<PluginState>("removePlugin", slot),
  movePlugin: (slot: number, delta: number) => callNative<PluginState>("movePlugin", slot, delta),
  setPluginEnabled: (slot: number, on: boolean) => callNative<PluginState>("setPluginEnabled", slot, on),
  openPluginEditor: (slot: number) => callNative<PluginState>("openPluginEditor", slot),
  onPluginScan: (fn: (e: PluginScanEvent) => void) => onEvent<PluginScanEvent>("pluginScan", fn),
  /** Ganze Kette setzen (Reihenfolge, An/Aus, Werte); liefert die begrenzte Kette. */
  setEffects: (fx: EffectChain) => callNative<EffectChain>("setEffects", fx),
  /** Eigene Effektgeräte (*.json) aus dem Geräteordner. */
  getEffectDevices: () => callNative<{ folder: string; devices: DeviceFile[] }>("getEffectDevices"),
  /** Ein Reglerwert eines Moduls (schnell, ohne Neuaufbau: MIDI, Joystick). */
  setEffectParam: (id: string, key: string, value: number) => callNative<boolean>("setEffectParam", id, key, value),
  setEffectOn: (id: string, on: boolean) => callNative<boolean>("setEffectOn", id, on),
  getMidiInputs: () => callNative<MidiInputs>("getMidiInputs"),
  /** MIDI-Eingang zur Steuerung wählen ("" = aus). */
  setMidiInput: (id: string) => callNative<MidiInputs & { error?: string }>("setMidiInput", id),
  onMidiIn: (fn: (e: MidiInEvent) => void) => onEvent<MidiInEvent>("midiIn", fn),
  setDetectionConfig: (c: DetectionConfig) => callNative<void>("setDetectionConfig", c),
  getSettings: () => callNative<AppSettings>("getSettings"),
  getUiSettings: () => callNative<Record<string, unknown>>("getUiSettings"),
  setUiSetting: (key: string, value: unknown) => callNative<void>("setUiSetting", key, value),
  setInstrument: (id: string, minHz: number, maxHz: number) => callNative<AppSettings>("setInstrument", { id, minHz, maxHz }),
  onLevel: (fn: (e: LevelEvent) => void) => onEvent<LevelEvent>("level", fn),
  onPitch: (fn: (e: PitchEvent) => void) => onEvent<PitchEvent>("pitch", fn),
  onNote: (fn: (e: NoteEvent) => void) => onEvent<NoteEvent>("note", fn),
  onBeat: (fn: (e: BeatEvent) => void) => onEvent<BeatEvent>("beat", fn),
  /** Jeder Anschlag, auch ohne Tonhöhe (gedämpfte Saite); timeMs wie bei NoteEvent. */
  onOnset: (fn: (e: { timeMs: number }) => void) => onEvent<{ timeMs: number }>("onset", fn),
  /** Ende der klingenden Note (ca. 60 ms nach dem Verstummen erkannt); timeMs wie bei NoteEvent. */
  onNoteOff: (fn: (e: { timeMs: number }) => void) => onEvent<{ timeMs: number }>("noteOff", fn),
  onChord: (fn: (e: ChordEvent) => void) => onEvent<ChordEvent>("chord", fn),
  setExpectedNotes: (midis: number[]) => callNative<void>("setExpectedNotes", midis),
  statsStartSession: (s: { instrument: string; difficulty: string; mode: string; tempo: string; bpm: number;
                           dynamicsWindowDb?: number; source?: string; gpFile?: string; gpTrack?: number }) =>
    callNative<{ id?: number; error?: string }>("statsStartSession", s),
  statsAddAttempt: (sessionId: number, a: AttemptRecord) => callNative<void>("statsAddAttempt", sessionId, a),
  statsEndSession: (sessionId: number, r: { score: number; durationSec: number }) => callNative<void>("statsEndSession", sessionId, r),
  getStats: (instrument: string) => callNative<StatsData>("getStats", instrument),
  getSongStats: (instrument: string, gpFile: string, gpTrack: number) =>
    callNative<{ bars?: BarStat[]; error?: string }>("getSongStats", instrument, gpFile, gpTrack),
  clearStats: (instrument: string) => callNative<void>("clearStats", instrument),
  setMetronome: (m: { on: boolean; bpm: number; volumeDb: number; beatsPerBar: number }) => callNative<void>("setMetronome", m),

  startRecording: (sessionId: string, maxSec?: number) => callNative<boolean>("startRecording", sessionId, maxSec),
  stopRecording: () => callNative<{ durationSec: number; truncated: boolean }>("stopRecording"),
  songLoad: (song: { ppq: number; tempo: [number, number][]; events: [number, number, number, number][]; halts: number[] }) =>
    callNative<{ soundFont: boolean }>("songLoad", song),
  songSetHalts: (ticks: number[]) => callNative<void>("songSetHalts", ticks),
  songPlay: (withCountIn: boolean) => callNative<void>("songPlay", withCountIn),
  songPause: () => callNative<void>("songPause"),
  songSeek: (tick: number) => callNative<void>("songSeek", tick),
  songSetSpeed: (factor: number) => callNative<void>("songSetSpeed", factor),
  songSetRange: (startTick: number, endTick: number, loop: boolean, passes = 0) =>
    callNative<void>("songSetRange", startTick, endTick, loop, passes),
  songSetChannelGains: (gains: number[]) => callNative<void>("songSetChannelGains", gains),
  songSetMetronome: (on: boolean, gain: number) => callNative<void>("songSetMetronome", on, gain),
  songSetWaitMode: (on: boolean) => callNative<void>("songSetWaitMode", on),
  songSetReleased: (pass: number, n: number) => callNative<void>("songSetReleased", pass, n),
  onSongPosition: (fn: (p: SongPosition) => void) => onEvent<SongPosition>("songPosition", fn),
  getSoundFont: () => callNative<SoundFontInfo>("getSoundFont"),
  chooseSoundFont: () => callNative<SoundFontInfo | { error: string } | null>("chooseSoundFont"),
  resetSoundFont: () => callNative<SoundFontInfo>("resetSoundFont"),
  getStreamTime: () => callNative<{ streamMs: number; inputLatencyMs: number }>("getStreamTime"),
  openSongFile: (startDir?: string) => callNative<SongFile | null>("openSongFile", startDir ?? ""),
  readSongFile: (path: string) => callNative<SongFile | null>("readSongFile", path),
  saveDiagnostic: (log: unknown) => callNative<{ path?: string; error?: string }>("saveDiagnostic", log),
  /** Liefert die Lauf-Nummer des Mitschnitts (für reviewFinish). */
  runRecordingStart: () => callNative<number>("runRecordingStart"),
  reviewFinish: (sessionId: number | null, payload: ReviewPayload) => callNative<ReviewSummary>("reviewFinish", sessionId, payload),
  getReview: (sessionId: number) => callNative<Review | null>("getReview", sessionId),
  playReview: (sessionId: number, fromSec: number, toSec: number) => callNative<boolean>("playReview", sessionId, fromSec, toSec),
  stopReview: () => callNative<boolean>("stopReview"),
  getCalibration: () => callNative<CalibrationState>("getCalibration"),
  saveCalibrationTake: (info: SaveTakeInfo) => callNative<CalibrationTake>("saveCalibrationTake", info),
  deleteCalibrationTake: (id: string) => callNative<boolean>("deleteCalibrationTake", id),
  optimizeCalibration: () => callNative<OptimizeResult>("optimizeCalibration"),
  setDetectionTuning: (t: DetectionTuning | null) => callNative<CalibrationState>("setDetectionTuning", t),
  onCalibrationProgress: (fn: (e: { progress: number }) => void) => onEvent("calibrationProgress", fn),
  onCalibrationUpdated: (fn: () => void) => onEvent("calibrationUpdated", fn),
};

export { noteName } from "./music/names";
