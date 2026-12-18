# MXB FPV Drone 1.4.0: Konzept (Controls & Camera Overhaul)

Status: **Konzept, nichts implementiert, nichts veröffentlicht.** Basis ist 1.3.2 (Branch claude/project-thread-z2379i). UI-Texte im Plugin bleiben Englisch, dieses Dokument ist Deutsch.
Grundlagen: `docs/` (ROADMAP, ARCHITECTURE, FOLLOWER), der Rundown der Steuerung 1.3.0, Astras Konzept, Dominiks Produktentscheidungen vom 18.12.2026.

## 0. Ziele und feste Vorgaben (Dominik)
1. Fünf getrennte Zustände: Flight Mode, Autopilot, Camera Control, Camera View, Control Layout.
2. Bewegungsrichtung, Körperausrichtung, FPV-Kamera und Action-Kamera sind schon in 1.4 voneinander unabhängig (1.5 baut Tracking darauf auf).
3. Cinema entfällt, ersetzt durch Camera Control: Fixed, Free Look, Target Lock.
4. Keine R3-Kombinationen mehr. LB/RB = Zoom. LB+RB = Emergency Hover in Acro, höchste Priorität. Select halten = Quick Menu.
5. Fahrerwahl und aktives Tracking sind getrennt. A/Y/B einheitlich.
6. Camera Return Behavior (Hold, Spring, Smooth) mit Speed und Delay.
7. Zentrale, aktionsbasierte Eingabeverarbeitung. Vollständige Belegung je Zustand für Pad und Tastatur. Dynamische Hinweise je nach Eingabegerät.
8. Alle bestehenden Einstellungen werden migriert, alle bestehenden Funktionen bleiben erreichbar (Abschnitt 9).
9. Flugphysik bleibt unverändert. Acro-Deadzone 5 % bleibt. Race ist ein Acro-Preset, kein eigener Flugmodus.
10. Die Drohne bleibt eigenständig lauffähig (ohne MXB-UI / TrackTalk).

## 1. Zustandsmodell (fünf Achsen)

| Achse | Werte (1.4) | Bisher | Verantwortung |
|---|---|---|---|
| **Flight Mode (FM)** | Stabilized, Angle, Horizon, Acro, Acro Trainer, Custom | `tune::fmode` 0..4 (+Custom), "Cinematic" | Flugverhalten bei manueller Steuerung |
| **Autopilot (AP)** | Manual, Hold, Follow, Land (reserviert: Orbit, 1.5) | `chase::mode` 0/1/2, `drone::landing/freeLand` | Bewegung und Position |
| **Camera Control (CC)** | Fixed, Free Look, Target Lock | `cinema`, `pan`, Follow-Blick | Blickrichtung der FPV-Kamera |
| **Camera View (CV)** | FPV, 3rd, Action, Top Down | `drone::view` | aktive Ansicht |
| **Control Layout (CL)** | Game, Mode 2 (+ Mode-2-Gasprofil) | `tune::layout`, `thrIn` | Zuordnung der Sticks |

Weitere, von den fünf Achsen getrennte Werte: Fahrerwahl (`selectedRider`, stabile Fahrer-ID), Zoom je Ansicht, OSD-Wunsch (`osdEnabled`), Kamera-Rückkehr-Verhalten.

### 1.1 Zulässige Kombinationen
| FM | AP | zulässige CC | Standard-CC | Hinweis |
|---|---|---|---|---|
| Stabilized | Manual | Fixed, Free Look, Target Lock* | Fixed | *Target Lock nur mit gewähltem Fahrer |
| Angle/Horizon/Acro/Trainer | Manual | **nur Fixed** | Fixed | wie eine echte Racing-Drohne; X zeigt "Camera is fixed in acro" |
| beliebig | Hold | alle drei | Target Lock | der Autopilot fliegt, der Flugmodus ruht |
| beliebig | Follow | alle drei | Target Lock | dito |
| beliebig | Land | Fixed | Fixed | |
- Der gewählte Flugmodus bleibt während Hold/Follow/Land gemerkt und gilt nach Release wieder (Abschnitt 8, Übergabe).
- CV ist orthogonal. Die Action-Kamera folgt **nie** CC (gesperrt, Neigung und Zoom eigen); optionaler Gimbal siehe 2.3.
- Race = Acro-Preset (Acro, Rates/Expo nach Pilot-Level 4/5, Camera fixed), kein eigener FM.

### 1.2 Datenmodell (neu `state.h`)
```
enum class FM{Stabilized,Angle,Horizon,Acro,Trainer,Custom};   // Abbildung auf die alten fmode-Ints: 0,2,3,1,4,+Custom - die gespeicherten Ints ändern sich NICHT
enum class AP{Manual,Hold,Follow,Land,Orbit};
enum class CC{Fixed,FreeLook,TargetLock};
enum class CV{Fpv,Third,Action,TopDown};
struct Selection{int riderId=-1;};        // stabile ID aus dem Race-Feed, nie die Rennposition
struct Tracking{AP ap;int targetId;float switchT;};   // nur aktiv in Hold/Follow (und CC Target Lock)
struct CamLocal{float pan,tilt;float panT,tiltT;};     // lokal zum Körper, Grad; T = Ziel (Return Behavior läuft darauf)
struct Pose{V pos,vel;float bodyYaw;float R[3][3];};   // Drohne: Position, Bewegung, Körperlage
```
Unabhängige Transformationen (ersetzen die gemeinsame Variable `heading`):
| Größe | Bedeutung | Quelle |
|---|---|---|
| `pos` | Drohnenposition | Physik (Acro), Kinematik (Stabilized), Autopilot |
| `moveDir` | geglättete horizontale Bewegungsrichtung (aus `vel`) | Geschwindigkeit |
| `bodyYaw` / `R` | Körperausrichtung (Stabilized: Yaw + kleine Rollneigung, Acro: volle Lage `acro::R`) | Pilot (Manual) oder Autopilot (Follow: = `moveDir`, Hold: Haltekurs) |
| `fpv{pan,tilt}` | FPV-Kamera lokal zum Körper (tilt enthält Uptilt) | CC |
| `act{pan,tilt}` | Action-Kamera lokal zum Körper (pan = 0, wenn nicht Gimbal) | eigener Neigungswert `atilt` |
| `activeCam` | gerenderte Kamera (Matrix) | CV wählt: FPV = Körper*fpv, Action = Körper*act, 3rd = Chase aus Körper, Top Down = über Ziel |
| `target` | Tracking-Ziel (Fahrer-ID, Punkt, Geschwindigkeit) | AP/CC |
`drone::heading` fällt als gemeinsame Größe weg. Aufrufer (Schatten, Sound, Viewpoints, Modell `drawn[3]`) bekommen explizit `bodyYaw` (Modell), `camYaw` (Schatten/Sound/Viewpoints) oder `moveDir` (Landung/Physik).

### 1.3 Pipeline pro Bild
1. Geräte lesen (Pad XInput, Tastatur, Maus) → Rohzustand.
2. Aktionserkennung (Abschnitt 5): Tap/Hold/Chord/Latch → Aktionen.
3. Resolver: Kontextfilter + Priorität → höchstens eine exklusive Aktion pro physischer Eingabe.
4. Zustandsmaschine (Abschnitt 8): FM/AP/CC/CV/Auswahl aktualisieren, Nebenwirkungen (Übergaben).
5. Autopilot: Zielposition und Zielkurs (Follow/Hold/Land).
6. Flugregler: Acro-Physik oder Stabilized-Kinematik (unverändert).
7. Kamera: `fpv/act` Ziel (CC), Return Behavior, Target Lock lösen, Grenzen (±45 manuell, ±90 Gimbal/Target Lock).
8. Aktive Kamera → `camera[16]`, Spatial (Audio), Schatten, Modell (`drawn*`).
9. HUD/OSD/Hinweise aus dem Zustand erzeugen.
Zeitverhalten: alle Glättungen als `1-exp(-k*dt)`, Raten in Grad/s (bildratenunabhängig, Test bei 30/60/144 FPS).

## 2. Kamera

### 2.1 Camera Control
- **Fixed:** FPV-Kamera starr am Körper (nur Neigung `tilt`). Standard in Acro. Standard in Manual+Stabilized.
- **Free Look:** Kamera schwenkt und neigt unabhängig vom Körper (manuell ±45° Pan, ±? Tilt −30..60). Der Körper (und die Bewegungsrichtung) bleiben, die Drohne fliegt geradeaus weiter.
- **Target Lock:** Die Kamera hält den gewählten Fahrer im Bild, `fpv` wird so berechnet, dass der Fahrer an der Bildposition `framing` (Standard Mitte, RS verschiebt ±0,35 Bildbreite/-höhe) liegt. Grenze ±90° (virtueller Gimbal). Das Verhalten, wenn das Ziel jenseits der Grenze liegt, steht in den Produktentscheidungen (Nr. 4).
- Wechsel Free Look/Fixed: der aktuelle `pan` wird beim Wechsel zu Fixed nach Return Behavior zurückgeführt (kein Sprung).
- Grenzen sind **unabhängig von FOV und Zoom** (festgelegt): manueller FPV-Pan ±45°, FPV-Gimbal/Target Lock ±90°, Action fest 0°, optionaler Action-Gimbal ±90°.

### 2.2 Camera Return Behavior
Einstellung pro Kontext (Manual / Autopilot) mit Speed und Delay:
| Modus | RS-Abbildung | nach Loslassen |
|---|---|---|
| **Hold Position** | Rate (Stick = Winkelgeschwindigkeit, max `90°/s`, Magnet in der Mitte ±2°) | bleibt stehen |
| **Spring Return** | Position (Stick = Winkel) | federt in ca. 0,35 s zurück |
| **Smooth Return** | Rate | nach `Return Delay` (Standard 1,0 s) mit `Return Speed` (Standard 60°/s, ease-out) zur Mitte |
Standards: Manual = Hold, Autopilot = Spring (entspricht 1.3.x). R3 tippen = Recenter (springt nicht, läuft per Smooth Return). Tastatur J/K arbeitet immer als Rate.

### 2.3 Action-Kamera
Fest am Körper ("GoPro"), eigene Neigung (`atilt`, −30..60), eigener Zoom (je Ansicht). Optional (Einstellung "Action camera gimbal", Standard AUS): Action-Kamera folgt CC wie FPV mit eigenem `act.pan` (±90°). Das Modell zeigt immer den **effektiven** Winkel der jeweiligen Kamera (Studio-Teile `pk`: 1 = FPV, 2 = Action; bei Gimbal AN dreht pk 2 mit).

### 2.4 Ansichten
| CV | Verhalten |
|---|---|
| FPV | Pilotenkamera, OSD |
| 3rd | Chase hinter dem Körper (Acro: Chase-Kamera wie bisher, Maus-Orbit), Modell sichtbar |
| Action | saubere Aufnahme, kein OSD, keine Hinweise (außer Rauschen bei Signalverlust). OSD-Wunsch bleibt erhalten: `osdVisible = osdEnabled && viewAllowsOSD` |
| Top Down | über Drohne bzw. Fahrer, Höhe 3 bis 40 m, Ausrichtung North Up / Drone Up / Rider Up (Standard Follow: Rider Up aus geglätteter Bewegung, wie 1.3.1), Flugassistenz getrennt (Abschnitt 6) |
Jede Ansicht behält ihren Zoom (Zoomwerte `fovView[4]`).

## 3. Autopilot und Fahrerwahl
- **Fahrerwahl** (`selectedRider`) ist unabhängig vom Autopilot. Quellen: D-Pad/Komma/Punkt (nächster/vorheriger nach Rennposition, über stabile ID), Fahrer unter dem Fadenkreuz, Klick in MRP3-Wertung / Auswahl im Spiel. In Manual markiert die Wahl nur (OSD zeigt Name und Position), sie startet nichts.
- **Tracking** startet nur durch A (Follow) oder Y (Watch/Hold). Bei aktivem Tracking wechselt die Auswahl das Ziel direkt (Übergang `switchT`, wie heute).
- **Ohne Auswahl:** A/Y nehmen zuerst den Fahrer unter dem Fadenkreuz, sonst nichts und die Meldung "No rider selected" (kein Zustandswechsel).
- Hold (Watch): Drohne bleibt am Haltepunkt, Körperkurs bleibt, Kamera per CC (Standard Target Lock); LS verschiebt den Haltepunkt, RT/LT die Haltehöhe.
- Follow: Offsets `offSide/offFar/offUp` (vorhanden), Körperkurs = `moveDir` des Fahrers (geglättet, schwellenbasiert wie Top Down), Kamera per CC. Follow-Presets (Chase Left/Right, Lead, ...) kommen in 1.5, die Datenstruktur dafür (`Preset{dist,side,up}`) wird in 1.4 angelegt.
- Land: Drohne fliegt über Zielpunkt, sinkt, Motoren aus (vorhandene Logik), Stick-Eingabe oder B bricht ab.
- Wiederverwendet, nicht neu gebaut: Offsets, Sprunghandling ("Jumps"), Sturzkamera, Fahrerwechsel-Übergang, MRP3, Auto-Start Follow (F6).

## 4. Eingabe-Architektur (`input.h`)
### 4.1 Geräte
Pad (XInput Slot-Suche wie heute), Tastatur, Maus (nur 3rd-Orbit). Das zuletzt benutzte Gerät (`lastDevice`: Taste/Maus oder Pad-Button/Stick > 30 %) steuert die Hinweise.
### 4.2 Aktionen (Auswahl)
`Exit, NextView, OpenMenu, MenuUp/Down/Enter/Back, ZoomIn, ZoomOut, EmergencyHover, MoveX, MoveY, MoveZ, Yaw, CamPan, CamTilt, CamTiltNudge, FramingX/Y, SelectRiderPrev/Next, FollowAction(A), WatchAction(Y), ReleaseAction(B), CamControlNext(X), Recenter, Boost, ToggleOSD, ToggleSound, Viewpoint0..4, SaveViewpoint1..4, LandHere, ToggleCenterline, ResetFollowOffset, FlightModePrev/Next, DebugToggle`.
### 4.3 Erkennung (Detektoren)
- **Tap/Hold:** Select tippen < 0,5 s (bei Loslassen) = NextView, Halten ≥ 0,5 s = OpenMenu (Hold-Fortschritt als Ring nach 0,25 s). Genau eine Aktion pro Druck, die andere wird verbraucht.
- **Chord:** nur LB+RB (und Tastatur Z+X). Fenster 120 ms. In Acro-Manual: ein einzelnes Schulterdrücken startet den Zoom erst nach 120 ms, damit ein Akkord gewinnen kann. Außerhalb von Acro kein Delay.
- **Latch ("Verbrauch"):** Eine verbrauchte Kombination löst beim Loslassen nichts aus. Wechselt eine Aktion die Bedeutung einer Achse (z. B. Menü geschlossen, Modus gewechselt), ignoriert diese Achse die Eingabe, bis sie < 10 % durchläuft (verhindert Rucke, Beispiel R3-Loslassen in 1.3.1).
- **Deadzones:** unverändert (Free/Follow radial 17 % wie heute `axis()`, Acro 5 %, Trigger ~5 %), Einstellbarkeit in F8 Controls (Abschnitt 10).
### 4.4 Resolver und Priorität (hoch nach niedrig)
1. Exit (Start/F6; Esc schließt zuerst das Menü).
2. EmergencyHover (LB+RB, Acro-Manual): hebt Zoom, Moduswechsel und Quick-Menü-Navigation auf der Schulter auf.
3. Quick Menu offen: fängt D-Pad und A/B/X/Y/Select ein, Sticks, Trigger und Schultertasten wirken weiter (Flug und Zoom unverändert).
4. Land-Abbruch (Stick > 35 %, B).
5. Gesichts-Aktionen A/Y/B/X.
6. Kamera (RS je CC, D-Pad hoch/runter, Recenter).
7. Zoom.
8. Flugachsen.
Eine physische Eingabe bindet im Kontext genau **eine** Aktion (statisch geprüft, Abschnitt 7).
### 4.5 Hinweise
Hinweise werden aus der aktuellen Aktionsmenge erzeugt: `Hint = {Aktion, Label, Verfügbarkeit}` → Binding für `lastDevice` (Glyph oder Taste) → nur verfügbare Aktionen, geordnet nach Priorität, max. 8 Einträge plus "Hold Select: Menu". Dieselbe Verfügbarkeitstabelle steuert Bindings, Ausführung und HUD (Single Source).

## 5. Vollständige Belegung (Pad)
### 5.1 Global (alle Zustände)
| Pad | Aktion |
|---|---|
| Start | Exit (Drohne aus) |
| Select tippen / halten | NextView / Quick Menu |
| LB halten / RB halten | Zoom raus / rein (nicht mit LB+RB, in Acro-Manual 120 ms Verzögerung) |
| LB + RB | Emergency Hover (nur Acro-Manual; sonst keine Aktion, Zoom neutral) |
| R3 tippen | Recenter (Kamera auf Mitte per Return Behavior, in Follow zusätzlich Framing-Reset) |
| D-Pad ← → | Fahrerwahl zurück / vor |
| D-Pad ↑ ↓ | aktive Kamera neigen (FPV Tilt, Action Tilt, Top Down Höhe) |
| A / Y / B | Follow / Watch / Release (Tabelle 5.4) |
| X | nächster zulässiger Camera-Control-Modus |
### 5.2 Achsen je Kontext
| Kontext | LS X | LS Y | RS X | RS Y | RT / LT | L3 |
|---|---|---|---|---|---|---|
| Manual, Stabilized, **Fixed** | seitlich | vor/zurück | Körper-Yaw | Kamera-/Körper-Pitch | hoch/runter | Boost |
| Manual, Stabilized, **Free Look** | seitlich | vor/zurück | Kamera-Pan | Kamera-Tilt | hoch/runter | Boost |
| Manual, Stabilized, **Target Lock** | seitlich | vor/zurück | Framing X | Framing Y | hoch/runter | Boost |
| Manual, Acro-Familie, Game | Roll/Pitch (Angle: Neigung) | Roll/Pitch | Yaw | (frei, Kamera fest) | Gas hoch / runter | - |
| Manual, Acro-Familie, Mode 2 | Yaw | Gas (je Profil) | Roll | Pitch | RT: Gas (Profil RT) | - |
| Follow, CC Target Lock | Versatz seitlich | Abstand | Framing X | Framing Y | Höhenversatz | - |
| Follow, CC Free Look | Versatz seitlich | Abstand | Pan | Tilt | Höhenversatz | - |
| Follow, CC Fixed | Versatz seitlich | Abstand | - | - | Höhenversatz | - |
| Hold (Watch) | Haltepunkt seitlich | vor/zurück | wie CC | wie CC | Haltehöhe | - |
| Land | Abbruch > 35 % | Abbruch | Abbruch | Abbruch | Abbruch | - |
**Body-Yaw in Free Look/Target Lock (Stabilized Manual):** automatisch aus der Bewegungsrichtung (`bodyYaw → moveDir`, ab 1 m/s, 2,5/s geglättet). Tastatur-Pfeile links/rechts drehen den Körper weiterhin direkt. (Produktentscheidung 3.)
### 5.3 Quick Menu (Select halten)
Einträge: **Flight Mode** (Stabilized, Angle, Horizon, Acro, Acro Trainer, Custom, Race-Preset), **Camera Control**, **Follow Preset** (1.4: Standard + Custom), **Viewpoints** (Overview, 1 bis 4, Save here), **Orbit** (grau, 1.5), **Centerline** (an/aus), **Land Here** (Bestätigung A), **OSD** (an/aus), **Recenter**, **Reset follow offset**, **Sound**, **Settings** (Hinweis auf F8).
Bedienung: D-Pad ↑ ↓ wählen, A/→ öffnen/bestätigen, B/← zurück, Select halten oder Start schließen. Das Menü hält die Simulation nicht an und ändert nichts an Physik, Sticks oder Zoom (nur D-Pad, A/B/X/Y und Select gehen ans Menü). Anzeige als GL-Overlay (wie `hud.h`), unabhängig von MXB-UI.
### 5.4 A / Y / B / X (einheitlich, Dominik)
| Eingabe | Manual | Follow | Hold |
|---|---|---|---|
| A (Taste L) | Follow starten | Release | Follow starten |
| Y (Taste F) | Hold starten | Hold starten | Release |
| B (Taste Rückschritt) | Aktion abbrechen (Land, Anzielen, Übergang), sonst nichts | Release | Release |
| X (Taste G) | Camera Control weiter | dito | dito |
Ohne Auswahl und ohne Fadenkreuz-Fahrer: Meldung "No rider selected", Zustand bleibt. Debounce 150 ms, nur Flanke (kein Wiederholen beim Halten).
### 5.5 Tastatur
| Taste | Aktion |
|---|---|
| F6 / Esc | Exit (Esc zuerst Menü zu) |
| V | NextView |
| Tab* | Quick Menu öffnen (*Produktentscheidung 1) |
| Page Up / Page Down, Z / X | Zoom rein / raus (Z+X = Emergency Hover in Acro) |
| W S A D | vor/zurück/seitlich (Acro: Pitch/Roll) |
| Q E, Shift | runter / hoch (Acro: Gas 0 / hoch, Shift Gas voll, Free: Boost) |
| Pfeile ← → | Körper-Yaw (Acro: Yaw) |
| Pfeile ↑ ↓ | Pitch (Stabilized Fixed) |
| J / K, U / I | Free Look / Target Lock: Pan links/rechts, Tilt runter/hoch (Rate) |
| Home / End | Kamera-Tilt nudge (wie D-Pad ↑ ↓) |
| , . | Fahrerwahl zurück / vor |
| L / F / Rückschritt / G | A / Y / B / X |
| R | Recenter |
| C | Centerline (Follow) |
| T | Land Here (siehe Produktentscheidung 2) |
| Space / H | OSD an/aus (in Action ohne Wirkung) |
| M | Sound, Strg+D Debug |
| [ ] | Flugmodus -/+ (Menü-Abkürzung) |
| 0..4, Strg+1..4 | Viewpoints springen / speichern |
Alle Tasten wirken nur mit Fenster-Fokus und nur wenn die Drohne an ist; Tasten, die das Spiel selbst belegt, werden vor dem Release gegen die MX-Bikes-Standardbelegung geprüft (Alpha 3).

## 6. Top Down Flugassistenz (getrennt von der Ansicht)
Einstellung "Top Down assist": **Off**, **Auto Level**, **Auto Level + Altitude Hold**. Bestehende Konfigurationen behalten das heutige Verhalten (= Auto Level + Altitude Hold, in Acro); neue realistische Acro-Profile starten mit Off. Der Ansichtswechsel ändert den Flugmodus nie; die Assistenz greift nur, wenn gewählt, und nur im Acro-Flug.

## 7. Konflikt- und Lückenprüfung (Soll-Zustand)
Methode: jede physische Eingabe × jeder Kontext (FM-Familie × AP × CC × CV × Menü offen) ergibt genau eine Aktion oder bewusst keine. Ergebnis der Prüfung dieses Konzepts:
| Befund | Lösung |
|---|---|
| Z/X waren Moduswechsel (Pad LB/RB) und Hover-Chord | Z/X = Zoom, Z+X = Hover, Moduswechsel auf `[ ]` und Quick Menu |
| LB/RB für Zoom kollidieren mit Hover-Chord | Chord-Fenster 120 ms in Acro-Manual, Hover hat Priorität 2 |
| X war Centerline (Follow), B war Offset-Reset | Centerline: Menü + Taste C; Offset-Reset: R3 tippen (Recenter) und Menü; B = Release |
| Select halten war Land Here | Land Here nur über Quick Menu (mit Bestätigung) und Taste T |
| R3-Tap war Viewpoint | Viewpoints: Tasten 0..4 und Quick Menu; R3 tippen = Recenter |
| D-Pad ←→ startete Follow aus Acro (1.3.2: gesperrt) | Fahrerwahl startet nie Tracking (Prinzip statt Sonderfall) |
| D-Pad ↑↓ war in Free/Follow ohne Funktion | in allen Kontexten Neigung der aktiven Kamera (oder Top-Down-Höhe) |
| RS X war in Follow ungenutzt | wird Pan/Framing je CC |
| Pan nur in FPV sichtbar, aber geteilter Zustand | `fpv.pan` getrennt von `act.pan`, Wert bleibt beim Ansichtswechsel erhalten |
| Space in Action änderte den OSD-Wunsch | Space/H sind in Action neutral, `osdEnabled` unverändert |
| Menü offen: A/B/Y/X würden gleichzeitig Follow starten | Menü fängt Flächentasten ein (Priorität 3) |
| LB+RB im Menü | Hover bleibt Priorität 2 (Sicherheit) |
| Esc beendete die Drohne mit offenem Menü | Esc schließt zuerst das Menü |
| Achsen springen beim Moduswechsel | generischer Latch (<10 % Durchlauf) |
| Select 0,55 s | Hold-Schwelle 0,5 s: genau eine Aktion (Menü), Tipp = Ansicht |
| Deadzone-Unterschied Acro 5 % / Free 17 % | bleibt (Dominik), später in F8 einstellbar |
Unerreichbare Funktionen: keine (Abschnitt 9, jede alte Funktion hat einen neuen Ort). Offene Kollision: keine bekannten Pad-Doppelbelegungen; Tastatur J/K/U/I/Tab/[ ] sind im Drohnencode frei, aber noch nicht gegen MX Bikes geprüft (Alpha 3, Produktentscheidung 1).

## 8. Zustandsübergänge

### 8.1 Autopilot und Camera Control (Hauptereignisse)
| Von | Ereignis | Bedingung | Nach | Nebenwirkung |
|---|---|---|---|---|
| Manual | A | Auswahl oder Fadenkreuz-Fahrer | Follow, CC = Standard Follow (Target Lock) | Acro-Physik ruht, Übergang `switchT` |
| Manual | A | keine Auswahl | Manual | Meldung "No rider selected" |
| Manual | Y | wie A | Hold | Haltepunkt = aktuelle Position, Körperkurs gehalten |
| Manual | B | Land/Aim aktiv | Manual | Abbruch |
| Manual | B | sonst | Manual | keine Wirkung |
| Follow | A, B | | Manual | Übergabe (8.3) |
| Follow | Y | | Hold | Haltepunkt = aktuelle Position |
| Hold | A | | Follow | Offsets aus aktueller Lage übernehmen (wie heute) |
| Hold | Y, B | | Manual | Übergabe (8.3) |
| Follow/Hold | Fahrerwahl | Ziel wechselt | gleicher AP | Übergang, Kamera bleibt auf Target Lock |
| Follow/Hold | Ziel fehlt >4 s | | Manual | Meldung, Übergabe |
| beliebig | Land Here (Menü/T) | bestätigt | Land | Offsets/Tracking gelöscht |
| Land | Stick > 35 %, B | | Manual | Motoren bleiben wie vorher |
| Land | gelandet | | Manual (Acro: Motoren aus) | wie heute |
| beliebig | Fahrer stürzt | | gleicher AP | Sturzkamera (vorhanden), Top-Down-Kurs hält |
| beliebig | Respawn/Sprung >12 m | | gleicher AP | Kurs halten 1 s, danach weich |
| beliebig | Session-Wechsel/Replay zu | | Aus | wie heute |
| CC X | Zustand | Acro-Manual | Fixed | Meldung "Camera is fixed in acro" |
| CC X | Stabilized-Manual | | Fixed → Free Look → Target Lock → Fixed (Target Lock nur mit Auswahl, sonst übersprungen) | Pan-Rückkehr nach Return Behavior |
| CC X | Follow/Hold | | Target Lock → Free Look → Fixed → Target Lock | |
| FM ändern | Manual | Menü/`[ ]` | neuer FM | Acro→Stabilized: CC bleibt zulässig; Stabilized→Acro: CC wird Fixed (Pan läuft zurück), Meldung |
| FM ändern | Follow/Hold/Land | | FM nur gemerkt | greift nach Release |
| CV ändern | beliebig | Select tippen | nächste Ansicht | Zoom der neuen Ansicht, Pan bleibt erhalten |
| CC/Pan | Cinema aus 1.3.x | Migration | siehe 9 | |

### 8.2 Menü
| Zustand | Ereignis | Folge |
|---|---|---|
| zu | Select ≥ 0,5 s | Menü offen (kein Ansichtswechsel) |
| zu | Select < 0,5 s | NextView |
| offen | Select ≥ 0,5 s / Start / Esc | Menü zu |
| offen | A/B/D-Pad/X/Y | gehen ans Menü |
| offen | Sticks, Trigger, LB/RB | wirken wie sonst (Flug, Zoom, Hover) |

### 8.3 Übergabe nach Release (Follow/Hold → Manual)
- Position und Geschwindigkeit bleiben, Körperkurs bleibt, CC fällt auf den Manual-Standard (Return Behavior läuft).
- Stabilized: Geschwindigkeit wird mit dem bestehenden Feder-Dämpfer ausgerollt.
- Acro-Familie: der gemerkte Flugmodus wird wieder aktiv, die Lage wird eben gelegt und die Höhe gehalten (bestehender Hover/`leveling`), Gas wird auf Schweben übernommen; erst bei Stickeingabe (>25 %) endet die Assistenz (Latch gegen Ruck). Alle Layouts und Gasprofile (RT, LS 0 bis 100 %, LS-Mitte = Hover) sind Pflichttests.

## 9. Migration
### 9.1 Einstellungsdatei (`fpvdrone_settings8.ini` bleibt der Dateiname, neues Feld `cfg_ver=2`)
| Alt | Neu | Regel |
|---|---|---|
| `fmode` 0..4, c_fmode | FM-Enum | Ints unverändert (0 Stabilized, 1 Acro, 2 Angle, 3 Horizon, 4 Trainer), UI-Text "Stabilized" seit 1.3.1 |
| `cinema` 0/1 | `cam_manual` (Fixed/Free Look) | 1 → Free Look, 0 → Fixed |
| (Follow-Blick aufs Ziel) | `cam_follow` | immer Target Lock (entspricht dem heutigen Follow-Verhalten) |
| `pan` | nur Laufzeit | nicht mehr gespeichert, beim Laden ignoriert |
| `uptilt`, `atilt`, `tdh` | unverändert | Bezeichner und Werte bleiben |
| `layout`, `thr_in`, `inv_pitch` | unverändert | |
| `osd` | `osd_enabled` | gleicher Wert; Sichtbarkeit je Ansicht neu abgeleitet |
| Top-Down-Assist (implizit) | `td_assist` | Bestandskonfig = "Auto Level + Altitude Hold", neue Profile "Off" |
| `info_seen` 131 | 140 | 1.4 zeigt die Info einmal erneut |
| neu | `return_mode_manual/auto`, `return_speed`, `return_delay`, `pan_limit`=45, `gimbal_limit`=90, `action_gimbal`=0, `key_menu`, `zoom_speed`, Deadzones, Startup Mode | Standardwerte siehe 2.2 |
Vor der ersten Änderung wird `fpvdrone_settings8.ini.bak_1_3_2` angelegt (Rückweg). Unbekannte Schlüssel bleiben erhalten (Vorwärts- und Rückwärtskompatibilität). Custom-Profil (`c_*`) wird unverändert übernommen.
### 9.2 Funktionen: alt → neu
| Funktion (1.3.2) | Neuer Ort |
|---|---|
| LB/RB tippen: Flugmodus | Quick Menu, `[ ]`, F8 |
| LB+RB: Hover | unverändert, Priorität 2 |
| R3 + RB/LB Zoom | LB/RB halten, PageUp/Down, Z/X |
| R3 + Y / G Cinema | X / G: Camera Control nächster Modus |
| R3 + RS X Pan (Free) | RS X im Free Look (kein Modifier) |
| RS X Pan (Follow) | RS X je CC (Target Lock: Framing) |
| J/K Pan | bleibt (Rate) |
| R3 tippen Viewpoint | Tasten 0..4, Quick Menu |
| Select halten Land Here | Quick Menu (Bestätigung), Taste T |
| X Centerline (Follow) | Quick Menu, Taste C |
| B Offset zurücksetzen (Follow) | R3 tippen (Recenter, in Follow inkl. Offsets), Quick Menu, Taste R; B = Release |
| D-Pad ←→ Fahrer wählen (Acro gesperrt) | immer erlaubt, startet nie Tracking |
| D-Pad ↑↓ Kamera neigen (Acro) | in allen Zuständen aktive Kamera |
| Space/H OSD | Quick Menu + Space/H (Action: neutral) |
| F8 Seiten Follower, Jumps, Camera turn, Free flight, Acro/FPV, Drone design | Tabs (Abschnitt 10), alle Werte erhalten |
### 9.3 "Controls changed"-Hinweis (Dominik)
Einmalig beim ersten Start nach dem Update, mit oder ohne MXB-UI, über das vorhandene HUD-Band (`hud.h`): 8 Sekunden, jede Taste schließt, als gesehen markiert erst wenn gezeichnet. Inhalt 1.4: die zehn wichtigsten Änderungen (LB/RB Zoom, Select halten = Menü, X = Camera Control, A/Y/B neu, R3 tippen = Recenter, Land Here im Menü). Zusätzlich im F8 Controls-Tab eine Seite "What changed since 1.3".

## 10. F8 und Standardwerte
| Tab | Inhalt |
|---|---|
| General | Startup Mode (Last used, Free flight, Follow local rider, Follow race leader, Watch), Default view, Sound, Quick-Menu-Taste |
| Flight | Flight Mode, Pilot Level, Speed, Acceleration, Braking, Boost |
| Acro | Rates, Expo, Throttle, Angle limits, Physik, Trainer, Race-Preset |
| Camera | je Ansicht FOV/Tilt/Zoom, Gimbal, Return Behavior (Mode, Speed, Delay), Pan-Grenzen, Top Down (Ausrichtung, Assist) |
| Tracking | Follow, Watch/Hold, Target Lock Framing, Glättung, Sprünge, Presets |
| Controls | Layout, Bindings (Anzeige, Rebinding in 1.4.1), Deadzones, Kalibrierung, Live-Eingaben, What changed |
| OSD | Sichtbarkeit je Ansicht, Elemente, Skalierung |
| Drone | Modell, Design, Zubehör, Propeller |
| Presets | Speichern, Laden, Import/Export (vorhandener Code `FPVD1`) |
Berechnete Live-Werte (aktueller Pan, Tilt, Rider-Up-Kurs) erscheinen schreibgeschützt (Anzeige), niemals als Regler. Der F8-Aufbau bleibt über die bestehende JSON-Schnittstelle (`tune.h json()`), die Seiten-IDs der alten Seiten bleiben als Aliase für Import/Export.

## 11. OSD
`osdVisible = osdEnabled && viewAllowsOSD`. Anzeige: Flight Mode, Autopilot, Camera Control (+ Pan/Tilt nur wenn relevant, also |Pan| ≥ 0,5°), View. In Follow zusätzlich Fahrer, Position, Abstand, Versatz, Höhe. Alle Zusatzwerte nur, wenn sie im Zustand etwas bedeuten (kein "PAN 0°").

## 12. Auswirkungen auf Modell und Studio
- Modell: `drawn[3]` wird `bodyYaw` (nicht mehr die Blickrichtung), FPV-/Action-Teile folgen `fpv`/`act` (Studio-Marker `pk` 1/2 genügen; `pk 2` dreht nur bei aktivem Action-Gimbal).
- Studio: unverändert kompatibel (`mxbfpv1`). Optional: Vorschau-Regler für Action-Gimbal (nur Ansicht).
- Online-Relay (online.h): Pose bleibt 28 Byte; die Körperausrichtung kommt künftig aus `bodyYaw`, kein Protokollwechsel, Peer-Drohnen sehen den Körper in Fahrtrichtung.

## 13. Meilensteine (einzeln spielbar und testbar)
Jeder Schritt ist ein Preview, behält das Verhalten außerhalb seines Themas bei und kann auf das Backup der Einstellungen zurückgehen. Vor jedem Actions-Lauf Syntax-Check.
| Version | Inhalt | Prüfung (automatisch) | In-Game |
|---|---|---|---|
| **1.4.0-alpha.1** | Input Manager: Aktionen, Tap/Hold/Chord/Latch, Gerätewechsel, Resolver. Alte Belegung 1:1 dahinter (kein sichtbarer Unterschied). | Syntax-Check; Belegungs-Tabelle gegen Quellcode (Skript) | Regression: alle Aktionen der 1.3.2-Belegung |
| **1.4.0-alpha.2** | Zustandsmodell (FM, AP, CC, CV, Auswahl), Übergangstabelle, Migration der Einstellungen (+Backup), `cfg_ver`. Verhalten weitgehend unverändert. | Migrations-Test: alte INI-Dateien (Cinema an/aus, Custom, alle fmode) laden | alte Profile starten wie vorher |
| **1.4.0-alpha.3** | Neue Pad- und Tastaturbelegung (Abschnitt 5), Fahrerwahl getrennt, A/Y/B/X neu, LB/RB Zoom, R3 tippen, Select-Tap/Hold (Menü noch Stub), alte Funktionen über Tasten erreichbar, Hinweis "Controls changed". | Doppelbelegungs-Prüfskript (Eingabe × Kontext) | Priorität Hover, Chords, Latch, Select 0,45/0,55 s |
| **1.4.0-alpha.4** | Unabhängige Transformationen (`bodyYaw`, `moveDir`, `fpv`, `act`, `activeCam`), Fixed/Free Look/Target Lock, Return Behavior, Modell-Anbindung, Top-Down-Anpassung. | Numerische Tests der Kameralösung (Referenzfahrt 8/5/3 m, ±32° als Unit-Test), FPS-Unabhängigkeit | Pan-Grenzen, Target Lock bei Whip/Sprung/Sturz/Respawn |
| **1.4.0-alpha.5** | Quick Menu komplett (alle Einträge, Bestätigung Land Here, OSD-Eintrag), F8-Redesign (Tabs, Aliase, Import/Export). | JSON-Schema der F8-Seiten, Import alter Codes | Menü bei Flug, Navigation, Esc, Zoom/Hover im Menü |
| **1.4.0-alpha.6** | Dynamische Hinweise (Pad/Tastatur), Profile (Casual, FPV Pilot, Broadcaster), Startup Mode, fertige Migration und "What changed". | Hinweis-Generator gegen Verfügbarkeitstabelle | Gerätewechsel, alle Zustände, Aufnahmeprofil |
| **1.4.0** | Stabilisierung, Doku (README, docs/ACRO, FOLLOWER, CONTROLS), Stable-Ablauf nach Projektregel (Doku, Facts-Check, VirusTotal, Dominik-Go). | Gesamtregression | vollständige Checkliste |
Weitere Versionen: 1.4.1 Rebinding, 1.5 Broadcasting (Presets, Orbit, Look-Ahead, Kamerafahrten, Viewpoints je Strecke, Körperkurs-Tracking auf der 1.4-Architektur).

## 14. Offene Produktentscheidungen (Dominik)
1. **Quick-Menu-Taste** auf der Tastatur: Tab (Vorschlag) oder F7? Beide gegen MX Bikes prüfen.
2. **Land Here per Taste T:** direkt (wie heute) oder mit Bestätigung wie im Menü?
3. **Körper-Yaw in Free Look/Target Lock (Stabilized Manual):** automatisch aus der Bewegungsrichtung (Vorschlag), oder eigene Eingabe (z. B. LB+RS)? Ohne Automatik kann der Körper am Pad nicht gedreht werden.
4. **Target Lock jenseits der Grenze (z. B. Fahrer seitlich 90° bei Side-Preset):** Kamera sättigt (Fahrer verlässt das Bild), oder der Körper dreht mit (Body Assist)? Vorschlag: Gimbal ±90° virtuell, darüber Body Assist nur in Hold.
5. **Hold (Watch):** Körper darf sich zum Fahrer drehen (Vorschlag) oder bleibt starr?
6. **Return-Standards:** Manual = Hold, Autopilot = Spring (Vorschlag, entspricht 1.3.x). Delay 1,0 s, Speed 60°/s okay?
7. **120 ms Zoom-Verzögerung in Acro-Manual** (nötig, damit der Hover-Akkord gewinnt) akzeptabel?
8. **X = Camera Control:** Centerline wandert dafür ins Menü/Taste C. Einverstanden?
9. **R3 tippen = Recenter:** in Follow zusätzlich Offsets zurücksetzen (Vorschlag) oder nur Kamera?
10. **Flugmodus-Tasten `[ ]`** als Abkürzung ok?
11. **Race-Preset:** Inhalt (Rates/Expo, Camera fixed, Assist off). Wer legt die Werte fest?
12. **Orbit:** bleibt wie geplant in 1.5 (Enum reserviert)?
13. **Action-Gimbal** Standard AUS, Grenze ±90° ok?
14. **Fahrerwahl ohne Auswahl:** erster D-Pad-Druck wählt Fahrer unter dem Fadenkreuz, sonst den Führenden (Vorschlag).
15. **Übergabe nach Release in Acro:** Hover-Assistenz bis Stickeingabe >25 % (Vorschlag), oder zeitlich begrenzt?
16. **Top-Down-Assist-Standard** für Bestandsnutzer = bisheriges Verhalten (steht in den Vorgaben), neue Acro-Profile Off. Bestätigen.
17. **Hinweise:** max. 8 Einträge, Tastaturnamen statt Glyphen bei Tastaturbetrieb ok?
18. **Deadzones:** Free/Follow-Test mit 7/5/3 % (Astra) in 1.4 oder später?
19. **Startup Mode** Standard: Follow local rider mit Free-Flug als Rückfall (heutiges Verhalten) beibehalten?
20. **Studio-Format:** Muss GoPro-Gimbal im Export markiert werden (nein: Laufzeit-Option, Vorschlag).

## 15. Risiken
- Größter Umbau: `drone::heading` wird in vielen Dateien gelesen (Schatten, Sound, Viewpoints, Landung, OSD). Alpha 4 stellt sie schrittweise um, jede Verwendung bekommt explizit `bodyYaw`, `camYaw` oder `moveDir`.
- Hover-Priorität gegen Zoom auf den Schultertasten: erste Quelle möglicher Fehlbedienung, deshalb Alpha 3 mit eigenem Test.
- Kein Spieltest im Cloud-Build möglich; alle In-Game-Punkte macht Dominik am Gaming-PC, HomeServer prüft nur Laden/Menüs.
- Datei-Kompatibilität: Rückweg über `.bak_1_3_2`; alte Versionen ignorieren unbekannte Schlüssel.
