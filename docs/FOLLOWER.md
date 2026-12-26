# Follower camera

Goal: a cinematic FPV broadcast chase in the style of MXGP drone footage. Tuned over about 40 recorded test flights. Everything is in `chase.h`; the values below are the current defaults ("Balanced" preset).

## Terms

- `p`: smoothed aim point (rider + 1 m). `point(r)`: live position + 1 m.
- Heading is clockwise; `dir(h) = {sin h, 0, cos h}`.
- `orbitA`: orbit angle around the rider. 0 = straight behind, +-90 deg = beside him.
- Modes: 0 free, 1 aim only (camera turns, position is flown by hand), 2 follower.

## Position

- Goal = rider + orbit direction x radius. A PD controller flies there: `desired = riderVelocity + (goal - pos) * chase`, `force = (desired - v) * accel`, capped at `accel * 5.7`.
- Gap behind the rider: `min(4.3 + 0.03 * speed, 5.2) m x dist`. Orbit radius `4.5 x dist`, at jumps 5.0.
- Beyond 1.5x the wanted gap (at least 7 m) extra closing speed is added, so the drone does not fall far behind.
- "Behind" is measured along the rider's real direction of travel (follows within about 0.1 s). A lagging reference puts the drone on the **inside** of corners and cancels the orbit - this was a real bug.

## Corner orbit

- `antTurn14`: change of track direction on the centerline from 6 m behind to 22 m ahead of the rider, in his direction of travel. Without a centerline: yaw rate x 0.8, on the ground only.
- Progressive curve, degrees of turn -> share of the maximum angle: 10 -> 0, 20 -> 0.15, 30 -> 0.35, 40 -> 0.65, 50 -> 0.9, 60+ -> 1.
- Maximum = "Orbit angle in corners" (65 deg); reduced to 40 deg for turns above 120-170 deg (hairpins).
- The drone swings to the **outside** and looks into the corner.
- Dynamics: in 0.75 s, out 0.95 s, rate <= 55 deg/s, acceleration <= 110 deg/s^2. A change of side only after 0.30 s of a stable opposite turn. Frozen while the rider is more than 1 m in the air (whips must not swing the camera).
- The real position angle is capped at 75 deg off straight-behind.
- Rule from testing: rather one fly-by less than a hectic change of perspective.

## Height

- "Follow height" 1.15 m, sinking to 0.85 m between 12 and 30 m/s, up to 2.1 m in a full orbit.
- Before a ramp: + "Climb before jumps" (1.2 m). In the air: at least bike + 1.0 m, at most bike + "Airborne height" (1.6 m).
- Up rate 6/s, down 3.5/s, 6/s when the rider has dropped more than 1.5 m below (landing, downhill).
- Terrain clearance along the drone's own path for the next 0.9 s; raised height is damped so a berm does not throw the drone up.

## Look

- The camera points straight at the **live** rider position, smoothed by "Look response" (0.05 s). In an orbit it leads 0.25-0.65 m along his way.
- Pitch is limited to -25 deg (horizon stays in the picture), but the limit yields so the rider is never lower than 55 % of the way from the centre to the bottom edge.
- Roll: 0.25 of the bike's lean, at most 12 deg, none in the air.
- Camera rotation (0.6.5) runs on a critically damped spring: the turn rate never jumps. Follower: time constant = "Look response" (min 0.04 s). LOCKED IN: "Lock smoothing" (0.22 s) - orbiting a locked rider by hand used to snap the view at every network step. The rider is kept in the picture by hard limits (yaw within 0.9, pitch within 0.8 of the vertical half field of view).
- Manual movement while LOCKED IN (0.6.6): the picture leans only with the sideways stick (about 4 deg). Leaning by the measured acceleration (0.6.5) rolled it 25-30 deg and flipped sides while orbiting, because the camera turns with the rider.
- Rider switch: the spring starts at 0.6 s and tightens back to its normal value over ~1.2 s (smoothstep), so the turn to the new rider eases in and out. Taking over from free flight starts from the drone's own view.

## Safety

- Braking distance on the real closing speed to the live bike: `allow = sqrt(2 * 10 * max(d - 3.3, 0))`.
- Hard minimum distance 3.0 m to the target, 2.2 m to other riders; a soft bubble of 2.5 m in the steering.
- The drone never passes in front of the rider: level with him it swings out sideways.
- Line of sight: `zbuf::top` / `zbuf::wall`; the goal is pulled in front of an obstacle (not closer than 3.3 m). HUD debug shows `WALL`.

## Rider switch and idle

- D-pad left / right: next rider in race order. The drone flies over the track (up to 12 m above), with a speed proportional to the remaining distance (2-35 m/s) - no teleport, no slingshot.
- With nothing locked (started from the pit), the d-pad picks the leader (right) or the last rider (left).
- Rider standing for more than 1.5 s: slow orbit with breathing radius and height. Sticks override (side = orbit, forward = distance, LT / RT height); automatic again after 3 s.

## Switched off

- Surprise overshoot on crashes / spins (the drone keeps its momentum and swings past): computed as `dbgCrash` but disabled with `if(false && ...)`. It looked hectic.

## Settings (F8)

| Id | Label | Default | Presets Smooth / Balanced / Aggressive |
|---|---|---|---|
| `dist` | Follow distance | 1.0x | 1.1 / 1.0 / 0.95 |
| `height` | Follow height | 1.15 m | 1.3 / 1.15 / 1.0 |
| `chase` | Catch-up strength | 3.4 | 2.9 / 3.4 / 4.2 |
| `accel` | Acceleration | 10.5 | 9 / 10.5 / 13 |
| `maxspeed` | Max speed | 75 m/s | 65 / 75 / 85 |
| `anticip` | Corner anticipation | 1.0 | legacy, hardly used |
| `orbit` | Orbit angle in corners | 65 deg | 50 / 65 / 80 |
| `jumpclimb` | Climb before jumps | 1.2 m | 1.4 / 1.2 / 1.0 |
| `airh` | Airborne height | 1.6 m | 1.8 / 1.6 / 1.4 |
| `jumpreact` | Jump reaction | 0.45 s | 0.55 / 0.45 / 0.35 |
| `lookresp` | Look response | 0.05 s | 0.08 / 0.05 / 0.03 |
| `locksmooth` | Lock smoothing (LOCKED IN) | 0.22 s | 0.32 / 0.22 / 0.14 |
| `bank` | Share of bike lean | 0.25 | 0.2 / 0.25 / 0.35 |
| `manual` | Free flight speed | 18 m/s | 12 / 18 / 25 |
| `boost` | Boost speed | 45 m/s | 35 / 45 / 60 |

## Debugging

Ctrl+D adds `Curv | Orbit is/want | dist | Air` to the HUD and writes four lines per second to the log:

`flw orbit=.. want=.. rate=.. dist=.. curv=.. air=.. crash=.. wall=.. brake=..`

## Rider switch (0.7.1)

D-pad switch: the camera spring turns to the new rider in about 0.9 s (easing back to the normal response over 1.25 s), without the hard "rider stays in the picture" limit, which snapped the view onto the new, far rider in one frame. The flight over the track is capped at 60 m/s (was 35: a far switch took 10 s and more).

## Balanced tuning, crash camera (0.8.6)

- Balanced after the outdoor review: follow height 1.15 -> 1.25 m, look response 0.05 -> 0.06 s, share of bike lean 0.25 -> 0.20. Orbit 65 deg, catch-up 3.4, acceleration 10.5 unchanged (frozen).
- Crash camera: the game's race feed reports each rider's crash state (SPluginsRaceTrackPosition_t m_iCrashed, our Rider::crashed). While the followed rider is crashed: the orbit freezes, the idle orbit is off, the drone rises slowly towards 2.5 m over the ground and backs off to ~6 m on the side it was on, still aimed at him. When he is up again it blends back into the normal follower over 1.5 s. Log: "chase: rider crashed - crash camera" / "rider up again".
- Not yet checked: the local rider (telemetry) carries no crash flag - the crash camera works for riders from the race feed (replays, online, AI).

## Centerline OFF distances, OSD fixes (0.9.1-0.9.2)

- Review of a centerline-off clip: with "Centerline OFF" the follower keeps a little more room - base 4.8-5.8 m (was 4.3-5.2), corner orbit radius 5.0 m (4.5), jump distance 5.6 m (5.0); the reactive corner estimate looks 0.65 s ahead (was 0.8). Max orbit 65 deg, catch-up 3.4, acceleration 10.5 unchanged. Centerline ON is unchanged.
- Idea for later (from the review): a hybrid - the bike's real direction first, the centerline only for early jump / corner warning (turn about 75 % rider motion / 25 % centerline, trust the rider more when he is off the ideal line, fully reactive without a centerline).
- OSD: the strip beside the state pill starts at the pill's round end (no double layer behind FOLLOW); no crosshair in follow / watch.

## Alpha 5C: Follow Consistent / Dynamic, stabiles Ziel, Crash-Tracking

**Untersuchung (chase.h, alpha.4) – was vor einem Sprung / in einer Kurve passiert.** Der „Gummiband"-Eindruck hat mehrere Ursachen, die sich addieren:
1. `jumpPrep` steigt in 0,12 s auf 1, sobald `rampAhead > 0.18` (Rampe in 14–24 m Sicht) oder `air > 0`, und fällt nur in 0,5 s. Bei Folgesprüngen kommt es nie auf 0.
2. Es öffnet den Abstand: `g2 = gap + (5.0/5.6 · dist · offFar − gap) · jumpPrep`, und erzwingt `wantOrbit = ±0.96 rad` (55°) zur Seite, solange die Kurve schwach ist (`|turnDir| < 0.5`; ohne Kurve immer nach rechts, weil `turnDir > 0 ? -1 : +1`). Hartes Umschalten bei `|turnDir| = 0.5`; die 0,3-s-Entprellung `flipT` gilt nur für den Kurvenanteil.
3. `radius = g2 + (4.5/5.0 · dist · offFar − g2) · |orbitA|/1.2`: mit steigendem Orbit wird der Radius wieder KLEINER (zum Beispiel 5,8 → 4,5 m) – die Drohne schwingt zur Seite und rückt gleichzeitig näher. Das ist das „Näherkommen vor dem Sprung".
4. `gap` selbst wächst mit der Geschwindigkeit (`4.3 + 0.03 · pace`, Deckel 5.2 / 5.8): beim Bremsen vor dem Sprung schrumpft der Abstand um bis zu 0,9 m.
5. Der Orbit wird nur bei `air > 1 m` eingefroren, `jumpPrep` zwingt ihn schon bei `air > 0`; nach der Landung fällt `jumpPrep` in 0,5 s, der Orbit kehrt aber mit τ = 0,95 s zurück: rund 1,5 s „falsche" Position nach jedem Sprung. `jumpclimb · jumpPrep` hebt zusätzlich die Höhe.
6. Zustand von früheren Zielen blieb stehen (`orbitA`, `jumpPrep`, `yawRate`, `paceAvg`, `cut`, `clr`, Brems-Geschwindigkeit …): jetzt `chase::resetFollowState()` bei jedem neuen Lock, Fahrerwechsel und Streckenwechsel.

**Umsetzung.** Die Formations-Entscheidung (Abstand, Seite, Orbit, Klettern) ist nach `follow_form.h` herausgelöst (reine Funktionen); die physische Bewegung (Feder zum Ziel, Geschwindigkeitslimit, Bremsweg, Terrainschutz, Kollisionsblase, Sicherheitsregeln) bleibt unverändert in chase.h. **Dynamic** = Formeln von alpha.4 (die Prüfung vergleicht sie über 1,2 Mio. Bilder mit einer Kopie des alten Codes: größte Abweichung 0). **Consistent** (Standard) = Abstand `4.6 · Distance · offFar` (4.6 ist der Divisor beim Einrasten, also bleibt genau der Abstand, den der Pilot hatte), Seite `offSide`, Höhe `height + offUp`; Sprung, Rampe, Kurve und Geschwindigkeit ändern weder Abstand noch Seite (kein Orbit, kein g2, kein jumpclimb). Terrainschutz, Bremsweg, Kollisionsblase und die Höhenbegrenzung in der Luft bleiben aktiv. Die Tuning-Schlüssel (`orbit`, `jumpclimb`, `jumpreact`, `anticip`, …) wirken in Dynamic wie vorher.

**Stabiles Ziel (`stable_target.h`).** Das Spiel liefert nur die Bike-Position und ein Crash-Flag (keine Fahrer-/Bike-Trennung, keine Geschwindigkeit). Beim Fahren ist das Ziel die Rohposition, Bit für Bit (kein globales Glätten: Whips, Scrubs und Bremswellen kommen unverändert an, die Filter des Followers bleiben kontextbezogen). Im Crash ein virtuelles Ziel in einer Totzone (0,35 m horizontal, 0,20 m vertikal, kein Vorhalt): Riding → CrashDetected → Sliding → Settled (0,5 s unter 1,5 m/s) → Recovery (Versatz klingt in 1,5 s ab, das Ziel bleibt nie hinter dem Bike zurück) → Riding; Respawn (> 10 m Sprung in einem Telemetrieschritt) setzt sofort zurück. Follow, Watch und manuelles Target Lock zielen auf dieses Ziel (`chase::point`); Kollisionsblase und Bremsweg bleiben auf der Rohposition (`chase::rawPoint`). Startwerte, im Spiel nicht bestätigt.

**Fremde Drohnen:** der Pan/Tilt der FPV-Kamera wird wie die Position zwischen zwei Paketen interpoliert (nur beim Zeichnen; keine neuen Daten auf dem Draht, Paketgröße und Rate unverändert, kein Action-Gimbal).

Test: `sh tools/follow_test.sh [Ordner]` (118 Prüfungen). Teil A prüft den Produktionscode gegen den alten, Teil B den Produktionscode des stabilen Ziels, Teil C ist ein **vereinfachtes Modell** (Punktmasse mit dem Federgesetz von chase.h, ohne Terrain, Blase und Bremsregeln; Rampe/Luft/Kurve aus dem Pfad abgeleitet): es zeigt, was die Formation tut, nicht wie es sich im Spiel anfühlt. Szenarien 17–19 (Respawn, Fahrerwechsel, Zielverlust) haben im Modell keine „rider warped"-Logik des echten Followers; geprüft wird nur, dass alles endlich bleibt.

## Alpha 5E: Höhe, manuelles Neupositionieren, Fahrerwechsel, Telemetrie

Auslöser: Rückmeldung eines externen Testers (Follow bewegt sich über Whoops auf und ab, Zoom/Fisheye-Eindruck bei MRP3-Klick, Wunsch nach unabhängigem Verschieben der Kameradrohne). Alle Zahlen unten stammen aus **vereinfachten Modellen** (`tools/*_test.cpp`, gleiche Header wie im Plugin, aber kein Spiel, kein Terrain-Look-ahead, keine Kollisionsblase). Sie belegen Richtung und Größenordnung, nicht das Spielgefühl.

### Vertikale Architektur (Review von `chase.h`)
`riderGround` (Bodenhöhe unter dem Fahrer) → `hBase` (Grundhöhe, in 5C geschwindigkeitsabhängig: der Grund, warum Consistent die Höhe trotzdem änderte) → `hWant` + `formClimb` → `air` (Sprung-Regel) → `baseY`-Filter → `goal.y`. Neu in `altitude.h`:

| `alt_ctrl` | Name | Referenz | Wann |
|---|---|---|---|
| 0 | Stable | τ 1,2 s, max. 1,5 m Abstand, Höhenänderung ≤ 2,5 m/s | Broadcast |
| 1 | Terrain Follow | τ 0,3 s, max. 0,8 m | Hybrid FPV, Standard bei Consistent |
| 2 | Dynamic | roher Boden, 5C-Formel | Standard bei Dynamic (bit-nah 5C) |

Stable nimmt in der Luft nie ein tieferes Ziel als `bikeY + 1,5 m`. `vtrack` (0–100 %) skaliert, wie stark der Blick der Höhe des Fahrers folgt (Referenz 1,2 s). Modell: Whoops 0,25 m / 2,4 Hz: Referenz-RMS Stable 0,010 m, Terrain 0,038 m, Dynamic 0,177 m (roh 0,177 m). Rhythmusabschnitt: Höhen-Wippen Broadcast 0,00 m gegenüber 0,32 m (5C-Standard). Kamerawinkelgeschwindigkeit (95 %) 32 °/s bei vtrack 100 → 19,9 °/s bei 60 %, Framing-Maximum 5,5° (vs. 3,9°). Deshalb ist **Broadcast vtrack = 60**.

### Manuelles Neupositionieren (`manual_form.h`, `man_indep` = 1)
In 5C bewegte der Stick nur das Ziel; die Drohne folgte über dieselbe Aufhol-Feder (Verzug = Tempo / catch-up). Jetzt gibt es einen eigenen Regler (Orbit, Distanz, Höhe) mit Geschwindigkeits- **und** Beschleunigungs-Vorsteuerung (nur mit Beschleunigungs-Vorsteuerung ist der manuelle Anteil exakt; reine Geschwindigkeits-Vorsteuerung überschwingt wegen der Nullstelle bei −catch-up). Standardwerte: Orbit 90 °/s, Orbit-Beschleunigung 270 °/s², Distanz 8 m/s, Höhe 6 m/s, Boost ×2 (L3, optional Umschalten `man_toggle`). Begrenzung: Tangentialtempo ≤ 22 m/s, Querbeschleunigung ≤ 14 m/s² (Boost +½ des Faktors), Verzugs-Ausblendung 2,5 → 7,5 m. Automatisches Verfolgen (catch-up, accel, max speed) bleibt davon unabhängig.

Modell (`manual_reposition.csv`, 60 fps, 2 s voller Stick, Gerade 12 m/s): Latenz bis 0,25 m 0,20–0,22 s für 5C-Standard **und** Tester-Einstellungen (5C-Offset: 0,22 / 0,43 s); 90°-Orbit bei 5/10/15/25 m: 1,27/1,72/2,12/2,73 s (Tester); Überschwingen ≤ 0,07 m bei ≤ 10 m; maximaler Radiusfehler ≤ 0,1 m (5C-Offset: 9,9 m bei 5 m); Beruhigung 0,13–0,65 s. Grenzen: bei 25 m nur 43 °/s (Tangentialgrenze). In Kurven bleibt ein Rückwärtsanteil, weil das automatische Verfolgen weiterarbeitet (kein Fehler des Reglers); Radiusfehler dort 0,3–2,4 m bei Tester-Einstellungen. Verhalten mit anderen Fahrer-Bewegungen: `manual_traces.csv`, Plot `manual_orbit_R10.svg`.

### Shot-Presets (`shots.h`, F8 Follower)
Broadcast (Consistent, Auto-Kamera 2, Stable, Abstand 1,5, Höhe 4 m, accel 4, max 45 m/s, vtrack 60) und Hybrid FPV (Terrain Follow, Abstand 1,05, Höhe 1,4 m, accel 6, max 60, vtrack 100). Wer einen Preset-Wert ändert, landet bei „Custom“.

### Fahrerwechsel (`switch_plan.h`, `sw_smooth` = 1)
Vektor-Planer mit Ruck-/Beschleunigungsgrenze, Geschwindigkeitsband nach Distanz (3/6/12/26/40 m/s bei 0/10/30/100/300 m), gedrosseltes Steigen/Sinken. Modell (`switch_compare.csv`): relative Spitzengeschwindigkeit 13–25 m/s statt 40–60 m/s, Spitzenkraft ≈ 9–15 m/s² statt 59,9 (Sättigung), Ruck ≈ 100 statt 3447 m/s³. Preis: längere Dauer (60 m: ≈ 8 s statt 4,3 s; 150 m: ≈ 12,6 s statt 5,9 s). Schalter `sw_smooth` 0 = altes Verhalten.

### Telemetrie-Puffer (`tele_filter.h`)
Ankunftszeit-basierter Jitterpuffer: Verzögerung = Lücke + 3·Abweichung + 30 ms (0,1–0,6 s), kubische Hermite-Interpolation, begrenzte Extrapolation (≤ 0,25 s Weg), Aufhol-Limit (Fahrertempo + 40 m/s) statt Sprung nach Aussetzern; Warp nur bei > 6 m **und** > 150 m/s (5C: jeder Sprung > 6 m, ein 70-m/s-Fahrer auf 10 Hz wurde als Warp gewertet: Modellfehler 5,6 m → 0,79 m). **Kein Protokoll, keine neuen Daten.** Modell (`tele_compare.csv`): gesunde Ströme ≈ gleichauf mit 5C (lokal 100 Hz rms 0,197 vs. 0,169 m, also etwas schlechter), bessere Sprünge (Spitzen-Stream Sprung 8,05 → 1,98 m, 500-ms-Loch 10,49 → 1,98 m, 25 % Verlust 0,88 → 0,65 m, Wiederholungen acc95 939 → 279), dafür bei Aussetzern höhere Verzögerung (bis 0,36 s) und bei Spitzen/Loch größerer RMS-Fehler (3,0 vs. 2,9 m bzw. 2,0 vs. 1,8 m): geglättet, nicht genauer. Echte Latenzen im Spiel nicht gemessen.

### Offen / nicht belegt
„Fisheye“ bei MRP3-Klick: Ursache nicht verifiziert (Hypothese: Kamera-Moduswechsel des Spiels bei Spectate-Auswahl); Diagnose über `fovdiag`/`holdExternalCamera`, braucht Spielbelege. Terrain-Abstand (Hügel) ist im Modell nicht abgebildet; die realen Regeln in `chase.h` bleiben aktiv.

## Alpha 6 Nachuntersuchung: Dauer des Fahrerwechsels und Kameraschwenk beim Überflug

**Dauer.** `switch_compare.csv` (Alpha 5E, 60 Fälle je Variante): Broadcast sanft Median 8,4 s (alt 3,8 s), Maximum 18,45 s (150 m, Fahrer 30 m/s); 32 von 60 sanften Fällen dauern länger als 7,7 s. Die in Alpha 6 berichteten "bis 7,7 s" waren nur der Einzelfall 5C-Standard, 5 m, 30 m/s; das Maximum war falsch angegeben. Ursache der Länge: Beschleunigung der Annäherung 4 m/s² (`swp::Cfg.aUp`), Ruck 14 m/s³, Geschwindigkeitsdecke nach Entfernungsband (`band`) und 60 % der Follower-Höchstgeschwindigkeit. Ein Fahrer mit 30 m/s verlangt zuerst das Durchbremsen der Relativgeschwindigkeit (−15 → +18 m/s) bei 4 m/s². Neu: `swp::Cfg.bandK` (Skalierung der Decke, Standard 1 = unverändert). Bewertung der Presets Cinematic/Balanced/Fast: `switch_presets.csv`.

**Kamera, 10 798 °/s.** `cam_rate_degs` war der Gier-Winkel der Richtung zum Fahrer (atan2) je Bild. Bei 180°-Fällen fliegt die Drohne in der Simulation exakt über den neuen Fahrer (gleiche Linie, horizontaler Abstand 0,00–0,05 m): die Richtung springt zwischen zwei Bildern um 180° = 180° × 60 fps = 10 800 °/s (bei 30 fps 5400, bei 144 fps 25 920). Das ist ein Richtungssprung (kein Winkel-Wrap, keine Nullentfernung: der Abstand bleibt ≥ 3 m, Sicherheitsblase). Die echte Winkelgeschwindigkeit der Blickrichtung (3D) liegt bei 110–290 °/s (`look_dir3d_rate_degs`). Aber: der Produktionspfad (chase.h, Look-Block) machte daraus einen echten Kamera-Snap: die harte Bildgrenze (nach der langsamen Phase) zog die Blickrichtung um 149° in EINEM Bild (alle Bildraten, 32 von 108 sanften Fällen je Bildrate; 30 Überflüge auf der Linie, 2 seitliche Nahvorbeiflüge). Auch Seitenversatz bis 2 m des neuen Fahrers gibt 85–135° pro Bild (`switch_camera_lateral.csv`). Korrektur: `rig::aimStep` (Feder + Grenze + Drehbegrenzung 360°/s je Bild, `rig::MAX_TURN`); chase.h und `tools/switch_test.cpp` (Teil C) nutzen dieselbe Funktion. Fälle, in denen die Kamera nie schneller als 360°/s dreht (222 von 324), sind mit und ohne Begrenzung bitgleich. Offen bleibt, dass das Modell keine echten Strecken kennt.

## Alpha 6.1: Classic Chase als Standard, Ursachen des falschen Abstands
- **Ursache 1:** Ein Lock aus freiem Flug (A) oder Watch -> Follow übernahm den Abstand und die Höhe der Drohne in diesem Moment als dauerhafte Formation (`offFar = horizontal / (4,6 x Distance)`, `offUp = Höhe - height`), auch bei Alpha 6 und 1.3.2 (die "bleibenden" 8,8 / 20,6 / 33 m aus dem Video). F6-Start setzte alte Werte nicht zurück. Jetzt: `form::lockBase()` übernimmt den Abstand nur noch im Stil Dynamic; in Consistent ist die Basis immer die Voreinstellung (offFar 1, offUp 0). F6 / Neustart setzt die Formation zurück.
- **Ursache 2:** Nach 1,5 s Stillstand des Fahrers kreiste die Drohne automatisch um ihn und "atmete" (Radius bis x1,6, Höhe) in jedem Stil. Jetzt nur noch im Stil Dynamic; in Consistent bleibt die Drohne hinter dem Fahrer, ein Stick-Schwenk bleibt bis der Fahrer wieder fährt (`form::idleOrbit`).
- **Voreinstellungen (Distance x 4,6 m = Meter hinter dem Fahrer, Height = Meter über dem geglätteten Boden unter dem Fahrer):** Classic Chase (`shot_preset` 3, Standard für neue Profile) Distance 1,3 = 6,0 m, Höhe 1,8 m, Consistent, Terrain Follow, catch-up 3,4, accel 10,5, max 75. Broadcast: Distance 2,6 = 12 m, Höhe 4 m, Stable, ruhiger (catch-up 1,0, accel 4, max 45). Hybrid FPV unverändert. Bestehende Profile behalten alle Werte; "Follow (my settings)" im Quick Menu lässt sie unberührt.
- **Reset Shot / R3 tippen (Modern) in Follow:** setzt offFar/offUp/offSide und einen gewählten Standseitenwinkel zurück, die Drohne fliegt weich in die Position hinter dem Fahrer (kein Sprung, gespeicherte Werte bleiben).
- **Ansicht:** Neue Profile starten mit Action-Gimbal an (die Action-Kamera folgt dem Fahrer); ohne Gimbal heißt die Ansicht "Action (body fixed)".
- **Modell/Test:** `tools/follow61_test.sh [Ordner]` (vereinfachtes Modell, nicht das Spiel): SX-Runde mit Startgatter, Beschleunigung, Bremsen, 180°-Anlieger, Whoops, Sprung, Sturz, Respawn; Seitenfahrt mit Reset; Ping-Aussetzer; 30/60/144 FPS und ungleichmäßige Telemetrie.

## Alpha 6.1b: corner swing-out and the follow log

- New key `swing` (F8 > Follow & Watch, 0-100 %): in follow style Consistent the drone swings out around the rider in corners (the Dynamic corner orbit, scaled) at an unchanged distance, and above 0 it also climbs slightly before a jump. 0 = alpha 6 behaviour (existing profiles keep it). Classic Chase 60 %, Broadcast 40 % (orbit 65), Hybrid 0.
- Follow log: Ctrl+D toggles `debug`; while Follow runs, 20 lines/s `flwcsv,...` go to the plugin log (header once). 40 columns: time, rider id, mode, rider pos/vel, drone offset/vel, horizontal distance, behind/lateral, gap, goal, orbit, air, ramp, crash state, wall/cut, switch timer, commanded velocity, base height, pace, formation offsets, idle timer, dt. Use it to measure closeness at jumps, ramps, crashes and wall cuts.
- The simplified model in `tools/follow61_test.cpp` does not reproduce the 3 m closeness from the recordings; the cause is not yet measured.

## Follower pumping in halls (1.1.7)

Report from a supercross hall: the drone closed in on the rider and backed off again over rhythm sections. Cause: the line-of-sight check (`zbuf::wall`) treated roof beams and lights, seen from below while the drone climbed for a jump, as a wall (cell top far above its floor) and pulled the goal in (fast in, slow out). Now only surfaces at most 1 m above the eye count as a wall top, walls are 1.2-6 m tall, the pull-in is slower (4/s) and holds 0.6 s before it relaxes (1.2/s).
