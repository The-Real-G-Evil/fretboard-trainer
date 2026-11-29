# Fretboard Trainer – Anleitung

Version 00.00.07

Der Fretboard Trainer hilft dir, das Griffbrett zu lernen und Noten zu lesen. Du spielst auf deinem echten Instrument, die
App hört über dein Audio-Interface zu, erkennt jeden Ton und bewertet Tonhöhe, Oktave und Timing. Geübt wird mit
Zufallsnoten, Tonleitern oder Liedern aus Guitar-Pro-Dateien, wahlweise mit Wiedergabe des Lieds zum Mitspielen.

## Inhalt

1. [Installation](#1-installation)
2. [Erste Schritte](#2-erste-schritte)
3. [Üben](#3-uben)
4. [Tonleitern](#4-tonleitern)
5. [Lieder](#5-lieder)
6. [Song-Modus: mitspielen](#6-song-modus-mitspielen)
7. [Rhythmus](#7-rhythmus)
7a. [Kurse](#7a-kurse)
8. [Nachanalyse und Review](#8-nachanalyse-und-review)
9. [Statistik](#9-statistik)
10. [Effekte und Plugins](#10-effekte-und-plugins)
10a. [Aufnahme](#10a-aufnahme)
11. [Stimmgerät und Kalibrierung](#11-stimmgerat-und-kalibrierung)
12. [Tipps und Fehlerbehebung](#12-tipps-und-fehlerbehebung)
13. [Daten, Versionen, Lizenz](#13-daten-versionen-lizenz)

---

## 1. Installation

**Voraussetzungen**

- Windows 10 oder 11, 64 Bit, mit der Microsoft Edge WebView2 Runtime (bei Windows 11 vorhanden; bei Windows 10 mit
  Edge in aller Regel auch) – oder macOS ab 11 (Apple Silicon oder Intel) – oder Linux, 64 Bit (Ubuntu ab 22.04,
  Debian ab 12 oder vergleichbar)
- ein Audio-Interface mit Instrumenteneingang (oder ein anderer Eingang, an dem dein Instrument anliegt), unter
  Windows am besten mit ASIO®-Treiber des Herstellers
- Kopfhörer oder Lautsprecher am Ausgang des Interfaces

**Installieren unter Windows**

1. `FretboardTrainer-00.00.07-Setup.exe` starten.
2. Windows zeigt eventuell „Der Computer wurde durch Windows geschützt“ (das Installationsprogramm ist nicht signiert):
   *Weitere Informationen* → *Trotzdem ausführen*.
3. Dem Assistenten folgen. Die App wird für deinen Benutzer installiert, Administratorrechte sind nicht nötig.
4. Starten über das Startmenü (*Fretboard Trainer*) oder die Verknüpfung auf dem Desktop.

Deinstallieren: *Einstellungen → Apps → Fretboard Trainer → Deinstallieren*. Deine Einstellungen, Statistik und
Aufnahmen bleiben dabei erhalten (siehe [Daten](#13-daten-versionen-lizenz)).

**Installieren unter macOS**

1. `FretboardTrainer-00.00.07-macos.dmg` öffnen und *Fretboard Trainer* auf *Programme* ziehen.
2. Die App ist nicht bei Apple beglaubigt. Beim ersten Start deshalb im Finder mit Rechtsklick → *Öffnen* → *Öffnen*
   starten (ab macOS 15: *Systemeinstellungen → Datenschutz & Sicherheit → Trotzdem öffnen*).
3. Den Zugriff auf das **Mikrofon** erlauben – ohne ihn kommt kein Signal vom Audio-Interface an. Nachträglich:
   *Systemeinstellungen → Datenschutz & Sicherheit → Mikrofon*.

**Installieren unter Linux**

- Debian/Ubuntu: `sudo apt install ./FretboardTrainer-00.00.07-linux-amd64.deb`, danach im Startmenü *Fretboard
  Trainer* oder `fretboard-trainer` im Terminal.
- Andere Distributionen: `FretboardTrainer-00.00.07-linux-x86_64.tar.gz` entpacken und im entpackten Ordner
  `./fretboard-trainer` starten (oder per Doppelklick).
  Nötig sind WebKitGTK 4.1, GTK 3 und ALSA (für JACK zusätzlich die JACK-Bibliothek).

---

## 2. Erste Schritte

### Audio einrichten

*Einstellungen → Audio & Erkennung*:

1. **Treiber und Gerät** wählen. Unter Windows für die geringste Verzögerung **ASIO** mit dem Treiber deines
   Interfaces (z. B. „UMC ASIO Driver“ bei Behringer); ohne ASIO-Treiber *Windows Audio (Low Latency Mode)* oder
   *Windows Audio (Exclusive Mode)*, *DirectSound* nur, wenn nichts anderes geht. Unter ASIO stellst du Abtastrate
   und Puffergröße in der App ein; manche Treiber haben zusätzlich ein eigenes Einstellungsprogramm. Unter macOS gibt es nur *CoreAudio*,
   unter Linux *ALSA* oder *JACK* (JACK auch über PipeWire).
2. **Eingangskanal**: den Kanal, an dem dein Instrument steckt. **Ausgang**: Kopfhörer bzw. Lautsprecher.
3. **Puffergröße** so klein wie möglich, ohne dass es knackt (typisch 128–256 Samples).
4. **Eingangsverstärkung**: Spiel kräftig – die Pegelanzeige soll deutlich ausschlagen, aber nicht rot werden.
5. **Mithören** einschalten, wenn du dein Instrument über die App hören willst (z. B. mit Effekten). Wenn du es schon
   direkt über das Interface hörst, lass es aus.

**Eingang und Ausgang auf verschiedenen Geräten** (z. B. ein USB-Gitarrenkabel wie das Rocksmith Real Tone Cable als
Eingang, Kopfhörer am Rechner als Ausgang): Jedes Gerät hat seine eigene Uhr. Die App gleicht den Unterschied aus,
damit beim Mithören nichts knackt; unter dem Feld *Puffergröße* steht dann *Taktausgleich aktiv*. Den Pegel merkt sich
die App je Eingangsgerät.

**Audiogeräte erkennen** (Schalter unter *Audio & Erkennung*, standardmäßig an): Steckst du ein Audiogerät ein, fragt
die App oben auf der Seite, ob es der Eingang sein soll (*Verwenden* / *Nein*). Ziehst du den gewählten Eingang ab,
weicht sie auf das vorherige bzw. das Standardgerät aus und wechselt beim Wiedereinstecken von selbst zurück.
Ausgeschaltet bleibt die Geräteauswahl, wie du sie eingestellt hast.

**Eingangskanal je Gerät**: Die App merkt sich Pegel und Eingangskanal für jedes Gerät. Hat ein Gerät mehrere Kanäle,
prüft sie beim Auswählen kurz, ob der gewählte Kanal nur Rauschen liefert (das Rocksmith-Kabel z. B. meldet zwei
Kanäle, das Gitarrensignal liegt auf Kanal 2), und wechselt dann auf einen sauberen – mit Hinweis oben auf der Seite.
Wählst du den Kanal unter *Eingangskanal* selbst, gilt deine Wahl, und die App prüft dieses Gerät nicht mehr.
Die Nummer, die Windows manchen USB-Geräten bei jedem Einstecken voranstellt („2- …“), blendet die App aus.

### Instrument und Stimmung

Unter *Einstellungen → Audio & Erkennung* das **Instrument** wählen (Gitarre mit 6, 7 oder 8 Saiten, Bass mit 4, 5
oder 6 Saiten, Ukulele, Violine, Viola, Cello). Die **Stimmung** (Standard, Drop D, Es-Stimmung, …) und den **Notenschlüssel** stellst du auf der
Übungsseite unter *Übungsbereich & Stimmung* ein.

### Noisegate

Das Gate schaltet den Eingang stumm, solange du nicht spielst. So meldet die Erkennung kein Rauschen als Ton.
Stell die **Schwelle** knapp über das Grundrauschen: Hände vom Instrument, die Pegelanzeige beobachten, Schwelle etwas
darüber. Die Kalibrierung (siehe [Abschnitt 11](#11-stimmgerat-und-kalibrierung)) misst das auch automatisch.

### Erst einmal stimmen

Seite *Stimmgerät*: Saite anschlagen, Ton und Cent-Abweichung ablesen. Die App erwartet die Töne in der gewählten
Stimmung und mit richtiger Oktave.

---

## 3. Üben

Seite *Üben*. Oben wählst du **Stufe**, **Notenquelle** und **Spielmodus**, dann *Start*.

### Stufen

| Stufe | Hilfen | Töne | Standard-Spielmodus | Zeitfenster |
|---|---|---|---|---|
| Sehr leicht | Notenname, Griffstelle mit Finger auf dem Griffbrett | nur Stammtöne | Warten | ±¼ Schlag |
| Leicht | Notenname, Griffbrett mit allen Tonnamen zum Nachschlagen | nur Stammtöne | Warten | ±¼ Schlag |
| Mittel | keine | nur Stammtöne | Getaktet | ±¼ Schlag |
| Schwer | keine | auch ♯/♭ | Getaktet | ±0,15 Schlag |
| Hammer-ons und Pull-offs | keine | auch ♯/♭, ab und zu gebundene Noten | Getaktet | ±0,1 Schlag |

Die Oktave muss immer stimmen. Je höher die Stufe, desto mehr Punkte gibt es je Treffer (×1 bis ×2,5); dazu kommt eine
Combo für Treffer in Folge.

**Hammer-ons und Pull-offs:** Noten mit Bogen und „H“ bzw. „P“ werden ohne neuen Anschlag gespielt (aufschlagen bzw.
abziehen). Schlägst du sie trotzdem an, zählt der Ton, aber nur mit halben Punkten.

### Notenquellen

- **Zufall** – Töne aus deinem Übungsbereich (Saiten und Bünde unter *Übungsbereich & Stimmung*). Mit *Adaptiv*
  kommen Töne, die dir schwerfallen oder die du länger nicht geübt hast, öfter.
- **Tonleiter** – siehe [Abschnitt 4](#4-tonleitern).
- **Lied** – Töne einer Spur aus einer Guitar-Pro-Datei, siehe [Abschnitt 5](#5-lieder).

### Spielmodi

- **Warten** – die nächste Note erscheint erst, wenn du die aktuelle richtig gespielt hast. Gemessen werden Treffer,
  Fehler und deine Reaktionszeit.
- **Getaktet** – ein Metronom läuft (nach vier Schlägen Vorzähler); jede Note fällt auf einen Schlag. Eine Zeitleiste
  zeigt, wann die nächste dran ist. Treffer werden mit ihrer Abweichung in Millisekunden angezeigt. Tempo-Stufe
  (Ganze, Halbe, Viertel, Achtel) und BPM stellst du ein.
- **Rhythmus (Notenlängen)** – Töne mit echten Notenwerten und Pausen, siehe [Abschnitt 7](#7-rhythmus).
- **Lied mitspielen** / **Lied wartet auf dich** – nur mit einem Lied, siehe [Abschnitt 6](#6-song-modus-mitspielen).

*Nach Stufe* wählt den Modus passend zur Stufe; du kannst ihn jederzeit selbst festlegen.

### Weitere Schalter

- **Toleranz** (getaktet, Lied mitspielen): wie genau der Zeitpunkt getroffen werden muss. *Streng* verkleinert das
  Zeitfenster der Stufe, *Großzügig* vergrößert es (Faktor 1,5). Damit das Fenster bei hohem Tempo nicht zu schmal
  wird, hat es eine Mindestbreite: *Streng* ±60 ms, *Normal* ±100 ms, *Großzügig* ±150 ms (höchstens ±½ Schlag).
- **Timing-Ausgleich** (getaktet, Lied, Rhythmus): Werden deine Treffer durchweg als „zu spät“ (oder „zu früh“)
  gewertet, obwohl du genau spielst, hier ein paar Millisekunden ausgleichen – oder unter *Einstellungen →
  Kalibrierung → Timing messen* automatisch bestimmen lassen.
- **Lautstärke bewerten**: bewertet, wie gleichmäßig laut deine Anschläge sind. Treffer außerhalb des Fensters
  (z. B. ±6 dB) geben weniger Punkte, sind aber kein Fehler. *Automatisch enger* verkleinert das Fenster nach einem
  gleichmäßigen Durchgang.
- **Diagnose-Aufnahme**: speichert den Durchgang mit allen erkannten Tönen unter
  `Dokumente\Fretboard Trainer\Diagnose`. Hilfreich, um Erkennungsfehler zu melden.

---

## 4. Tonleitern

Notenquelle *Tonleiter*:

1. **Grundton** und **Tonleiter** wählen (Dur, Moll natürlich/harmonisch/melodisch, Dur- und Moll-Pentatonik, Blues,
   Dorisch, Phrygisch, Lydisch, Mixolydisch, Lokrisch, chromatisch).
2. **Reihenfolge**: *auf und ab*, *aufwärts*, *abwärts* oder *zufällig*.
3. **Umfang**: 1–3 Oktaven ab dem tiefsten Grundton im Übungsbereich oder *ganzer Bereich*; *Wiederholen* für endlos.

Das Griffbrett zeigt vorab alle Leitertöne im Übungsbereich, den Grundton hervorgehoben. Die App wählt Griffstellen,
die möglichst in einer Lage bleiben. Tipp: Den Übungsbereich auf eine Lage beschränken (z. B. Bund 5–8), dann übst du
genau diesen Fingersatz.

---

## 5. Lieder

Notenquelle *Lied* → *Lied öffnen …* und eine Guitar-Pro-Datei (.gp, .gpx, .gp5, .gp4, .gp3) wählen. Die zuletzt
geöffneten Lieder stehen in einer Liste.

- **Spur**: die App schlägt die passende Spur für dein Instrument vor; du kannst jede Spur wählen.
- **Taktbereich** und **Wiederholen**: nur einen Abschnitt üben, auf Wunsch in Schleife.
- **Stimmung übernehmen**: Ist die Spur für eine andere Stimmung geschrieben, bietet die App diese an.
- **Problemstellen**: Nach einigen Durchgängen nennt die App Takte mit vielen Fehlern; ein Klick übt den Takt mit
  Nachbartakten in Schleife.

Im Spielmodus *Getaktet* übst du die reine Tonfolge des Lieds (ohne Notenlängen); zum Üben im eigenen Tempo gibt es *Lied wartet auf dich* (siehe [Abschnitt 6](#6-song-modus-mitspielen)). Den Spielmodus *Warten* gibt es nur für Zufall und Tonleiter.

**Akkorde** stehen als Notenstapel mit Akkordsymbol (z. B. Am, G7) im System. Die App prüft jeden Akkordton einzeln:
bis *Leicht* genügt die Hälfte der Töne, bei *Mittel* darf einer fehlen, darüber müssen alle klingen. Fehlende Töne
werden genannt. Akkorde dürfen geschlagen werden (Strumming). Oktavverdopplungen (z. B. das hohe E im offenen E-Dur)
lassen sich nicht einzeln prüfen und zählen nicht mit.

---

## 6. Song-Modus: mitspielen

Mit einem Lied gibt es zwei weitere Spielmodi. Das Lied wird mit allen Spuren über dein Audio-Interface abgespielt,
Noten und Tabulatur deiner Spur laufen mit Cursor mit.

- **Lied mitspielen** – nach dem Vorzähler läuft das Lied durch; jede Note wird mit ihrer echten Länge im Zeitfenster
  bewertet.
- **Lied wartet auf dich** – die Wiedergabe hält an jeder Note deiner Spur an, bis du sie gespielt hast.

**Bedienung**

- **Toleranz** (bei *Lied mitspielen*): *Streng*, *Normal* oder *Großzügig*, siehe [Weitere Schalter](#weitere-schalter).
- *▶ Wiedergabe* / *❚❚ Pause*, *■ Stop* (zurück an den Anfang), *◀ Takt* / *Takt ▶* (mehrfach klicken = mehrere Takte).
- **Bereich**: den grünen (Start) und roten (Ende) Balken in den Noten ziehen oder mit *Start setzen* / *Ende setzen*
  und einem Klick in die Noten setzen. *Ganzes Lied* setzt zurück; *Wiederholen* mit Anzahl der Durchläufe.
- **Mischpult** unter den Noten: je Spur Lautstärke, Stumm (M) und Solo (S). Ein Klick auf einen Spurnamen macht sie
  zu deiner Übungsspur, ohne die Wiedergabe zu unterbrechen.
- **Metronom** zuschaltbar, Lautstärke für Metronom und Vorzähler einstellbar.

**Tempo**: 20–150 % des Liedtempos (Schieber oder −/+), auch während das Lied läuft.

**Tempo steigern**: Langsam anfangen und schneller werden. Einschalten, Schritt (+2/+5/+10 %), nötige Trefferquote
(80–100 %) und Zieltempo wählen. Nach jedem Durchlauf mit genug Treffern wird das Tempo erhöht. Am besten zusammen mit
*Wiederholen* auf einem kurzen Bereich.

**Klang**: Die App bringt einen einfachen Soundfont mit. Unter *Einstellungen → Audio & Erkennung → Klang der
Liedwiedergabe* kannst du eine eigene .sf2-Datei wählen (z. B. GeneralUser GS).

---

## 7. Rhythmus

Spielmodus *Rhythmus (Notenlängen)* mit Notenquelle *Zufall* oder *Tonleiter*: Bei jedem Start erzeugt die App eine
neue Übung mit echten Notenwerten und Pausen und spielt sie wie ein Lied ab (Noten, Tabulatur, Cursor, Vorzähler,
Metronom, Tempo und *Tempo steigern* wie im Song-Modus).

- **Rhythmus**: *einfach* (Ganze, Halbe, Viertel), *mittel* (dazu Achtel, punktierte Halbe, Pausen), *schwer* (dazu
  Sechzehntel, punktierte Viertel, Synkopen).
- **Takte**: 4, 8 oder 16. **BPM**: Tempo bei 100 %.
- Deine eigene Stimme klingt leise mit; im Mischpult kannst du sie lauter, leiser oder stumm schalten.

---

## 7a. Kurse

Seite *Kurse*: Übungsreihen (Kurse), die man aus Ordnern lädt – selbst erstellt oder von anderen weitergegeben.

- **Kursordner**: Der Standardordner ist `Dokumente\Fretboard Trainer\Module`; mit *Ordner hinzufügen …* kommen
  weitere dazu (z. B. ein Ordner mit eigenen Kursen). *Öffnen* zeigt den Ordner im Explorer, *Neu einlesen* sucht
  neue Kurse.
- **Kurs wählen**: Die Karten zeigen Lektionen, Übungen und wie viele davon geschafft sind (mindestens 90 % in einem
  Durchgang).
- **Anleitung**: Hat eine Übung eine Anleitung (Ziel, worauf du achten sollst, Tipp), lässt sie sich in der Übersicht
  unter der Übung aufklappen.
- **Üben**: Vor jeder Übung erscheint zuerst ihre Anleitungsseite – Beschreibung, Anleitung sowie Noten und
  Tabulatur der Übung (bei Liedausschnitten nur der geübte Taktbereich). *Weiter ▶* öffnet die Übung direkt mit
  Spielmodus, Tempo und *Tempo steigern* wie im Kurs vorgesehen; mit *▶ Wiedergabe* geht es los, das Tempo kannst du
  vorher ändern. Oben steht der Kurs mit Beschreibung der Übung, die Anleitung lässt sich aufklappen.
  *◀ Vorige* und *Nächste ▶* führen zur Anleitungsseite der vorigen bzw. folgenden Übung.

Wie man selbst Kurse erstellt, steht in der Datei `MODULE.md` (im Programmordner bzw. im Quellcode).

## 8. Nachanalyse und Review

Jeder Durchgang wird aufgenommen. Nach dem Ende wertet die App die Aufnahme noch einmal in Ruhe aus – mit Blick auf den
ganzen Durchgang. Das erkennt besonders schnelle Passagen zuverlässiger als die Live-Wertung.

Nach dem Durchgang steht auf der Übungsseite **„Live … % → Endwert … %“**. Die Statistik zeigt den Endwert ebenfalls.

**Review ansehen** (oder in der Statistik auf den Endwert klicken) zeigt die Wellenform der Aufnahme:

- oben die erwarteten Noten – grün Treffer, gelb zu früh/zu spät, rot falscher Ton oder Oktave, grauer Ring nicht
  gespielt;
- unten die erkannten Noten – orange: zusätzlich gespielt;
- ein Klick auf eine Stelle spielt sie über dein Audio-Interface ab; *■ Stopp* beendet das.

Die Liste darunter zeigt Fehler und Stellen, an denen Live-Wertung und Nachanalyse unterschiedlich urteilen.
Aufgehoben werden die Aufnahmen der letzten 25 Durchgänge.

Die Aufnahme eines Durchgangs endet nach 10 Minuten. Bei längeren Durchgängen zählt der Endwert nur die Noten, die
noch aufgenommen wurden; das Review zeigt dann „Aufnahme nach 10 min gekürzt“.

---

## 9. Statistik

Seite *Statistik* (für das gewählte Instrument):

- **Heatmap** der Trefferquote je Ton auf dem Griffbrett und im Notensystem (rot → gelb → grün; grau = noch nicht
  geübt);
- **schwächste Töne** mit Quote, Reaktionszeit bzw. Timing;
- **häufigste Verwechslungen** (welchen Ton du statt welchem spielst);
- **letzte Durchgänge** mit Stufe, Modus, Quote, Endwert, Punkten und Dauer.

*Statistik für … löschen* entfernt alle Daten des Instruments (nach Rückfrage).

---

## 10. Effekte und Plugins

Seite *Effekte*. Die Effekte wirken nur auf das **Mithören** (Mithören muss an sein) – die Tonerkennung bekommt immer
das unbearbeitete Signal, Lied und Metronom bleiben unverändert.

**Signalweg**: Die Seite zeigt den Weg des Signals als dicke Linie – links beginnt er beim Instrument (Gitarre bzw.
Bass), läuft durch die Effekte und endet rechts beim Lautsprecher. Passen nicht alle Effekte in eine Zeile, läuft die
Linie als Schlange weiter: am Zeilenende hinaus, eine Zeile tiefer wieder hinein und in Gegenrichtung weiter. Die
Effekte wirken in der Reihenfolge entlang der Linie. Im maximierten Fenster oder im Vollbild passen mehr in eine Zeile.

**Effekte zusammenstellen** (wie in einem Effekt-Rack):

- **Ein/Aus**: Schalter mit Leuchtpunkt im Kopf des Effekts.
- **Verschieben**: am Griff ⠿ auf einen anderen Effekt ziehen oder mit ◀ ▶ eine Stelle früher bzw. später.
- **Hinzufügen**: *+ Effekt hinzufügen* am Ende der Kette öffnet die Bibliothek mit **Geräten** und
  **Grundmodulen**. Derselbe Effekt darf mehrfach vorkommen (höchstens 16 Effekte).
- **Entfernen**: ✕ im Kopf des Effekts.

**Grundmodule** (alle Regler des Klangmodells):

| Modul | Was es macht |
|---|---|
| Kompressor | gleicht laute und leise Anschläge an, mehr Sustain |
| Overdrive | weiche Sättigung mit betonten Mitten; die Tiefen bleiben sauber |
| Distortion | kräftiger, asymmetrisch, Filter von dunkel bis offen |
| Fuzz | zwei harte Begrenzerstufen, viel Sustain, Klang mit Mittensenke |
| Equalizer | Bässe, Mitten (einstellbar), Höhen |
| Chorus, Phaser, Flanger | Schwebung, wandernde Auslöschungen, Düsenjet-Klang |
| Delay, Hall | Echo, Raum; klingen nach dem Ausschalten aus |
| Octaver | eine und zwei Oktaven tiefer, eine höher – einstimmig spielen |
| Wah-Wah | resonanter Filter; *Pedal* von Hand, mit *Auto* folgt es der Anschlagstärke (Auto-Wah) |
| Feedback | Rückkopplung zwischen Lautsprecher und Saite: Zuerst hörst du den Anschlag; klingt der Ton ab, schwingt sich ein Oberton auf und hält ihn. *Abstand* zum Lautsprecher (näher = stärker und schneller), *Stärke*, *Oberton* (Grundton, Oktave, Oktave + Quinte, zwei Oktaven), *Einsatz* (wie schnell es aufblüht), *Klang* (rund bis pfeifend). Ein neuer Anschlag beginnt von vorn, Abdämpfen der Saiten beendet das Feedback. |

Bei Overdrive, Distortion und Fuzz hält der *Clean-Anteil* beim Bass die Tiefen.

**Geräte** sind Grundmodule mit eigenem Namen, eigener Farbe und nur den wichtigsten Reglern – wie echte
Effektpedale. Eingebaut sind u. a. *Grüner Mittenschieber* (Overdrive), *Schwarze Säge* (Distortion), *Großer
Fuzzball*, *Bass-Druckmacher*, *Bass-Unterbau* (Octaver), *Weinender Fuß* (Wah), *Hüllkurven-Quak* (Auto-Wah),
*Düsenjet* (Flanger), *Oranger Wirbel* (Phaser), *Studio-Sustainer* (Kompressor) und *Bandecho*. Die Namen sind
eigene; die Beschreibung sagt, woran sich der Klang orientiert. **Eigene Geräte** legst du als JSON-Datei im Ordner
`Dokumente\Fretboard Trainer\Effektgeraete` an (*Ordner öffnen* unten in der Bibliothek, danach *Neu einlesen*);
das Format steht in `EFFEKTGERAETE.md` (im Programmordner bzw. im Quellcode).
Delay- und Hallfahnen klingen beim Ausschalten und beim Umstellen der Kette natürlich weiter.

**Pedalschaltungen (bauteilgenau)**: In der Bibliothek stehen außerdem echte Pedalschaltungen, nach Booster,
Overdrive, Distortion, Fuzz, Wah, Modulation (Phaser, Chorus, Tremolo), Dynamik (Kompressoren, Noisegate) sowie
Delay & Hall geordnet. Sie werden nicht nachgeahmt, sondern Bauteil für Bauteil nachgerechnet – Widerstände,
Kondensatoren, Dioden, Transistoren und Operationsverstärker wie auf dem Schaltplan. Die Regler sind die Potis des
Pedals; drehst du daran, verhält es sich wie das echte Gerät (auch per MIDI oder Joystick). Die Wah-Pedale haben eine echte Spule;
ihr Pedal-Regler lässt sich gut einem Joystick oder MIDI-Expression-Pedal zuordnen. Phaser und Tremolos haben ihren
eigenen Oszillator aus der Schaltung, Kompressoren regeln mit Steilheitsverstärker, JFET oder Lichtschranke (LED und
Fotowiderstand) wie das Original. Die Echo-Pedale und der Chorus enthalten einen Echo-Chip, der Hall ein fertiges
Hallmodul: Diese Bausteine sind nach ihrem Verhalten nachgebildet (Verzögerung wie im Datenblatt, je länger, desto
dunkler; beim Hall der Hall der App), alles um sie herum Bauteil für Bauteil. Ein Pedal braucht je
nach Schaltung etwa 1 bis 18 % eines Prozessorkerns; nur Pedale in der Kette werden berechnet. Beim Einsetzen dauert
es einen Moment, bis die Schaltung eingeschwungen ist (beim Noisegate wie beim Original einige Sekunden). Drehst du
einen Regler, fährt er in einem Bruchteil einer Sekunde auf den neuen Wert – so knackt es nicht.

**Presets**: Trocken, Clean mit Hall, Crunch, Lead, Ambient, Bass clean, Bass Drive – jedes Preset ist eine ganze
Kette mit Reihenfolge. Eigene Ketten speicherst du unter einem Namen (*Speichern*) und löschst sie mit *Preset
löschen*. *Alle aus* schaltet alle Effekte ab, die Kette bleibt stehen.

**Steuerung mit MIDI, Joystick und Tasten** (Karte *Steuerung* unter dem Signalweg): Regler, Ein/Aus und Presets
lassen sich von außen bedienen – mit einem MIDI-Controller oder MIDI-Fußschalter, mit einem Joystick, Gamepad oder
USB-Pedal (z. B. als Wah-Pedal) und mit Tastenkombinationen. Die Steuerung wirkt auf jeder Seite der App, also auch
beim Üben.

1. Für MIDI unter *MIDI-Eingang* das Gerät wählen (*Aktualisieren*, wenn es eben erst angesteckt wurde).
2. Unter *Ziel* wählen, was gesteuert werden soll: einen Regler eines Effekts, *An/Aus* eines Effekts, ein bestimmtes
   Preset oder *Nächstes Preset* / *Voriges Preset*.
3. *Lernen* klicken und dann den MIDI-Regler drehen, die Joystick-Achse bzw. das Pedal bewegen, die Gamepad-Taste
   drücken oder die Tastenkombination drücken. *Esc* bricht ab.

Regler lassen sich nur mit stufenlosen Quellen stellen (MIDI-Regler, Achsen, analoge Schultertasten); sie fahren den
ganzen Bereich des Reglers ab (bei Geräten den Bereich des Geräts). *umgekehrt* dreht die Richtung um, falls das Pedal
andersherum arbeitet. Schalter und Presets gehen mit allem; ein MIDI-Regler oder eine Achse schaltet, sobald die
Mitte überschritten wird (praktisch für MIDI-Fußschalter). Joysticks und Gamepads werden erst nach dem ersten
Tastendruck am Gerät erkannt – vor dem Lernen einmal eine Taste drücken. Beim Lernen einer Achse diese deutlich
bewegen (mindestens etwa ein Viertel des Wegs); wo sie gerade steht, zählt nicht. Beim Tippen in Eingabefeldern wirken
Tastenkombinationen nicht; *Alt+Enter* bleibt das Vollbild. Eine Zuordnung gilt für den Effekt in der Kette; fehlt er
nach einem Presetwechsel, ruht sie, bis er wieder da ist. ✕ entfernt eine Zuordnung. Beim Presetwechsel erscheint
kurz der Name des Presets.

**VST3-Plugins** (z. B. Guitar Rig, Effekte von Native Instruments oder anderen Herstellern):

1. *Plugins suchen* – durchsucht `C:\Program Files\Common Files\VST3`.
2. Ein Plugin wählen und *Einsetzen*. Es läuft nach den eigenen Effekten.
3. *Oberfläche* öffnet das Plugin in einem eigenen Fenster; dort stellst du es ein (z. B. ein Guitar-Rig-Preset).
4. Mit ▲/▼ die Reihenfolge ändern, mit dem Schalter umgehen, mit *Entfernen* herausnehmen.

Die Plugin-Kette samt Einstellungen jedes Plugins wird gespeichert und beim nächsten Start wiederhergestellt. Die
angezeigte Latenz der Plugins verzögert nur das Mithören, nicht die Bewertung.

---

## 10a. Aufnahme

Seite *Aufnahme*. Gestartet und beendet wird dort oder mit dem Knopf **● Aufnahme** oben rechts – der funktioniert
auf jeder Seite, du kannst also auch beim Üben oder Mitspielen aufnehmen. Während der Aufnahme zeigt er die Laufzeit.

**Ziele** – mehrere gleichzeitig möglich:

| Ziel | Was entsteht |
|---|---|
| WAV, FLAC | verlustfrei, 24 Bit, Abtastrate des Audiogeräts |
| Ogg Vorbis, MP3 | komprimiert, Bitrate wählbar (128–320 kbps); MP3 unter Windows über den Encoder von Windows, sonst über LAME |
| Guitar Pro | `.gp`-Datei aus den erkannten Tönen: Griffstellen, Notenlängen, Pausen, Hammer-ons |
| MIDI-Ausgang | jeder erkannte Ton geht sofort als MIDI-Note an ein MIDI-Gerät |

**Signal der Audiodateien**: *Trocken* (direkt vom Instrument, ohne Effekte – gut zum Weiterbearbeiten) und/oder
*Mit Effekten* (so, wie du es beim Mithören hörst, inklusive Plugins). Beides gewählt ergibt je Format zwei Dateien.
Metronom und Liedwiedergabe werden nicht mit aufgenommen.

**Guitar Pro**: Die Töne müssen auf Takte und Notenwerte gerundet werden. Dafür gibt es zwei Wege, auch beide zugleich
(dann zwei Dateien):

- *Am Metronom ausrichten*: Das Metronom läuft während der Aufnahme mit Tempo und Taktart deiner Wahl. Takt 1 beginnt
  mit dem betonten Schlag vor deinem ersten Ton – lass also ruhig einen Takt einzählen. Der Timing-Ausgleich der
  Übungsseite wird berücksichtigt.
- *Tempo schätzen*: frei gespielt, ohne Metronom; das Tempo wird aus deinen Anschlägen geschätzt. Bei sehr freiem
  Spiel wird das Notenbild entsprechend ungenau.

*Raster* legt die kleinste Notenlänge fest (Achtel oder Sechzehntel). Die Tonerkennung ist einstimmig; Akkorde werden
nicht übernommen.

**MIDI-Ausgang**: Gerät und Kanal wählen. Die Anschlagsstärke folgt der Lautstärke. Weil die Tonerkennung erst nach
dem Anschlag sicher ist, kommen die Noten etwas verzögert an – bei tiefen Basstönen spürbar. Für eine DAW auf demselben
Rechner brauchst du einen virtuellen MIDI-Port (z. B. das kostenlose loopMIDI).

**Ordner**: Standard ist `Dokumente\Fretboard Trainer\Aufnahmen`, änderbar mit *Ordner wählen …*. Die Dateien heißen
`Aufnahme <Datum> <Uhrzeit>`; nach dem Beenden listet die Seite sie mit *Im Ordner zeigen* auf.

---

## 11. Stimmgerät und Kalibrierung

**Stimmgerät**: zeigt Ton, Oktave und Abweichung in Cent.

**Kalibrierung** (*Einstellungen → Kalibrierung*): Die App lernt dein Instrument und deinen Anschlag kennen.

1. **Ruhe-Messung**: nicht spielen – die App misst das Grundrauschen und schlägt eine Gate-Schwelle vor.
2. **Übungen** (Einzeltöne, Lagen & Oktaven, Legato, Tempo & Wiederholungen): Die Übung erscheint als Noten und
   Tabulatur. Nach *Aufnahme starten* zählt das Metronom vier Schläge vor, dann wandert der Strich durch die Noten:
   Spiel jeden Ton, wenn der Strich ihn erreicht, und lass ihn klingen, bis der nächste kommt (bei den Leersaiten
   einen ganzen Takt lang). Am Ende der Noten wertet die App die Aufnahme aus. Das Griffbrett zeigt, wo die Töne
   liegen. Nimmst du dein Instrument mit einem Mikrofon ab, schalte das *Metronom* vor dem Start aus – der Vorzähler
   erscheint dann nur auf dem Bildschirm.
3. **Optimieren** (*Parameter optimieren*): Die App probiert viele Einstellungen der Erkennung an deinen Aufnahmen aus und schlägt die beste vor;
   übernommen wird erst nach deiner Bestätigung.
4. **Timing messen**: Tempo wählen, *Messung starten*, die Saiten mit der Greifhand abdämpfen und nach vier Klicks
   Vorzähler 16 Schläge lang genau auf den Klick anschlagen. Die App misst, wie weit deine Anschläge nach Abzug der
   Treiber-Latenz neben dem Klick liegen, und schlägt diesen Wert als *Timing-Ausgleich* vor (gilt für getaktetes
   Üben, Mitspielen und Rhythmus). Bei großer Streuung lieber noch einmal messen.

Kalibriere neu, wenn du Instrument, Tonabnehmer, Interface oder Eingangsverstärkung deutlich änderst.

---

## 12. Tipps und Fehlerbehebung

| Problem | Lösung |
|---|---|
| Kein Ton zu hören | Ausgang unter *Audio & Erkennung* prüfen; *Mithören* an? Lautstärke des Mithörens? |
| Es knackt oder setzt aus | Puffergröße erhöhen; große Plugin-Racks (Guitar Rig) brauchen Rechenleistung. |
| Spürbare Verzögerung beim Spielen | Windows: Treiber *ASIO* wählen; Linux: JACK; überall kleinere Puffergröße (z. B. 128 Samples). |
| ASIO-Gerät nicht wählbar oder stumm | Andere Programme, die das Interface per ASIO benutzen (DAW, Guitar Rig als eigenes Programm), schließen – viele ASIO-Treiber erlauben nur ein Programm gleichzeitig. |
| Töne werden nicht erkannt | Eingangsverstärkung erhöhen; Gate-Schwelle senken; Instrument und Stimmung prüfen; kalibrieren. |
| Falsche Töne/Oktaven werden erkannt | Stimmen; Gate-Schwelle etwas erhöhen (mitklingende Saiten); kalibrieren. |
| Treffer durchweg „zu spät“ | *Timing messen* in der Kalibrierung oder *Timing-Ausgleich* auf der Übungsseite anpassen. |
| Lied klingt nach billigem Synthesizer | Eigenen Soundfont wählen (*Klang der Liedwiedergabe*). |
| Lied lässt sich nicht öffnen | Nur Guitar-Pro-Dateien (.gp/.gpx/.gp3–.gp5) werden unterstützt. |
| App startet nach Einsetzen eines Plugins nicht mehr | Im Datenordner die Datei `plugin-rack.json` löschen. |

Erkennungsfehler melden: *Diagnose-Aufnahme* einschalten, den Fehler nachspielen und die Dateien aus
`Dokumente\Fretboard Trainer\Diagnose` mitschicken.

---

## 13. Daten, Versionen, Lizenz

**Datenordner** unter Windows `%APPDATA%\FretboardTrainer` (im Explorer in die Adresszeile eingeben), unter macOS
`~/Library/Application Support/FretboardTrainer`, unter Linux `~/.config/FretboardTrainer`:

| Datei/Ordner | Inhalt |
|---|---|
| `settings.xml` | Einstellungen |
| `stats.sqlite` | Statistik |
| `recordings\` | Aufnahmen und Nachanalyse der letzten 25 Durchgänge |
| `calibration\` | Kalibrier-Aufnahmen |
| `plugins.xml`, `plugin-rack.json` | gefundene Plugins, Plugin-Kette |

Diagnose-Aufnahmen liegen unter `Dokumente\Fretboard Trainer\Diagnose`.

**Versionen** haben die Form **VV.BB.II**: VV = öffentliche Versionen, BB = Beta-Versionen, II = interne Versionen.
00.00.07 ist die siebte interne Version. Die Version steht oben rechts in der App.

**Vollbild**: *Alt+Enter* oder der Knopf ⛶ oben rechts schaltet auf Vollbild ohne Fensterleiste und wieder zurück. Im
Vollbild und bei maximiertem Fenster nutzt die App die ganze Breite – die Noten zeigen dann mehr Takte je Zeile.

**Updates**: Beim Start fragt die App bei GitHub nach, ob es eine neuere Version gibt. Wenn ja, erscheint oben ein
Hinweis mit *⬇ Herunterladen*; der Knopf lädt den Installer für dein System im Browser herunter (Windows Setup.exe,
macOS .dmg, Linux .deb). Unter *Einstellungen → Version & Updates* stehen installierte und neueste Version,
*Jetzt prüfen* fragt sofort nach. Dort lässt sich die Prüfung beim Start abschalten. Ohne Internet bleibt der Hinweis
einfach aus.

**Sprache**: Deutsch oder Englisch, umschaltbar oben rechts neben der Version. Beim ersten Start richtet sich die
Sprache nach dem System. Notennamen folgen der Sprache (Deutsch H und B, Englisch B und B♭). Kurse erscheinen in der
Sprache, in der sie geschrieben sind.

**Unterstützen**: Unter *Einstellungen → Unterstützen* öffnet *Einen Kaffee spendieren* die Seite
[buymeacoffee.com/german_evil](https://buymeacoffee.com/german_evil) im Browser.

**Lizenz**: AGPLv3. Verwendet JUCE 8 (AGPLv3), alphaTab (MPL-2.0) mit der Schrift Bravura (SIL OFL 1.1) und dem
Soundfont Sonivox (Apache 2.0), TinySoundFont (MIT), SQLite (gemeinfrei), unter Windows das Steinberg ASIO SDK 2.3.4 (GPLv3) und unter Linux und macOS LAME (LGPL, MP3).
VST3 ist eine Marke der Steinberg Media Technologies GmbH.

![ASIO Compatible](docs/asio/asio-compatible-logo.png)

ASIO is a registered trademark of Steinberg Media Technologies GmbH.
