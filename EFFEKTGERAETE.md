# Effektgeräte erstellen

Ein **Effektgerät** ist ein Klangmodell der App (z. B. Overdrive, Delay, Wah-Wah) mit eigenem Namen, eigener Farbe
und eigenen Reglern: Man legt fest, welche Regler sichtbar sind, wie sie heißen, welchen Bereich sie haben und
welche Werte fest eingestellt bleiben. So entsteht z. B. aus dem Grundmodul *Phaser* ein Gerät mit nur einem
Regler *Speed*.

Eigene Geräte sind JSON-Dateien im Ordner `Dokumente\Fretboard Trainer\Effektgeraete` (macOS/Linux: `Dokumente`
bzw. `Documents` im Benutzerordner). Jede Datei ist ein Gerät. Auf der Seite *Effekte* erscheinen sie unter
*+ Effekt hinzufügen* → *Geräte*; dort öffnet *Ordner öffnen* den Ordner, *Neu einlesen* übernimmt Änderungen.
Ein Gerät weitergeben = die JSON-Datei weitergeben.

## Beispiel

```json
{
  "format": 1,
  "id": "mein-overdrive",
  "name": "Mein Overdrive",
  "author": "Max Muster",
  "description": "Weicher Overdrive mit betonten Mitten für Blues-Soli.",
  "color": "#2f9e5b",
  "model": "overdrive",
  "controls": [
    { "param": "gainDb", "label": "Drive", "min": 0, "max": 30, "default": 12 },
    { "param": "tone", "label": "Tone" },
    { "param": "levelDb", "label": "Level", "default": -4 }
  ],
  "fixed": { "blend": 0 }
}
```

| Feld | Pflicht | Bedeutung |
|---|---|---|
| `id` | empfohlen | Kennung: Kleinbuchstaben, Ziffern, Bindestrich (höchstens 48 Zeichen). Ohne `id` gilt der Dateiname. Gespeicherte Ketten und Presets merken sich das Gerät unter dieser Kennung – nach der Weitergabe nicht mehr ändern. |
| `name` | ja | Name des Geräts (höchstens 40 Zeichen) |
| `model` | ja | Klangmodell, siehe unten |
| `controls` | ja | sichtbare Regler in dieser Reihenfolge: `param` (Pflicht), `label` (Beschriftung, sonst die der App), `min`/`max` (Bereich, innerhalb des Modells), `default` (Startwert) |
| `fixed` | nein | feste Werte für Parameter, die keinen Regler haben; fehlt ein Wert, gilt der Startwert des Modells |
| `color` | nein | Farbe als `#rrggbb` (Kartenrand und Punkt in der Bibliothek) |
| `description`, `author` | nein | Beschreibung (erscheint in der Bibliothek und als Hinweis auf der Karte), Autor |

Werte außerhalb des Modellbereichs werden begrenzt; unbekannte Parameter und fehlerhafte Angaben zeigt die
Bibliothek unter *Hinweise zu Gerätedateien*, der Rest des Geräts bleibt nutzbar. Dateien über 64 KB werden nicht
gelesen.

## Klangmodelle und ihre Parameter

| `model` | Parameter (Bereich, Startwert) |
|---|---|
| `compressor` | `thresholdDb` (−60…0, −24), `ratio` (1…20, 4), `attackMs` (0,1…100, 5), `releaseMs` (10…1000, 150), `makeupDb` (0…24, 6) |
| `overdrive` | `gainDb` (0…40, 18), `tone` (0…1, 0,5), `levelDb` (−24…6, −6), `blend` (0…1, 0) – Begrenzung auf dem hochpassgefilterten Signal, die Tiefen laufen sauber daneben (betonte Mitten) |
| `distortion` | wie `overdrive` (Startwerte 26 / 0,55 / −10 / 0) – asymmetrisch und härter, `tone` wirkt als Filter von dunkel (500 Hz) bis offen (10 kHz) |
| `fuzz` | wie `overdrive` (Startwerte 30 / 0,5 / −12 / 0) – zwei harte Begrenzerstufen, `tone` blendet von Tiefpass zu Hochpass (Mittensenke) |
| `eq` | `bassDb` (−12…12, 0), `midDb` (−12…12, 0), `midHz` (200…4000, 800), `trebleDb` (−12…12, 0) |
| `chorus` | `rateHz` (0,1…5, 0,8), `depthMs` (0…10, 3), `mix` (0…1, 0,5) |
| `delay` | `timeMs` (20…2000, 350), `feedback` (0…0,95, 0,35), `mix` (0…1, 0,3) |
| `reverb` | `size` (0…1, 0,6), `damping` (0…1, 0,4), `mix` (0…1, 0,25) |
| `phaser` | `rateHz` (0,05…5, 0,5), `depth` (0…1, 0,7), `feedback` (0…0,9, 0,4), `mix` (0…1, 0,5) |
| `flanger` | `rateHz` (0,05…5, 0,25), `depthMs` (0…5, 2), `delayMs` (0,2…10, 1), `feedback` (−0,95…0,95, 0,5), `mix` (0…1, 0,5) |
| `octaver` | `dry` (0…1, 1), `down1` (0…1, 0,7), `down2` (0…1, 0), `up` (0…1, 0), `tone` (0…1, 0,5) |
| `wah` | `position` (0…1, 0,5), `resonance` (0,5…10, 4), `auto` (0…1, 0), `sensitivity` (0…1, 0,5), `levelDb` (−12…12, 0) |
| `feedback` | `distanceM` (0,2…5, 1), `amount` (0…1, 0,7), `harmonic` (1…4, 2), `bloomS` (0,1…5, 1,2), `tone` (0…1, 0,4) |

`blend` ist der Anteil des unverzerrten Signals (beim Bass für die Tiefen). Beim Wah ist `position` die
Pedalstellung (0 = Ferse, tief; 1 = Spitze, hoch); mit `auto` > 0 folgt die Stellung der Anschlagstärke (Auto-Wah).
Der Octaver arbeitet einstimmig: Akkorde ergeben keine sauberen Oktaven. Beim Feedback ist `distanceM` der Abstand
zum Lautsprecher in Metern (näher = stärker und schneller), `harmonic` der Oberton, auf dem es sich aufschwingt
(1 = Grundton, 2 = Oktave, 3 = Oktave + Quinte, 4 = zwei Oktaven), `bloomS` die Zeit bis zum vollen Feedback bei 1 m.

## Namen und Marken

Bitte eigene Namen verwenden. Gerätenamen und Logos von Herstellern sind meist geschützte Marken; in der
Beschreibung darf stehen, woran sich der Klang orientiert („angelehnt an klassische grüne Overdrive-Pedale“).
