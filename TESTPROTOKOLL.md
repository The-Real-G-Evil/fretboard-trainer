# Testprotokoll Fretboard Trainer

Stand: Version **00.00.07** (Phasen 1–9, mit ASIO). Getestet wird die mit dem Installer installierte App.

## So wird das Protokoll benutzt

- Reihenfolge einhalten: Die Bereiche bauen aufeinander auf (Audio → Erkennung → Üben → Lieder → Auswertung).
- Je Testfall ankreuzen: **OK**, **Fehler** oder **n. g.** (nicht getestet). Bei Fehler kurz notieren, *was* passiert
  ist und *was* erwartet war; Screenshot hilft.
- **Priorität:** A = Grundfunktion, ohne sie ist die App nicht benutzbar · B = wichtig · C = Feinschliff.
- **📼 Diagnose:** Bei so markierten Fällen vor dem Start *Diagnose-Aufnahme* einschalten. Die Aufnahme liegt danach
  unter `Dokumente/Fretboard Trainer/Diagnose/` (.wav + .json). Mit diesen Daten werden Schwellen der Erkennung
  abgestimmt – bitte den Dateinamen im Feld *Notiz* eintragen.
- Bei Fehlern, die die Erkennung betreffen (falscher Ton, Ton nicht erkannt, doppelt erkannt): wenn möglich mit
  Diagnose-Aufnahme wiederholen.

**Testumgebung** (einmal ausfüllen)

| | |
|---|---|
| Datum | |
| App-Version (oben rechts in der App) | |
| Windows-Version | |
| Audio-Interface / Treiber (ASIO?) | |
| Puffergröße / Abtastrate | |
| Instrument(e) und Stimmung | |
| Soundfont | |

---

## 0. Installation

### T-0.1 Installieren (A)
1. `FretboardTrainer-00.00.07-Setup.exe` starten (SmartScreen-Hinweis: *Weitere Informationen* → *Trotzdem ausführen*).
2. Assistent durchlaufen, Desktop-Verknüpfung anhaken, am Ende *Fretboard Trainer starten*.

Erwartet: Installation ohne Administratorrechte; Startmenü-Einträge *Fretboard Trainer* und *Anleitung*; App startet,
oben rechts steht **v00.00.07**.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-0.2 Anleitung (B)
1. Startmenü → *Fretboard Trainer* → *Anleitung*.

Erwartet: Anleitung öffnet sich im Browser, Inhaltsverzeichnis-Links springen an die richtigen Stellen; Beschreibungen
passen zur App (Beschriftungen, Abläufe).

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-0.3 Vorhandene Daten (B)
1. Falls schon eine Entwicklerversion benutzt wurde: Einstellungen, Statistik und Kalibrierung nach der Installation prüfen.

Erwartet: Einstellungen und Statistik aus `%APPDATA%\FretboardTrainer` werden weiterverwendet.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-0.4 macOS (B)
1. `FretboardTrainer-00.00.07-macos.dmg` öffnen, *Fretboard Trainer* auf *Programme* ziehen.
2. Erster Start per Rechtsklick → *Öffnen* (ab macOS 15: *Datenschutz & Sicherheit → Trotzdem öffnen*).
3. Mikrofon-Zugriff erlauben, unter *Audio & Erkennung* das Audio-Interface (CoreAudio) wählen und spielen.
4. Eine Aufnahme als MP3 erstellen.

Erwartet: Die App startet auf Apple Silicon und Intel, die Oberfläche ist vollständig (Noten, Griffbrett); nach der
Erlaubnis kommt das Signal an und Töne werden erkannt; die MP3-Datei lässt sich abspielen.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-0.5 Linux (B)
1. `sudo apt install ./FretboardTrainer-00.00.07-linux-amd64.deb`.
2. Über das Startmenü und im Terminal mit `fretboard-trainer` starten.
3. Unter *Audio & Erkennung* ALSA bzw. JACK wählen, spielen, eine Aufnahme als MP3 erstellen.

Erwartet: Die Installation zieht WebKitGTK und GTK nach; die App startet auf beiden Wegen mit vollständiger
Oberfläche; Töne werden erkannt; die MP3-Datei lässt sich abspielen.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 1. Audio und Grundlagen

### T-1.1 Gerät und Mithören (A)
1. *Einstellungen → Audio & Erkennung*: Gerät, Eingang, Ausgang wählen.
2. Instrument spielen, Mithören an/aus, Lautstärke ändern.

Erwartet: Instrument ist ohne hörbare Verzögerung zu hören; Pegelanzeige reagiert; Einstellungen bleiben nach Neustart erhalten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-1.1a ASIO (A)
1. *Treiber* **ASIO**, Gerät des Interfaces (z. B. *UMC ASIO Driver*), Abtastrate 48 kHz, Puffergröße 128 Samples.
2. Spielen, Mithören an; dann Puffergröße 64 und 256 ausprobieren; App neu starten.

Erwartet: ASIO-Logo und Markenhinweis unter *Treiber*; Instrument ist mit deutlich weniger Verzögerung zu hören als
mit *Windows Audio* (angezeigte Round-Trip-Latenz bei 128 Samples ca. 15 ms); kein Knacken; Einstellung bleibt nach dem
Neustart erhalten; Lied, Metronom und Review-Wiedergabe klingen ebenfalls über ASIO.

- [ ] OK  [ ] Fehler  [ ] n. g. — Latenz: ___ ms — Notiz:

### T-1.2 Noisegate (B)
1. Nicht spielen, Gate-Schwelle so einstellen, dass das Grundrauschen geschlossen ist.
2. Leise und laut spielen.

Erwartet: Gate öffnet bei jedem Anschlag, schließt in der Pause; kein Flattern.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-1.3 Stimmgerät (A)
1. Seite *Stimmgerät*, jede Saite einzeln anschlagen, dann eine Saite bewusst verstimmen.

Erwartet: richtiger Ton mit Oktave; Cent-Anzeige ruhig und plausibel; Verstimmung wird angezeigt.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-1.4 Kalibrierung (B)
1. Hinweis *Kalibrierung* öffnen, Grundrauschen messen.
2. Übung *Leersaiten* öffnen, *Aufnahme starten*, nach dem Vorzähler jede Saite spielen, wenn der Strich sie erreicht.
3. Eine weitere Übung mit ausgeschaltetem *Metronom* aufnehmen, danach *Optimieren*.

Erwartet: Übungen erscheinen als Noten und Tabulatur; vier Klicks Vorzähler, dann wandert der Strich gleichmäßig
durch die Noten (Leersaiten: ein Takt je Saite); am Ende der Noten wird die Aufnahme automatisch ausgewertet; ohne
Metronom zählt der Vorzähler nur sichtbar; Optimierung läuft durch und zeigt das Ergebnis; neue Werte gelten sofort.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 2. Üben mit Zufallsnoten

### T-2.1 Warte-Modus, Stufe Sehr leicht (A)
1. Stufe *Sehr leicht*, Quelle *Zufall*, Spielmodus *Nach Stufe*, *Start*.
2. 20 Noten spielen, dazwischen absichtlich 3 falsche Töne und 1 falsche Oktave.

Erwartet: Griffstelle mit Finger auf dem Griffbrett; nächste Note erst nach dem richtigen Ton; falsche Töne als Fehler, falsche Oktave mit Hinweis.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-2.2 Getaktet, Stufe Mittel (A)
1. Stufe *Mittel*, Tempo *Mittel*, 70 BPM, *Start*.
2. Eine Minute auf den Schlag spielen, einmal deutlich zu früh, einmal eine Note auslassen.

Erwartet: Vorzähler; Zeitleiste läuft; Treffer mit Abweichung in ms; *zu früh* und *verpasst* werden erkannt; Tendenz plausibel.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-2.3 Timing-Ausgleich (B)
1. Wie T-2.2. Werden alle Treffer gleich als „zu spät“ gewertet, Timing-Ausgleich anpassen.

Erwartet: Nach dem Ausgleich liegen genaue Anschläge bei ±20 ms.

- [ ] OK  [ ] Fehler  [ ] n. g. — Wert: ____ ms — Notiz:

### T-2.3a Timing messen (B)
1. *Einstellungen → Kalibrierung → Timing messen*, 80 BPM, *Messung starten*.
2. Saiten abdämpfen, nach dem Vorzähler 16 Schläge auf den Klick anschlagen.
3. Vorschlag übernehmen, danach T-2.2 wiederholen.

Erwartet: Vorzähler und Schlagzähler laufen; jeder Anschlag erscheint als Balken; am Ende Mittelwert, Streuung und
mindestens 14 von 16 erkannten Schlägen; nach dem Übernehmen steht der Wert beim Üben unter *Timing-Ausgleich* und
genaue Anschläge liegen bei ±20 ms.

- [ ] OK  [ ] Fehler  [ ] n. g. — Wert: ____ ms, Streuung ____ ms — Notiz:

### T-2.4 Vorzeichen, Stufe Schwer (B)
1. Stufe *Schwer*, getaktet. Töne mit ♯ und ♭ spielen.

Erwartet: Vorzeichen im System richtig; enharmonische Schreibweise (z. B. G♯/A♭) wird beide Male als richtig erkannt.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-2.5 Stufe Hammer-ons und Pull-offs 📼 (A)
1. Diagnose-Aufnahme an. Stufe *Hammer-ons und Pull-offs*, Warte-Modus.
2. Gebundene Noten (H/P-Bogen) gebunden spielen; zweimal absichtlich anschlagen statt binden.

Erwartet: gebunden gespielte Noten zählen voll; angeschlagen statt gebunden: Treffer mit Hinweis und halben Punkten; keine Doppel-Erkennung.

- [ ] OK  [ ] Fehler  [ ] n. g. — Diagnose-Datei: — Notiz:

### T-2.6 Lautstärke bewerten (C)
1. *Lautstärke bewerten* an, Fenster ±6 dB, Warte-Modus, 30 Noten gleichmäßig, dann einige deutlich lauter/leiser.

Erwartet: Abweichungen werden angezeigt; außerhalb des Fensters ¾ der Punkte; *automatisch enger* verkleinert das Fenster nach einem guten Durchgang.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-2.7 Adaptiv (C)
1. Mehrere Durchgänge mit *Adaptiv*; einen Ton absichtlich oft falsch spielen.

Erwartet: dieser Ton kommt in späteren Durchgängen spürbar öfter.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 3. Tonleiter-Trainer

### T-3.1 Auswahl und Anzeige (A)
1. Quelle *Tonleiter*, Grundton A, *Moll-Pentatonik*, Umfang 1 Oktave.
2. Danach F-Dur und D-Dur wählen.

Erwartet: Tonnamen richtig (A C D E G; F-Dur mit B; D-Dur mit F♯ und C♯); Griffbrett zeigt alle Leitertöne im Übungsbereich, Grundton hervorgehoben.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-3.2 Auf und ab, Griffstellen (A)
1. *Auf und ab*, Wiederholen an, Übungsbereich z. B. Bund 5–8, Warte-Modus *Sehr leicht*.

Erwartet: Tonfolge aufwärts und wieder abwärts, Grundton beim Wiederholen nicht doppelt; Griffstellen in einer Lage ohne unnötige Sprünge.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-3.3 Zufällige Reihenfolge, getaktet (B)
1. Reihenfolge *zufällig*, Spielmodus *Getaktet*.

Erwartet: nur Leitertöne, Schreibweise passend zur Tonart; Statistik zeigt den Durchgang als „Tonleiter …“.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 4. Lieder (Guitar Pro) ohne Notenlängen

### T-4.1 Laden und Spurwahl (A)
1. *Lied öffnen …* mit einer .gp5/.gpx-Datei; Spur wechseln; App neu starten.

Erwartet: Lied wird geladen; passende Spur zum Instrument vorgeschlagen; zuletzt geöffneter Ordner und Liste „zuletzt geöffnet“ bleiben nach Neustart.

- [ ] OK  [ ] Fehler  [ ] n. g. — Datei: — Notiz:

### T-4.2 Tonfolge mit Akkorden, Warte-Modus 📼 (A)
1. Diagnose-Aufnahme an. Lied mit Akkorden, Spielmodus *Getaktet*, Stufe *Mittel*.
2. Akkorde vollständig spielen; einmal einen Akkordton auslassen; einmal geschlagen (Strumming) spielen.

Erwartet: Akkord als Notenstapel mit Akkordsymbol und Griff; vollständig = Treffer; ein fehlender Ton bei *Mittel* noch Treffer mit „x von y Tönen“; zwei fehlende = „Akkord unvollständig – es fehlt …“; Strumming zählt als ein Anschlag.

- [ ] OK  [ ] Fehler  [ ] n. g. — Diagnose-Datei: — Notiz:

### T-4.3 Problemstellen (C)
1. Mehrere Durchgänge mit einem Lied; danach die vorgeschlagenen Problemstellen anklicken.

Erwartet: schwache Takte werden genannt; Klick setzt den Taktbereich mit Takt davor/danach.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 5. Song-Modus (Wiedergabe mit Notenlängen)

### T-5.1 Wiedergabe und Mischpult (A)
1. Spielmodus *Lied mitspielen*, *Start*, *▶ Wiedergabe*.
2. Spuren stumm/solo schalten, Lautstärken ändern, Übungsspur wechseln.

Erwartet: alle Spuren über das Audio-Interface hörbar; Cursor und Autoscroll laufen mit; Mischpult wirkt sofort; Spurwechsel ohne Unterbrechung.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.2 Bewertung beim Mitspielen (A)
1. Einen Abschnitt mitspielen, einige Noten bewusst auslassen.

Erwartet: Treffer mit ms-Abweichung, ausgelassene als *Verpasst*; Abweichungen plausibel (sonst Timing-Ausgleich prüfen).

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.2a Toleranz und Tonwiederholungen 📼 (A)
1. *Lied mitspielen*, eine Stelle mit gleichen Achteln auf einer tiefen Saite (z. B. E- oder A-Saite), Tempo 100 %.
2. *Toleranz* nacheinander auf *Streng*, *Normal* und *Großzügig* stellen und dieselbe Stelle spielen.

Erwartet: jede wiederholte Note zählt einzeln (keine „Verpasst“ bei sauber gespielten Wiederholungen); mit *Großzügig*
werden knapp zu frühe/späte Anschläge noch als Treffer gewertet, mit *Streng* nicht; die Einstellung bleibt nach einem
Neustart erhalten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.3 Bedienung: Stop, Takt vor/zurück, Bereich (B)
1. *Stop*, *◀ Takt*/*Takt ▶* mehrfach, grünen und roten Balken ziehen bzw. per Button setzen, *Ganzes Lied*.

Erwartet: Stop springt an den Bereichsanfang, Knopf zeigt wieder *Wiedergabe*; Takt-Sprünge summieren sich; Bereich wirkt sofort, Ansicht springt nicht.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.4 Tempo während der Wiedergabe (A)
1. Wiedergabe starten, Tempo mit −/+ und Schieber ändern (z. B. 60 % → 85 %).

Erwartet: Lied läuft ohne Unterbrechung im neuen Tempo weiter; BPM-Anzeige stimmt; Bewertung bleibt plausibel.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.5 Tempo steigern (A)
1. Bereich von 2–4 Takten, *Wiederholen* endlos, Tempo 60 %, *Tempo steigern* an (+5 %, ab 90 % Treffer, bis 100 %).
2. Mehrere Durchläufe gut spielen, einen absichtlich schlecht.

Erwartet: nach guten Durchläufen +5 % mit Meldung; nach dem schlechten bleibt das Tempo; bei 100 % „Zieltempo erreicht“.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.6 Lied wartet auf dich (A)
1. Spielmodus *Lied wartet auf dich*, auch Stellen mit Akkorden.

Erwartet: Wiedergabe hält an jeder eigenen Note bzw. jedem Akkord, läuft nach dem richtigen Ton/Akkord weiter; Einzeltöne am Akkord lösen nichts aus.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-5.8 Akkorde beim Mitspielen 📼 (B)
1. Diagnose-Aufnahme an. Lied mit Akkorden, *Lied mitspielen*, Stufe *Mittel*.

Erwartet: vollständig gespielte Akkorde zählen als Treffer, unvollständige werden mit „es fehlt …“ gemeldet; ein
Akkord wird erst nach dem Ergebnis der Akkordprüfung (kurz nach dem Fenster) als verpasst gewertet.

- [ ] OK  [ ] Fehler  [ ] n. g. — Diagnose-Datei: — Notiz:

### T-5.7 Metronom und Soundfont (C)
1. Metronom an/aus, Lautstärke ändern; eigenen Soundfont wählen, App neu starten.

Erwartet: Metronom und Vorzähler in der eingestellten Lautstärke; Soundfont bleibt nach Neustart gewählt.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 6. Spielmodus Rhythmus und Kurse

### T-6.1 Rhythmus-Übung erzeugen (A)
1. Stufe *Mittel*, Quelle *Zufall*, Spielmodus *Rhythmus (Notenlängen)*, Rhythmus *einfach*, 8 Takte, 60 BPM, *Start*.
2. *Beenden*, Rhythmus *mittel* und *schwer* je einmal starten.

Erwartet: Noten und Tab mit passenden Notenwerten (einfach: Ganze/Halbe/Viertel; mittel: + Achtel, Pausen; schwer: + Sechzehntel, Punktierungen); jeder Start erzeugt eine neue Übung.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-6.2 Rhythmus spielen 📼 (A)
1. Diagnose-Aufnahme an. Übung *mittel* mit Vorzähler mitspielen.

Erwartet: Bewertung jeder Note im Zeitfenster der Stufe; Pausen werden nicht als verpasst gewertet; Tempo und *Tempo steigern* funktionieren wie im Song-Modus.

- [ ] OK  [ ] Fehler  [ ] n. g. — Diagnose-Datei: — Notiz:

### T-6.3 Rhythmus mit Tonleiter (B)
1. Quelle *Tonleiter* (z. B. A Moll-Pentatonik, auf und ab), Spielmodus *Rhythmus*.

Erwartet: Tonleiter in Reihenfolge mit Rhythmus; Statistik zeigt „Rhythmus“ mit der Tonleiter.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-6.4 Stufen ohne Ultra (B)
1. Stufenauswahl ansehen; mit Quelle *Lied* die Spielmodus-Liste öffnen.

Erwartet: fünf Stufen, die letzte heißt *Hammer-ons und Pull-offs*; *Rhythmus* wird nur ohne Lied angeboten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-6.5 Kurse (A)
1. Seite *Kurse* → *Ordner hinzufügen …* → einen Ordner mit Kursen wählen.
2. Kurs anklicken, bei einer Übung *Üben*; auf der Anleitungsseite *Weiter ▶*; auf der Übungsseite *Nächste ▶* und
   *Kursübersicht* benutzen.
3. Eine Übung mit mindestens 90 % abschließen, zurück zur Kursübersicht; App neu starten.

Erwartet: Kurse mit Lektionen und Übungen erscheinen; *Üben* zeigt zuerst die Anleitungsseite, *Weiter ▶* die
Übung direkt mit Noten, Tabulatur und Mischpult (ohne Zwischenseite *Übung starten*), Spielmodus und Tempo aus dem Kurs; die Wiedergabe beginnt erst mit *▶ Wiedergabe*, oben steht der Kurs-Kasten;
*Nächste ▶* führt wieder zur Anleitungsseite; geschaffte Übung hat ein ✓ und die beste Quote; Kursordner und zuletzt
geübte Übung bleiben nach dem Neustart erhalten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-6.5a Anleitung vor der Übung (A)
1. Einen Kurs öffnen, dessen Übungen eine Anleitung (`guide`) haben, in der Übersicht bei einer Übung *Anleitung* aufklappen.
2. *Üben*: Anleitungsseite lesen; eine Übung öffnen, die nur einen Taktbereich (`bars`) eines Lieds übt.
3. Auf der Übungsseite im Kurs-Kasten *Anleitung* aufklappen; *◀ Vorige* und *Nächste ▶* auf beiden Seiten benutzen.

Erwartet: Anleitungsseite zeigt Beschreibung, Ziel, „Darauf achten“, Tipp sowie Noten **und** Tabulatur; beim
Liedausschnitt nur dessen Taktbereich; jede Übung zeigt die Anleitungsseite jedes Mal (auch über Vorige/Nächste);
Übungen ohne Anleitung zeigen Beschreibung und Noten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-6.6 Eigenen Kurs erstellen (B)
1. Nach `MODULE.md` einen kleinen Kurs mit einer alphaTex-Übung im Standardordner anlegen, *Neu einlesen*.
2. In der `module.json` absichtlich einen Fehler einbauen (z. B. Datei `../x.tex`).

Erwartet: Kurs erscheint und lässt sich üben; der Fehler wird unter *Hinweise zur module.json* gemeldet, der Rest bleibt nutzbar.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 7. Nachanalyse und Review

### T-7.1 Endwert nach dem Durchgang (A)
1. Einen getakteten Durchgang (1–2 min) spielen, *Beenden*.

Erwartet: „Nachanalyse der Aufnahme läuft …“, danach „Live x % → Endwert y %“ innerhalb weniger Sekunden; Werte plausibel.

- [ ] OK  [ ] Fehler  [ ] n. g. — Live: ___ % Endwert: ___ % — Notiz:

### T-7.2 Schnelle Passage (A)
1. Getaktet, Tempo *Sehr schnell* (Achtel) oder ein schnelles Lied, bis die Live-Erkennung Noten verpasst.

Erwartet: Endwert erkennt mehr gespielte Noten als live (Endwert ≥ Live bei sauberem Spiel).

- [ ] OK  [ ] Fehler  [ ] n. g. — Live: ___ % Endwert: ___ % — Notiz:

### T-7.3 Review ansehen und anhören (A)
1. *Review ansehen*; auf Markierungen und Zeilen klicken; *nur Fehler* aus- und einschalten.

Erwartet: Wellenform mit farbigen Markierungen (grün/gelb/rot/grau) und erkannten Noten darunter; Klick spielt die Stelle über das Audio-Interface ab; *Stopp* beendet die Wiedergabe.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-7.3a Endwert bei „Lied wartet auf dich“ und langen Durchgängen (A)
1. *Lied wartet auf dich*, einige Takte spielen, beenden; gleich danach erneut starten und wieder beenden.
2. Einen Durchgang länger als 10 Minuten spielen (z. B. Bereich mit *Wiederholen* endlos), beenden.

Erwartet: zu 1. Endwert liegt nahe am Live-Wert (nicht 0 %), auch beim direkt folgenden Durchgang; zu 2. Review
meldet „Aufnahme nach 10 min gekürzt“, der Endwert zählt nur die ersten 10 Minuten und liegt nahe am Live-Wert.

- [ ] OK  [ ] Fehler  [ ] n. g. — Live: ___ % Endwert: ___ % — Notiz:

### T-7.4 Review aus der Statistik (B)
1. *Statistik → Letzte Durchgänge*, auf einen Endwert klicken.

Erwartet: Review des Durchgangs öffnet sich; ältere Durchgänge (ab dem 26.) haben keine Aufnahme mehr.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 8. Statistik und Einstellungen

### T-8.1 Statistik (B)
1. *Statistik* öffnen, Heatmaps, Verwechslungen und Durchgänge ansehen.

Erwartet: Durchgänge aller Modi erscheinen (warten, getaktet, Lied, Rhythmus, Tonleiter) mit Quote, Endwert und Dauer; Heatmap passt zum Gespielten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-8.2 Einstellungen bleiben erhalten (B)
1. Stufe, Quelle, Tonleiter, Rhythmus-Einstellungen, Song-Tempo, Tempo steigern, Mischpult, Stimmung ändern; App neu starten.

Erwartet: alles ist wie vor dem Neustart.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-8.3 Stimmung und Instrument (B)
1. Instrument wechseln (Gitarre ↔ Bass), Stimmung z. B. Drop D, ein Lied in anderer Stimmung laden.

Erwartet: Übungsbereich und Erkennung passen sich an; *Stimmung übernehmen* wird angeboten.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-8.4 Sprache (B)
1. Oben rechts *English* wählen, alle Reiter durchsehen; Statistik öffnen; App neu starten; zurück auf *Deutsch*.

Erwartet: alle Texte der App sind englisch (Kursinhalte bleiben, wie sie geschrieben sind); Notennamen zeigen B statt H
und B♭ statt B; nach dem Neustart ist Englisch noch eingestellt; Dateidialoge haben englische Titel.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-8.5 Unterstützen (C)
1. *Einstellungen → Unterstützen* → *Einen Kaffee spendieren*.

Erwartet: buymeacoffee.com/german_evil öffnet sich im Standardbrowser.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-1.5 Audiogeräte ein- und ausstecken (A)
1. *Audiogeräte erkennen* an. Ein zweites Audiogerät einstecken (z. B. USB-Interface oder USB-Gitarrenkabel).
2. Im Hinweis *Verwenden*; spielen; Pegel einstellen. Dann das Gerät abziehen und wieder einstecken.
3. Ein Gerät einstecken und *Nein* wählen; *Audiogeräte erkennen* ausschalten und erneut ein- und ausstecken.
4. Unter *Windows Audio* Eingang und Ausgang auf verschiedene Geräte stellen, 5 Minuten mithören.

Erwartet: Hinweis „Neues Audiogerät erkannt“ erscheint wenige Sekunden nach dem Einstecken; nach *Verwenden* ist es
der Eingang; beim Abziehen weicht die App auf das vorherige Gerät aus und wechselt beim Einstecken zurück; der Pegel
bleibt je Gerät erhalten; nach *Nein* bzw. ausgeschaltet kein Hinweis und kein Wechsel; mit getrennten Geräten steht
*Taktausgleich aktiv* in den Einstellungen und das Mithören knackt nicht.
Mit dem Rocksmith-Kabel: Hinweis „Kanal 1 … liefert nur Rauschen – die App verwendet jetzt Kanal 2“, danach sauberer
Klang; nach dem Wiedereinstecken (andere Windows-Nummer) bleiben Kanal und Pegel erhalten, der Name erscheint ohne
Nummer; wählst du den Kanal selbst, bleibt er so.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-8.5a Vollbild und breites Fenster (B)
1. Fenster maximieren, dann *Alt+Enter*, dann wieder *Alt+Enter*; zusätzlich den Knopf ⛶ oben rechts benutzen.

Erwartet: maximiert nutzt der Inhalt die ganze Breite (Lied: mehr Takte je Zeile); Vollbild ohne Fensterleiste über
den ganzen Bildschirm; zurück in die vorherige Fenstergröße.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-8.6 Update-Prüfung (B)
1. Eine ältere Version installieren (oder vor dem Erscheinen einer neuen Version testen) und starten.
2. *Herunterladen* im Hinweis; *Einstellungen → Version & Updates* → *Jetzt prüfen*.
3. *Beim Start automatisch prüfen* ausschalten, App neu starten; ohne Internet starten.

Erwartet: Hinweis „Eine neue Version ist verfügbar“ oben; *Herunterladen* lädt im Browser den Installer für das
System (Setup.exe/.dmg/.deb); Einstellungen zeigen installierte und neueste Version; ausgeschaltet bzw. offline
erscheint kein Hinweis und keine Fehlermeldung.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 9. Effekte (Phase 9)

### T-9.1 Presets und Klang (A)
1. Mithören an. Seite *Effekte*, nacheinander die Presets *Clean mit Hall*, *Crunch*, *Lead*, *Ambient* (Gitarre)
   bzw. *Bass clean*, *Bass Drive* (Bass) wählen und spielen.

Erwartet: jedes Preset klingt deutlich anders und brauchbar; kein Knacken beim Umschalten; keine hörbare zusätzliche Verzögerung.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.1a Signalweg und Zusammenstellen (A)
1. Seite *Effekte*: Fenster normal, dann maximiert, dann Vollbild (Alt+Enter); mit Strg+Mausrad zoomen.
2. Über *+ Effekt hinzufügen* einen Fuzz und einen zweiten Delay hinzufügen; einen Effekt mit ✕ entfernen.
3. Einen Effekt am Griff ⠿ an eine andere Stelle ziehen, einen weiteren mit ◀ ▶ verschieben; App neu starten.

Erwartet: Linie vom Instrument (Gitarre bzw. Bass) durch alle Effekte zum Lautsprecher, bei mehreren Zeilen als
Schlange mit Wenden außen am Rand; bei jeder Größe und Zoomstufe sind alle Schieberegler sichtbar und gut zu bedienen;
hinzugefügte, entfernte und verschobene Effekte wirken sofort hörbar in der neuen Reihenfolge (z. B. Verzerrung vor
bzw. nach dem Delay); eine laufende Delay-Fahne bricht beim Verschieben nicht ab; nach dem Neustart ist die Kette
unverändert; frühere eigene Presets lassen sich weiter laden.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.1b Neue Effekte und Geräte (A)
1. Grundmodule *Phaser*, *Flanger*, *Octaver*, *Wah-Wah* und *Feedback* hinzufügen und einzeln spielen; beim Wah *Pedal* von 0 bis
   100 % fahren, dann *Auto* hochdrehen und unterschiedlich fest anschlagen; beim Octaver einzelne tiefe Töne spielen.
2. Overdrive, Distortion und Fuzz nacheinander mit gleichem Gain vergleichen.
3. Aus der Bibliothek einige Geräte hinzufügen (z. B. *Grüner Mittenschieber*, *Bass-Unterbau*, *Oranger Wirbel*).
4. *Ordner öffnen*, dort eine Gerätedatei nach `EFFEKTGERAETE.md` anlegen (auch eine absichtlich fehlerhafte),
   *Neu einlesen*; Kette als Preset speichern, App neu starten, Gerätedatei löschen, neu einlesen.

Erwartet: Phaser wirbelt, Flanger klingt nach Düsenjet, Octaver liefert saubere tiefe Oktaven (bei Akkorden ungenau),
Wah öffnet von dunkel nach hell, Auto-Wah folgt dem Anschlag; beim Feedback ist erst der Anschlag zu hören, beim
Abklingen schwingt sich der eingestellte Oberton auf (näher = stärker und schneller), Abdämpfen beendet es sofort; die drei Verzerrer klingen deutlich verschieden
(Overdrive mit sauberen Tiefen, Distortion rau mit Filter, Fuzz dick mit Mittensenke); Geräte erscheinen mit Name,
Farbrand und nur ihren Reglern; das eigene Gerät erscheint unter *Geräte*, die fehlerhafte Datei unter *Hinweise zu
Gerätedateien*; nach dem Neustart ist die Kette mit den Geräten unverändert; ist die Gerätedatei gelöscht, zeigt die
Karte „Gerät nicht gefunden“ und alle Regler des Grundmoduls, der Klang bleibt.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.1d Pedalschaltungen (A)
1. *Effekte* → *+* → unter *Pedalschaltungen (bauteilgenau)* je ein Pedal aus Overdrive, Distortion und Fuzz einsetzen,
   einzeln einschalten und spielen; alle Regler ganz durchfahren.
2. Drei Pedale gleichzeitig einschalten und eine Minute spielen; dabei den Taktausgleich bzw. Aussetzer beobachten.
3. Aus *Modulation*, *Dynamik* und *Delay & Hall* je ein Pedal einsetzen: Phaser/Tremolo (Speed durchfahren),
   Kompressor (leise und laut spielen), Noisegate (einige Sekunden warten, dann Saiten ruhen lassen), Echo (Delay ganz
   auf, Feedback hoch), Hall (Decay ganz auf).

Erwartet: jedes Pedal klingt eigenständig (Overdrive weich und mittig, Distortion rau, Fuzz dick), Regler wirken ohne
Knacken; kein Pfeifen, kein Gleichspannungs-Plopp nach dem Einsetzen; drei Pedale laufen ohne Aussetzer. Phaser und
Tremolo schwingen hörbar, schneller mit Speed; der Kompressor gleicht laut und leise an; das Noisegate schließt in
der Stille und öffnet beim Anschlag; das Echo kommt nach bis zu gut einer halben Sekunde und klingt dabei dunkler;
der Hall klingt mit Decay deutlich länger.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.1c Steuerung mit MIDI, Joystick und Tasten (B)
1. *Effekte* → *Steuerung*: MIDI-Eingang wählen. Ziel *Wah-Wah: Pedal* (Wah vorher hinzufügen), *Lernen*, am
   MIDI-Controller einen Regler drehen; Regler ganz durchfahren, dann *umgekehrt* anhaken.
2. Ziel *Wah-Wah: An/Aus*, *Lernen*, Fußschalter bzw. Taste am Controller drücken; mehrmals schalten.
3. Ziel *Nächstes Preset*, *Lernen*, Strg+→ drücken; auf die Seite *Üben* wechseln und Strg+→ mehrmals drücken.
4. Joystick oder Gamepad anstecken, einmal eine Taste drücken; Ziel *Wah-Wah: Pedal*, *Lernen*, eine Achse bzw. den
   Abzug bewegen und spielen. Ziel *Voriges Preset* auf eine Gamepad-Taste legen.
5. App neu starten; Zuordnungen und MIDI-Eingang prüfen. Eine Zuordnung mit ✕ entfernen. *Lernen* mit *Esc* abbrechen.

Erwartet: der Schieberegler auf der Karte folgt dem Controller bzw. der Achse ohne Ruckeln, der Klang ohne Knackser;
*umgekehrt* dreht die Richtung um; der Schalter schaltet bei jedem Druck einmal um; Presets wechseln auch auf anderen
Seiten, ihr Name erscheint kurz unten; in einem Eingabefeld (z. B. Presetname) löst Strg+→ nichts aus; nach dem
Neustart ist alles wie vorher; fehlt ein Effekt nach einem Presetwechsel, zeigt die Zuordnung „Modul fehlt in der
aktuellen Kette“ und wirkt wieder, sobald er zurück ist.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.2 Einzelne Effekte und Regler (B)
1. *Alle aus*, dann jeden Effekt einzeln einschalten und alle Regler einmal ganz durchfahren.

Erwartet: jeder Regler wirkt hörbar und ohne Knackser; Delay und Hall klingen nach dem Ausschalten natürlich aus; auch Extremwerte (Gain 40 dB, Wiederholungen 95 %) bleiben stabil, kein Pfeifen oder Aussetzen.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.3 Erkennung bleibt trocken (A)
1. Preset *Lead* (starke Verzerrung, Delay, Hall). Stimmgerät und eine Übung (Warte-Modus) spielen.

Erwartet: Erkennung genauso zuverlässig wie ohne Effekte (kein Ton aus Delay-Wiederholungen oder Hallfahne, keine Oktavfehler durch Verzerrung).

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.4 Eigene Presets und Speichern (B)
1. Regler verändern, als eigenes Preset speichern, anderes Preset wählen, eigenes wieder wählen; App neu starten.
2. Eigenes Preset löschen.

Erwartet: eigenes Preset erscheint unter *Eigene* und stellt alle Werte wieder her; nach dem Neustart gelten die zuletzt eingestellten Effekte; Löschen entfernt es.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.6 VST3-Plugins suchen und einsetzen (A)
1. Seite *Effekte* → *VST3-Plugins* → *Plugins suchen*.
2. *Guitar Rig 7* wählen, *Einsetzen*, *Oberfläche* öffnen, ein Preset wählen, spielen.

Erwartet: Suche zeigt Fortschritt und findet Guitar Rig 6/7, Phasis, Replika, Solid Bus Comp, Supercharger (keine
Instrumente wie Kontakt); Guitar Rig öffnet sich in eigenem Fenster und ist im Mithören zu hören; angezeigte Latenz plausibel.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.7 Plugin-Kette bedienen (B)
1. Zweites Plugin (z. B. Replika) einsetzen; Reihenfolge mit ▲/▼ tauschen; ein Plugin ausschalten; eines entfernen.

Erwartet: Änderungen sofort hörbar, ohne Aussetzer der Wiedergabe; ausgeschaltetes Plugin wird umgangen.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.8 Plugin-Zustand bleibt erhalten (A)
1. In Guitar Rig ein bestimmtes Preset einstellen, Plugin-Fenster schließen, App beenden und neu starten.
2. Variante: App beenden, während das Plugin-Fenster offen ist.

Erwartet: Kette und Guitar-Rig-Preset sind nach dem Neustart wieder da (beide Varianten).

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.9 Erkennung mit Plugins (A)
1. Guitar Rig mit stark verzerrtem Preset und Delay; eine Übung im getakteten Modus spielen.

Erwartet: Erkennung und Timing-Bewertung wie ohne Plugin.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9.5 Effekte mit Liedwiedergabe und Metronom (C)
1. Song-Modus mit Effekt-Preset spielen.

Erwartet: nur das eigene Instrument klingt mit Effekt; Lied und Metronom unverändert.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 9a. Aufnahme

### T-9a.1 Audiodateien (A)
1. Seite *Aufnahme*: WAV, FLAC, Ogg Vorbis und MP3 wählen, *Trocken* und *Mit Effekten* an, ein Effekt-Preset aktiv.
2. *Aufnahme starten*, ca. 30 s spielen, *Beenden*. Dateien mit *Im Ordner zeigen* öffnen und anhören.

Erwartet: acht Dateien (je Format „trocken“ und „Effekte“), gleich lang, ohne Aussetzer; die trockenen klingen
unbearbeitet, die anderen wie beim Mithören. Keine `.tmp`-Dateien im Ordner.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9a.2 Aufnahme beim Üben (B)
1. Mit dem Knopf **● Aufnahme** oben rechts eine Aufnahme starten, auf die Übungsseite wechseln, eine Übung spielen,
   zwischendurch die Sprache umschalten, dann oben rechts beenden.

Erwartet: Die Aufnahme läuft über Seiten- und Sprachwechsel weiter; der Knopf zeigt die Laufzeit; die Dateien
entstehen wie in T-9a.1.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9a.3 Guitar Pro (A) 📼
1. Nur *Guitar Pro*, *Am Metronom ausrichten* und *Tempo schätzen* an; 80 BPM, 4/4, Sechzehntel.
2. Einen Takt einzählen lassen, dann eine einfache Basslinie mit Vierteln, Achteln, einer Pause und einem Hammer-on
   spielen; beenden. Beide `.gp`-Dateien in Guitar Pro, TuxGuitar oder MuseScore öffnen.

Erwartet: Töne, Griffstellen und Rhythmus stimmen weitgehend (Metronom-Version genauer als die geschätzte); Pausen und
Hammer-on sind eingetragen.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-9a.4 MIDI-Ausgang (B)
1. *MIDI-Ausgang* an, Gerät *Microsoft GS Wavetable Synth* (oder ein MIDI-Gerät/loopMIDI mit DAW), aufnehmen und
   spielen.

Erwartet: jeder gespielte Ton erklingt als MIDI-Note (leicht verzögert), laute Anschläge lauter; nach dem Beenden
hängt keine Note.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## 10. Abschluss

### T-10.1 Beenden und Neustart (A)
1. App mit geladenem Lied, aktiven Effekten und einem Plugin beenden; neu starten.

Erwartet: App schließt zügig (keine Fehlermeldung, kein hängender Prozess im Task-Manager); nach dem Start ist alles
wie zuvor.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

### T-10.2 Deinstallieren (B)
1. *Einstellungen → Apps → Fretboard Trainer → Deinstallieren*.

Erwartet: Programm, Startmenü- und Desktop-Verknüpfung sind entfernt; `%APPDATA%\FretboardTrainer` (Einstellungen,
Statistik, Aufnahmen) bleibt erhalten. Erneut installieren: alles wieder da.

- [ ] OK  [ ] Fehler  [ ] n. g. — Notiz:

---

## Zusammenfassung

| Bereich | OK | Fehler | n. g. |
|---|---|---|---|
| 0 Installation | | | |
| 1 Audio und Grundlagen | | | |
| 2 Zufallsnoten | | | |
| 3 Tonleiter | | | |
| 4 Lieder ohne Notenlängen | | | |
| 5 Song-Modus | | | |
| 6 Spielmodus Rhythmus, Kurse | | | |
| 7 Nachanalyse und Review | | | |
| 8 Statistik und Einstellungen | | | |
| 9 Effekte | | | |
| 9a Aufnahme | | | |
| 10 Abschluss | | | |

Diagnose-Aufnahmen: 

Weitere Beobachtungen:
