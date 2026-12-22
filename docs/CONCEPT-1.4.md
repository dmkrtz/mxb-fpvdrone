# MXB FPV Drone 1.4.0: Architektur (Controls & Camera Overhaul)

Status: **Historisches Planungsdokument (Stand 2, 18.12.2026).** Es wurde in den Alphas 1 bis 7.x weitgehend umgesetzt, aber nicht nachgeführt: Wo es vom Code abweicht, gilt der Code. Was gebaut wurde, steht in `INPUT.md` (Eingabeschicht), `STATE-CONFIG.md` (Zustand, Einstellungsdatei), `RIG.md` (Bezug, Körperkurs, Kamera), `FOLLOWER.md`, `ACRO.md`, `SETTINGS.md` (alle Einstellungen), `PARAMETRIC-ALPHA-7.2.md` und `LED.md` (Modelle) und `ROADMAP.md` (offene Punkte). Die offenen Entscheidungen (O1 bis O16) und Begründungen unten bleiben als Hintergrund stehen; Verweise aus Code und Docs auf Abschnittsnummern bleiben gültig.
Basis: 1.3.2 (Branch `claude/project-thread-z2379i`, Commit 16087b6). Plugin-Texte bleiben Englisch, dieses Dokument ist Deutsch.
Quellen: Stand 1 dieses Dokuments (f6226b4), dmkrtz's "Architecture Decisions – MXB FPV Drone 1.4" (18.12., §1 bis §13), der 1.3.2-Code (`drone.h`, `chase.h`, `acro.h`, `tune.h`, `online.h`, `pad_route.cpp`) und der MXB-UI-Code (`mxb-ui/src/loader.cpp`, `web/plugins.js`, `web/nav.js`, `documentation/MXBIKES-HTMLUI-PLUGINS.md`).

Kennzeichnung: **[E]** = von dmkrtz entschieden. **[R]** = Empfehlung aus dem Review, braucht seine Bestätigung, wenn sie Produktverhalten betrifft. **[V]** = im Code geprüft. **[!]** = Widerspruch, Grenze oder neuer Konflikt.

---

## A. Review-Befunde (Zusammenfassung)

Das Review hat Stand 1 nicht übernommen, sondern gegen Code und Entscheidungen geprüft. Die wichtigsten Befunde, Details in den Abschnitten:

| # | Befund | Art | Abschnitt |
|---|---|---|---|
| A1 | In 1.3.2 ist `heading` gleichzeitig Körperkurs, Kamerakurs und **Bezug der Stickbewegung** (`target = speed*(sin(heading)*forward+…)`). Dreht sich der Körper in 1.4 automatisch zur Bewegung und bleibt der Stickbezug am Körper, fliegt "LS rechts halten" einen Kreis. Stand 1 hatte das nicht gelöst. | [!] Rückkopplung | 4 |
| A2 | Mit "Movement Direction" hat das Pad in Free Look / Target Lock **keine Yaw-Eingabe** (RS gehört der Kamera). Ein Stickbezug muss trotzdem definiert werden, sonst kann man am Pad nie umdrehen. Empfehlung: Bezug beim Ansetzen des linken Sticks auf die Kamerarichtung einrasten. | [!] Lücke, [R] | 4.3 |
| A3 | Kamera-Pan im Modus "Hold" körperbezogen gespeichert hieße: dreht sich der Körper automatisch, dreht das Bild mit. Empfehlung: im Free Look die **Welt-Blickrichtung** halten, Pan = Differenz zum Körper (wie ein Gimbal), an der Grenze mitgezogen. | [R] | 5.2 |
| A4 | Follow hat heute "Orbit angle in corners" bis **120°** und einen Idle-Orbit von 90°. Body = Bewegungsrichtung plus FPV-Grenze ±90° plus "Follow = clamp" [E] heißt: In Kurven verlässt der Fahrer teilweise das Bild. Das ist eine Regression gegenüber 1.3.2, wo der Körper immer zum Fahrer zeigt. | [!] Widerspruch zu §2 | 6.3 |
| A5 | §2 beschreibt Target Lock in **Acro Manual** ("never auto body rotation"), die 1.3.1-Entscheidung sagt aber: kein Pan in Acro/Race. Beides zusammen geht nur, wenn Target Lock in Acro Manual erlaubt ist. | [!] Widerspruch | 3.2, O4 |
| A6 | Stand 1 nannte als Rückfall "sonst den Führenden". Das widerspricht §10 [E]. Gestrichen. | [!] korrigiert | 7 |
| A7 | Stand 1 hatte Z/X einzeln als Zoom. §3 [E]: Zoom nur PageUp/PageDown, Z+X = Hover. Z und X allein haben in 1.4 keine Funktion. | korrigiert | 8.3 |
| A8 | **F7 ist doppelt belegt:** MX Bikes Standard = Telemetrie (Kommentar in `mxb-tracktalk/src/tracktalk.cpp:71`) und MXB Runtime Fixes = eigenes Menü (Standard `hotkey=F7`, `mxb-runtime-fixes/src/overlay.cpp:44`). Die Drohne liest Tasten nur mit `GetAsyncKeyState` und **hält keine Taste vom Spiel zurück**, F7 würde also Telemetrie und Runtime-Fixes-Menü mit öffnen. Laut §4 melde ich das, statt eine Alternative zu wählen. | [!] [V] | 8.4, O1 |
| A9 | **`ShowWindow` öffnet während der Fahrt nichts.** Die Anfrage wird gemerkt und erst im Hauptmenü erfüllt, wenn dort nichts davor liegt (`plugins.js` `tryWanted`). Sie bleibt bis dahin hängen (`winPending`, nach Seiten-Neuladen erneut gesendet). Ein Aufruf beim Fahren ließe das Fenster also später ungefragt im Hauptmenü aufspringen. Rückgabe 1 heißt nur "Anfrage angenommen". | [!] [V] | 10.2 |
| A10 | Bei offenem F8-Fenster liest die Drohne das Pad weiter (direkt über XInput), und gleichzeitig navigiert MXB-UI mit dem Pad (`nav.js`: B schließt das Fenster). B gibt also schon in 1.3.2 vermutlich gleichzeitig Follow frei, D-Pad wechselt den Fahrer. Die Drohne erfährt nur `open`/`close` für **ihre eigene** Seite: Wechselt der Spieler im Fenster zu einem anderen Plugin, bekommt die Drohne `close`, obwohl das Fenster offen bleibt. API 3 hat kein Ereignis "Fenster offen". | [!] [V] bestehendes Problem | 10.3 |
| A11 | Die MXB-UI-Doku widerspricht sich: "Hidden … no floating window" (Zeile 374) gegenüber "floating plugin window (F8) still opens while the interface is hidden" (Zeile 409). Die Drohne blendet MXB-UI beim Fliegen aus, daher ist das relevant. Im Spiel zu prüfen. | [!] | 10.4 |
| A12 | Zwei Neigungen werden in 1.3.2 vermischt: in Stabilized ist RS Y `pitch` (Laufzeit, ±82°), in Acro ist D-Pad die gespeicherte Montage-Neigung `uptilt`. Das Konzept muss "Montagewinkel" (gespeichert) und "Blickneigung" (Laufzeit) trennen. | [R] | 5.1 |
| A13 | Der Kamera-Feder-Dämpfer in `chase.h` (Zeile ~600) rechnet explizit mit `k=min(dt,.05)`. Bei kleiner Look-Zeit (0,04 s → ω=50/s) und 30 FPS ist ω·dt ≈ 1,7, nahe an der Stabilitätsgrenze; unter 20 FPS läuft die Kamera wegen der Kappung langsamer. Nicht bildratenunabhängig. Empfehlung: in Teilschritten ≤ 10 ms rechnen (wie die Flugbewegung schon). | [!] Bildrate | 12 |
| A14 | Zeitgeber über `GetTickCount64` haben ~16 ms Auflösung. Die 120-ms-Zoom-Verzögerung und die Select-Hold-Schwelle müssen über die vorhandene QPC-Zeit (`dt`) laufen, nicht über `GetTickCount64`. | [R] | 9.3 |
| A15 | Namenskonflikt: Autopilot "Hold" (Stand 1) und Return Behavior "Hold" [E]. Empfehlung: Autopilot heißt weiter **Watch** (wie heute im Plugin). | [R] Vereinfachung | 3 |
| A16 | Relay: Peers sehen heute nur `drawn` (Position, Kurs, Neigung, Lage). Die Kamera-Teile fremder Drohnen zeigen den Pan nicht. Bytes 25–26 der 28-Byte-Pose sind heute fest `-1` und könnten Pan/Tilt tragen, ohne das Format zu ändern (ältere Clients prüfen, ob sie die Bytes ignorieren). | Grenze, optional | 13 |
| A17 | Tastatur: Weil keine Taste vom Spiel zurückgehalten wird, ist **jede** Drohnentaste gleichzeitig eine Spieltaste (auf der Strecke, im Replay, beim Zuschauen). Die Konfliktprüfung muss die MX-Bikes-Standardbelegung in allen drei Lagen kennen. Bisher ist nur der TrackTalk-Kommentar (V = Ansicht, F7 = Telemetrie, P und I frei) belegt. | [!] Abhängigkeit | 8.4 |

Vereinfachungen, die das Review empfiehlt: (1) eine einzige Kamera-Rig-Funktion für Bild, Modell, Schatten, Ton und Relay, (2) Camera Control je Kontext (Manual / Autopilot) gespeichert statt frei kombinierbar, (3) Return Behavior gilt in Target Lock für den Framing-Versatz statt für den Pan, (4) Z/X ohne Einzelfunktion, (5) Autopilot nur Manual / Watch / Follow / Land.

---

## 1. Ziele und feste Vorgaben

1. **[E]** Basis 1.3.2. Bestehende Funktionen, Kompatibilität der Konfiguration und die MXB-UI-Anbindung bleiben erhalten. Flugphysik unverändert, Acro-Deadzone 5 %.
2. **[E]** Bewegungsrichtung, Körper, FPV-Kamera und Action-Kamera sind in 1.4 unabhängig (§7).
3. **[E]** Cinema entfällt, ersetzt durch Camera Control: Fixed, Free Look, Target Lock (§8).
4. **[E]** Keine R3-Kombinationen. LB/RB = Zoom, LB+RB = Emergency Hover (Acro Manual, höchste Priorität). Select halten = Quick Menu.
5. **[E]** Fahrerwahl und Tracking sind getrennt, auch in Acro. Kein Rückfall auf den Führenden.
6. **[E]** Camera Return Behavior: Hold, Spring, Smooth Return.
7. **[E]** Eine zentrale, aktionsbasierte Eingabe. Hinweise aus echten Bindings und zuletzt benutztem Gerät.
8. **[E]** Race ist ein Acro-Preset, kein eigener Flugmodus. Orbit, Follow-Presets, Look Ahead usw. sind 1.5.
9. **[E]** Die Drohne läuft weiter ohne MXB-UI und TrackTalk.
10. **[E]** Kein Simulieren von Tastendrücken, keine eigene F8-Behandlung, kein zweites Einstellungsfenster.

## 2. Begriffe und Koordinaten

**Welt:** MX Bikes, rechtshändig, `y` oben. Kurs (Yaw) ψ: Blickrichtung `f(ψ) = (sin ψ, 0, cos ψ)`, rechts `r(ψ) = (cos ψ, 0, −sin ψ)`. Positiver Yaw dreht **nach rechts** (geprüft: `d f/dψ = r`). Negativer Pan = links, passend zu dmkrtz's Beispiel "FPV pan −32°" für links.

**Winkelfunktionen:** `wrap(a)` nach (−π, π]. Jede Differenz zweier Kurse geht durch `wrap`. Glättung immer `x += (ziel−x)·(1−e^(−k·dt))`, Raten immer in °/s mal `dt`.

**Gimbal-Reihenfolge (alle Kameras):** `R_cam = R_body_yaw · Yaw(pan) · Pitch(mount + tilt) · Roll(0)`
- Stabilized: Bezugsrahmen der Kamera = nur der Körper-Yaw (horizontstabilisiert). Die sichtbare Schräglage des Modells (`bank`, `bodyTilt`) geht **nicht** in die Kamera und nicht in die Target-Lock-Rechnung ein (sonst zittert der Lock mit jeder Seitenneigung).
- Acro: Bezugsrahmen = volle Lage `acro::R` (Kamera starr am Rahmen). Pan ist in Acro Manual 0 (siehe O4).
- Action: eigener Montagewinkel `atilt`, Pan 0 (Gimbal aus, Standard [E]).

**Target-Lock-Lösung (geschlossene Form):** Zielvektor `d_w = Ziel − Kamera`. Im Bezugsrahmen `d_b = R_refᵀ · d_w`. Dann `pan = atan2(d_b.x, d_b.z)`, `elev = atan2(d_b.y, hypot(d_b.x, d_b.z))`, `tilt = elev − mount`. Danach Framing-Versatz addieren, auf die Grenzen klemmen.
- Singularität: Liegt das Ziel fast senkrecht (`hypot < 0,3 m`), bleibt der letzte Pan stehen, nur Tilt läuft.
- ±180°: Pan wird erst nach `wrap` geklemmt, also nie über ±90°. Ein Kipp-Flip entsteht so nicht. Liegt das Ziel genau hinter der Kamera (|Fehler| > 170°), behält die Klemmung ihre bisherige Seite, bis der Fehler unter 160° fällt (Hysterese gegen Seitenwechsel).

**Referenzszenario [E] als Rechenprobe:** Fahrer fährt geradeaus (ψ=0). Drohne 8 m dahinter, 5 m rechts, 3 m höher, Körper ψ=0. `d_b = (−5, −3, 8)` → `pan = atan2(−5, 8) = −32,0°`, `elev = atan2(−3, 9,43) = −17,6°`. Bei Montagewinkel 0 ist tilt = −17,6°. Das passt zu "FPV pan −32°, tilt −17°" und wird ein Unit-Test.

## 3. Zustandsmodell

### 3.1 Achsen

| Achse | Werte | 1.3.2 | Gespeichert |
|---|---|---|---|
| Flight Mode (FM) | Stabilized, Angle, Horizon, Acro, Acro Trainer, Custom (Race = Acro-Preset) | `tune::fmode`, Custom-Slot | ja (Ints unverändert) |
| Autopilot (AP) | Manual, **Watch**, Follow, Land | `chase::mode` 0/1/2, `landing`, `freeLand` | nein (Start: Startup Mode) |
| Camera Control (CC) | Fixed, Free Look, Target Lock | `cinema`, Follow-Blick | ja, getrennt: `cc_manual`, `cc_auto` [R] |
| Body Heading (BH) | Movement Direction (Standard), Heading Lock | – | ja [E] |
| Camera View (CV) | FPV, 3rd, Action, Top Down | `drone::view` | ja (wie heute) |
| Control Layout (CL) | Game, Mode 2 (+ Gasprofil) | `tune::layout`, `thrIn` | ja |
| Return Behavior (RB) | Hold, Spring, Smooth Return | – | ja |
| Action Gimbal | Off (Standard), On | – | ja [E] |
| Quick Menu | zu, offen (Seite, Zeile, Bestätigung) | – | nein |

Zusätzlich getrennt (dmkrtz §7): Auswahl (`selectedRider`, stabile ID), Tracking-Ziel, Framing-Versatz, Autopilot-Zielpunkt, Zoom je Ansicht, OSD-Wunsch.

### 3.2 Zulässige Kombinationen

| FM-Familie | AP | CC erlaubt | BH wirkt | Hinweis |
|---|---|---|---|---|
| Stabilized | Manual | Fixed, Free Look, Target Lock | nur in Free Look / Target Lock | in Fixed ist Körper = Steuerkurs |
| Acro-Familie | Manual | **Fixed** (O4: Target Lock ja/nein) | nie (Lage ist Physik) | Emergency Hover und 120-ms-Zoomverzögerung nur hier |
| beliebig | Watch | alle drei, Standard Target Lock | nein, Körper nach 6.2 | Position fest |
| beliebig | Follow | alle drei, Standard Target Lock | nein, Körper = Bewegungsrichtung | Grenzen nach 6.3 |
| beliebig | Land | Fixed | nein | Abbruch per Stick/B |

Ungültige Kombinationen und wie das System sie verhindert:
- Acro aktiv **und** Autopilot aktiv: geht nicht. Autopilot schaltet `acro::active` aus, der FM bleibt gemerkt (wie 1.3.2) und greift nach Release.
- Target Lock ohne Ziel: CC fällt nicht um. Die Kamera bleibt stehen (Hold) und das OSD zeigt "No rider selected". Kommt eine Auswahl, läuft der Lock weiter.
- Action Gimbal On in Acro Manual: wirkungslos, weil CC dort Fixed ist.
- Land in Stabilized: nutzt den vorhandenen Waypoint-Landeflug (`freeLand`), in Acro `landing`.
- Quick Menu offen und Moduswechsel: Moduswechsel nur über eine Menüzeile, nie über Nebenwirkung.

### 3.3 Datenmodell (neu `state.h`, Laufzeit)
```
struct Kin{ V pos, vel; V velIntent; };                 // Ist- und Soll-Geschwindigkeit (Stick-Ziel in Welt)
struct Ref{ float refYaw; bool latched; float neutralT; };   // Steuerkurs (Abschnitt 4)
struct Body{ float yaw; float bank, tilt; M3 R; };      // Stabilized: yaw + sichtbare Lage; Acro: R = acro::R
struct Gimbal{ float pan, tilt; float panWorld; float limPan, limTiltLo, limTiltHi; };   // lokal zum Körper
struct Cams{ Gimbal fpv, act; float mountFpv /*uptilt*/, mountAct /*atilt*/; };
struct Track{ int selectedId=-1, targetId=-1; float framingX, framingY; bool limitHit; float limitT; };
struct Ap{ AP mode; V goal; float switchT; };
struct Active{ CV view; M4 renderCam; float zoom[4]; };
```
`drone::heading` verschwindet als gemeinsame Größe. Jede heutige Verwendung bekommt explizit einen der Werte:

| Verwendung heute | neu |
|---|---|
| Stickbewegung Stabilized | `refYaw` |
| Kamera, Ton (Spatial), Fadenkreuz-Auswahl, Land Here | aktive Kamera (`renderCam`) |
| Modell, Schatten, Relay-Pose | `body.yaw` / `body.R` |
| Viewpoints speichern/anfliegen | Kamera-Welt-Yaw (wie heute: Blickrichtung) |
| Acro-Start (`acro::begin(heading)`) | `body.yaw` |
| Top Down Drone Up | `body.yaw` |

### 3.4 Pipeline pro Bild
1. Geräte lesen (XInput, Tastatur mit Fokus, Maus) → Rohzustand.
2. Bindings auflösen → Rohaktionen.
3. Detektoren: Tap/Hold, Chord, Latch.
4. Kontextfilter (Verfügbarkeitstabelle) und Priorität/Verbrauch (Abschnitt 9).
5. Zustandsmaschine (FM, AP, CC, CV, Auswahl, Menü), Übergaben.
6. Steuerkurs `refYaw` (Abschnitt 4), Autopilot-Ziel.
7. Flugregler: Acro-Physik oder Stabilized-Kinematik (unverändert).
8. Körperkurs (Abschnitt 6).
9. Gimbal FPV und Action (Abschnitt 5), Grenzen, Return Behavior.
10. **Kamera-Rig**: eine Funktion erzeugt aus pos, Body, Gimbal und View die Render-Kamera, die Modellpose (`drawn`, Kamera-Teile), Schatten, Ton und Relay-Pose.
11. HUD/OSD/Hinweise aus dem Zustand.

## 4. Bewegungsbezug (Rückkopplung ausgeschlossen)

### 4.1 Das Problem in Zahlen
Bezieht sich die Stickbewegung auf den Körper und dreht der Körper zur Bewegung, gilt für "LS voll rechts": Bewegung = `r(body)`, Körper dreht mit Rate k zur Bewegung, also dreht die Bewegung mit derselben Rate weiter. Ergebnis: ein Kreis mit Radius `v / ω`. Bei 8 m/s und k = 2,5/s etwa 3 m. Genau das soll nicht passieren [E].

### 4.2 Lösung: eigener Steuerkurs `refYaw`
Die Stickbewegung bezieht sich **immer** auf `refYaw`, nie auf den Körper, der automatisch dreht:
`velIntent = speed · (f(refYaw)·LS_y + r(refYaw)·LS_x)`, Höhe über Trigger (wie heute).
`refYaw` ändert sich nur durch eine **ausdrückliche** Eingabe, nie durch die Automatik. Damit ist die Schleife aufgebrochen: Der Körper folgt der Bewegung, die Bewegung folgt nicht dem Körper.

### 4.3 Wer `refYaw` setzt (je Kontext)

| CC | BH | refYaw | Körper | Kamera |
|---|---|---|---|---|
| Fixed | (wirkt nicht) | RS X und ←/→ drehen ihn (Rate wie heute, 1,65 rad/s, 0,1 s Anlauf) | = refYaw | starr am Körper, Tilt per RS Y |
| Free Look | Heading Lock | ←/→ (Tastatur). Pad: keine Yaw-Eingabe, siehe O5 | = refYaw (fest) | RS X/Y Pan/Tilt in Grenzen |
| Free Look | Movement Direction | **[R] einrasten:** Wenn LS aus der Neutralzone kommt (nach ≥ 0,2 s neutral), wird `refYaw` = Welt-Blickrichtung der Kamera gesetzt und bleibt fest, solange LS ausgelenkt ist. ←/→ drehen ihn direkt. | folgt der Bewegung (6.1) | Welt-Blick wird gehalten (5.2) |
| Target Lock | Heading Lock | wie Free Look + Heading Lock | = refYaw | zielt auf Fahrer |
| Target Lock | Movement Direction | wie Free Look + Movement Direction (Einrasten auf die Kamera, die den Fahrer anschaut) | folgt der Bewegung | zielt auf Fahrer |
| Acro-Familie | – | entfällt (Physik) | `acro::R` | starr |
| Follow / Watch / Land | – | entfällt (Autopilot) | 6.2, 6.3 | CC |

Warum Einrasten auf die Kamera [R]: Am Pad gibt es in Free Look keinen freien Yaw-Stick. "Schauen und nach vorn drücken fliegt dorthin" ist die einzige intuitive Art umzudrehen. Weil der Wert während der Auslenkung fest bleibt, gibt es keine Schleife, auch wenn Target Lock die Kamera weiterdreht. Die Alternative (Einrasten auf den Körper) führt zu ruckweisem Lenken und ist nicht empfohlen. Entscheidung: **O2**.

Zusatzregeln:
- Seitwärts bleibt seitwärts: Bei LS rechts bleibt die Bahn gerade, nur der Körper dreht (Movement Direction) oder bleibt (Heading Lock).
- Wechsel Fixed → Free Look: `refYaw` bleibt, Kamera startet bei Pan 0. Wechsel Free Look → Fixed: `refYaw` = Körper, der Pan läuft per Return Behavior auf 0, die Kamera springt nicht.
- Übergabe Autopilot → Manual: `refYaw` = Körperkurs, Geschwindigkeit bleibt und rollt aus (wie heute).
- Waypoints (Viewpoints, Land Here in Stabilized) setzen `velIntent` direkt; der Körper dreht dabei wie heute zum Zielkurs.

## 5. Kameras

### 5.1 Zwei Neigungen [R] (A12)
- **Montagewinkel** (gespeichert): FPV `uptilt` (0..60), Action `atilt` (−30..60), Top-Down-Höhe `tdh`. Ändert sich mit D-Pad ↑/↓ bzw. Home/End, wie in 1.3.2. Das Modell zeigt ihn.
- **Blickneigung** (Laufzeit): Stabilized Fixed und Free Look per RS Y bzw. ↑/↓. Grenze Tilt Limit (Standard −82..+82 gesamt, wie heute `pitch` ±1,43 rad). Das Modell zeigt Montagewinkel + Blickneigung am FPV-Teil, sobald ein Gimbal im Spiel ist (Free Look, Target Lock, Stabilized Fixed).

Offen dabei (Teil von O15): Soll das D-Pad ↑/↓ in Stabilized den Montagewinkel ändern (heute ohne Funktion) oder dort nichts tun, weil RS Y schon neigt? Empfehlung: Montagewinkel, damit es überall gleich ist.

### 5.2 Camera Control [E] mit Präzisierungen
- **Fixed:** Kamera starr, Körper bestimmt die Richtung, Tilt getrennt, kein Pan. R3: keine Aktion [R].
- **Free Look:** RS X Pan, RS Y Tilt (Stabilized Manual), **R3 = Recenter** [E] (läuft per Smooth Return zurück, springt nicht). Gehalten wird **die Welt-Blickrichtung** [R]: `panWorld` = gewünschter Welt-Yaw, `pan = clamp(wrap(panWorld − body.yaw), ±limPan)`; stößt der Pan an die Grenze, wird `panWorld` mitgezogen. So dreht das Bild nicht, wenn der Körper automatisch nachdreht. Spring/Smooth Return führen `panWorld` zum Körper zurück.
- **Target Lock:** löst Pan/Tilt aus dem Ziel (Abschnitt 2), RS verschiebt den **Framing-Versatz** (±0,35 Bildbreite/-höhe), **R3 setzt den Versatz zurück** [E]. Das Ziel bleibt über Ansichtswechsel erhalten. Grenzen und Verhalten jenseits: Abschnitt 6.
- Grenzen [E], unabhängig von FOV und Zoom: FPV Free Look ±45°, FPV Target Lock ±90°, Action Fixed 0°, Action Gimbal ±90°.
- Wiederverwendung: Der vorhandene Feder-Dämpfer aus `chase.h` (Look response / Lock smoothing, Wechsel-Übergang `switchT`) wird zur Glättung des Gimbals und läuft in Teilschritten (A13).

### 5.3 Return Behavior [E]
| Modus | RS | nach Loslassen |
|---|---|---|
| Hold | Rate (max Pan Speed / Tilt Speed) | bleibt |
| Spring | Position (Stick = Winkel bis zur Grenze) | federt zurück (Return Speed) |
| Smooth Return | Rate | nach Return Delay mit Return Speed zurück (ease-out) |
- Erweiterte Werte [E]: Pan Speed, Tilt Speed, Return Speed, Return Delay, Pan Limit, Tilt Limit, Camera Smoothing, Horizon Lock. Bildratenunabhängig.
- In Target Lock wirkt Return Behavior auf den **Framing-Versatz**, nie auf das Tracking. "Hold" hält also den Versatz, der Lock folgt weiter [E].
- Vorschlag Standards (O12): Manual Hold, Autopilot Spring, Return Delay 1,0 s, Return Speed 60°/s, Pan/Tilt Speed 90°/s, Horizon Lock an.
- Horizon Lock an = Roll der Kamera 0 in Stabilized (heute schon so). Aus = Kamera übernimmt die sichtbare Schräglage. In Acro ohne Wirkung.

### 5.4 Action-Kamera [E]
Standard fest ("GoPro"): eigener Montagewinkel, eigener Zoom, kein OSD, kein geerbter FPV-Pan, keine automatische Drehung. Gimbal On: eigene Orientierung (Pan/Tilt) mit ±90°, folgt CC wie FPV, Modell-Teil `pk 2` dreht mit. Ansichtswechsel löscht nie den gespeicherten Zustand der anderen Kamera.

### 5.5 Ansichten
| CV | Kamera | OSD |
|---|---|---|
| FPV | FPV-Gimbal | ja (wenn OSD-Wunsch an) |
| 3rd | Chase hinter dem Körper (Stabilized) bzw. Acro-Chase wie heute | ja |
| Action | Action-Gimbal | nie; OSD-Wunsch bleibt unberührt |
| Top Down | über Drohne / Fahrer, North Up / Drone Up / Rider Up (1.3.1-Logik) | ja |

### 5.6 PAN LIMIT [E]
Anzeige "PAN LIMIT" klein im OSD, wenn der benötigte Pan die Grenze um > 2° überschreitet und das ≥ 0,25 s anhält. Aus, sobald das Ziel wieder < Grenze − 2° liegt. Nie in Action, nie bei ausgeschaltetem OSD.

## 6. Körperkurs

### 6.1 Movement Direction [E] (Stabilized Manual, Free Look / Target Lock)
Eingang: horizontale **Soll**-Geschwindigkeit `velIntent` (Stick) solange LS ausgelenkt ist, sonst die Ist-Geschwindigkeit. Grund [R]: Die Ist-Geschwindigkeit enthält Stöße aus der Fahrerblase und der Bodenkollision, die den Körper sonst zucken lassen.
1. Schwelle mit Hysterese: aktiv ab 1,2 m/s, inaktiv unter 0,8 m/s (Mitte 1 m/s [E]). Inaktiv = letzter stabiler Kurs bleibt (auch beim Schweben).
2. Wunschkurs `ψm = atan2(v.x, v.z)`, Fehler `e = wrap(ψm − body.yaw)`.
3. Rückwärts: bei |e| > 120° gilt die Bewegung als rückwärts, der Körper dreht **nicht**. Erst wenn das ≥ 1,5 s bei > 3 m/s anhält, dreht er mit Höchstrate. Kein plötzlicher 180°-Schwenk.
4. Drehung: `Δ = e·(1−e^(−2,5·dt))`, begrenzt auf ±120°/s · dt. Bildratenunabhängig.
5. Tastatur ←/→ hat Vorrang: dreht Körper **und** `refYaw` direkt; die Automatik ruht bis 1,0 s nach dem Loslassen.
6. Die Kamera bleibt in ihren Grenzen unabhängig (5.2).

### 6.2 Watch [E]
Position fest, Körper dreht nur, wenn das Ziel jenseits der Grenze liegt, und nur um den Überschuss:
`soll = Peilung − clamp(wrap(Peilung − body.yaw), ±(limPan − 10°))`, Drehung mit Feder (Look response), max 90°/s. Innerhalb der Grenze minus 10° dreht nichts, also kein Pendeln an der Grenze. Funktioniert unabhängig von der Standposition [E]. Keine Rückkopplung, weil Watch keine Stickbewegung hat (LS verschiebt den Haltepunkt in Welt-Bezug: `refYaw` = Körperkurs beim Start von Watch, fest).

### 6.3 Follow [E] und Konflikt A4
[E]: Körper = Bewegungsrichtung (wie 6.1, Eingang = Drohnengeschwindigkeit), Kamera klemmt an der Grenze, Körperverhalten bleibt.
**[!]** Mit den heutigen Follow-Werten (Orbit angle in corners bis 120°, Standard 65°; Idle-Orbit ~90°; seitliche Offsets per LS) steht der Fahrer in Kurven oft bei 70–120° neben der Bewegungsrichtung. Mit FPV-Target-Lock ±90° und einem halben Bildwinkel von ~30–45° bleibt er bis etwa 120–135° noch am Rand im Bild, darüber nicht. In 1.3.2 zeigt der Körper immer zum Fahrer, daher ist das eine Regression. Empfehlung [R], Entscheidung **O3**:
- (a) Body Assist wie Watch auch in Follow, nur für den Überschuss (empfohlen),
- (b) Orbit-Winkel auf ≤ 80° begrenzen,
- (c) wie entschieden klemmen und PAN LIMIT zeigen.

### 6.4 Heading Lock [E]
Körper = `refYaw`, fest. Für seitliche, rückwärtige und parallele Aufnahmen. Am Pad ohne Yaw-Eingabe in Free Look / Target Lock (O5).

### 6.5 Acro
Nie automatische Körperdrehung [E]. Lage aus der Physik.

## 7. Fahrerwahl und Tracking [E]

| Eingabe | Manual | Follow | Watch |
|---|---|---|---|
| A (Taste L) | Follow starten | Release | Follow starten (Offsets aus aktueller Lage) |
| Y (Taste F) | Watch starten | Watch | Release |
| B (Taste Backspace) | laufende Aktion abbrechen (Land, Übergang), sonst nichts | Release | Release |
| D-Pad ←/→ (Komma/Punkt) | Auswahl zurück/vor | Ziel wechselt (Übergang `switchT`) | Ziel wechselt |

- Auswahl über stabile Fahrer-ID, Reihenfolge nach Rennposition, MRP3-/Spielauswahl bleibt Quelle.
- A/Y ohne Auswahl: Fahrer unter dem Fadenkreuz (Bildmitte der aktiven Kamera, ±8°), sonst Zustand bleibt, Meldung "No rider selected". **Kein Rückfall auf den Führenden** [E] (A6).
- D-Pad startet nie Tracking, auch nicht in Acro (Prinzip statt 1.3.2-Sonderfall).
- Ziel fehlt > 4 s (weg, Pit): zurück zu Manual mit Übergabe, Meldung.
- **[!] Startup Mode:** "Follow race leader" (Stand 1, Tab General) und F6-Autostart in Follow nutzen heute den eigenen Fahrer bzw. den Führenden. §10 verbietet den Rückfall nur bei A/Y ohne Auswahl. Empfehlung: Startup-Option bleibt, weil der Spieler sie selbst wählt. Bitte bestätigen (Teil von O15).

## 8. Belegung

### 8.1 Pad, global
| Pad | Aktion | Kontext |
|---|---|---|
| Start | Exit; bei offenem Menü: Menü zu (O7) | immer |
| Select tippen (< 0,5 s) | nächste Ansicht | Menü zu |
| Select halten (≥ 0,5 s) | Quick Menu auf/zu | immer |
| LB / RB | Zoom raus / rein | Acro Manual: nach 120 ms, sonst sofort |
| LB + RB | Emergency Hover | nur Acro Manual; sonst: kein Zoom, keine Aktion |
| D-Pad ←/→ | Fahrer zurück/vor | Menü zu |
| D-Pad ↑/↓ | Montagewinkel der aktiven Kamera bzw. Top-Down-Höhe | Menü zu |
| A / Y / B | Tabelle 7 | Menü zu |
| X | nächster zulässiger CC-Modus [R], nicht von dmkrtz bestätigt (O15) | Menü zu |
| R3 | Free Look: Recenter; Target Lock: Framing-Reset; Fixed: nichts | Menü zu |
| L3 | Boost (Stabilized Manual) | |

### 8.2 Pad, Achsen je Kontext
| Kontext | LS X | LS Y | RS X | RS Y | RT / LT |
|---|---|---|---|---|---|
| Stabilized Manual, Fixed | seitlich | vor/zurück | Yaw (refYaw = Körper) | Blickneigung | hoch / runter |
| Stabilized Manual, Free Look | seitlich | vor/zurück | Pan | Tilt | hoch / runter |
| Stabilized Manual, Target Lock | seitlich | vor/zurück | Framing X | Framing Y | hoch / runter |
| Acro-Familie, Game | Roll | Pitch | Yaw | – | Gas + / − |
| Acro-Familie, Mode 2 | Yaw | Gas (Profil) | Roll | Pitch | RT Gas (Profil RT) |
| Top Down + Acro Mode 2 | Yaw | Höhe halten / steigen / sinken | Roll | Pitch | RT/LT feiner |
| Follow, Target Lock | Versatz seitlich | Abstand | Framing X | Framing Y | Höhenversatz |
| Follow, Free Look | Versatz seitlich | Abstand | Pan | Tilt | Höhenversatz |
| Follow, Fixed | Versatz seitlich | Abstand | – | – | Höhenversatz |
| Watch | Haltepunkt seitlich | vor/zurück | wie CC | wie CC | Haltehöhe |
| Land | Abbruch > 35 % | Abbruch | Abbruch | Abbruch | Abbruch |
Achsen wechseln ihre Bedeutung nur, wenn sie < 10 % durchlaufen (Latch, A1 1.3.2-Lehre).

### 8.3 Tastatur [E] und Ergänzungen
| Taste | Aktion |
|---|---|
| F6 | Drohne an/aus [E] |
| Esc | Menü zurück/zu, sonst Exit [E] |
| Quick-Menu-Taste | **offen, O1** (F7 hat Konflikte, A8) |
| V | nächste Ansicht |
| PageUp / PageDown | Zoom rein / raus, sofort [E] |
| Z + X | Emergency Hover (Acro Manual) [E]; Z oder X allein: nichts |
| W S A D | vor / zurück / seitlich (Acro: Pitch/Roll) |
| E / Q, Shift | hoch / runter, Shift Boost bzw. Vollgas (Acro) |
| ← / → | Yaw (refYaw + Körper; Acro Yaw); Menü: Wert ändern |
| ↑ / ↓ | Blickneigung (Stabilized); Menü: Zeile |
| Enter | Menü bestätigen, sonst nichts [E] |
| J / K | Pan links/rechts (Free Look), Framing X (Target Lock), Rate |
| Home / End | Montagewinkel (wie D-Pad ↑/↓) |
| , / . | Fahrer zurück/vor |
| L / F / Backspace | A / Y / B |
| G | wie X (Camera Control) |
| R | Recenter / Framing-Reset (wie R3) |
| C | Centerline (Follow) |
| T | Land Here (O10: direkt oder mit Bestätigung) |
| Space / H | OSD an/aus (in Action ohne Wirkung) |
| M | Sound; Strg+D Debug |
| 0..4, Strg+1..4 | Viewpoints anfliegen / speichern |
Gestrichen gegenüber Stand 1: Tab (MXB-UI Online Player View [E]), Z/X einzeln, U/I (Tilt-Rate, ungeprüft), `[ ]` (Flugmodus nur noch per Quick Menu und F8, weniger Tasten zu prüfen [R]).

### 8.4 Konfliktprüfung der Tasten [V] soweit möglich
| Taste | Fremdbelegung | Quelle | Bewertung |
|---|---|---|---|
| F7 | MX Bikes: Telemetrie; Runtime Fixes: Menü (Standard) | tracktalk.cpp:71, runtime-fixes overlay.cpp:44 / README | **Konflikt, O1** |
| F8 | MXB-UI Plugin-Fenster (`plugins_key`) | MXB-UI-Doku | bleibt MXB-UI [E] |
| Tab | MXB-UI Online Player View | dmkrtz | nicht nutzen [E] |
| V | MX Bikes: Ansicht wechseln | tracktalk.cpp:71 | heute schon von der Drohne genutzt; Spielkamera ist während des Flugs ersetzt, Auswirkung im Spiel zu prüfen |
| M | TrackTalk: Mute | tracktalk | bestehende Doppelbelegung (Sound/Mute), seit 1.x so; melden, nicht ändern |
| P, I | laut TrackTalk im Spiel frei | tracktalk | nicht genutzt |
| Strg+V | MXB-UI Versionsanzeige | mxb-ui | keine Drohnentaste |
| Strg+Shift+I | MXB-UI Interface-Schalter | mxb-ui | keine Drohnentaste |
| F5, F9, F10, F11 | MX Bikes | Projektnotizen | nicht genutzt |
| alle übrigen | **ungeprüft** gegen die MX-Bikes-Standardbelegung (Strecke, Replay, Zuschauen) | – | A17: Prüfung über die Steuerungsdatei am dmkrtz-PC, vor Alpha 3 |
Grundsatz [!]: Die Drohne hält Tasten nicht vom Spiel zurück. Das bleibt so [R], weil ein Tastatur-Hook für alle Tasten mehr Risiko bringt (andere Plugins, Chat). Deshalb nur Tasten, die im Spiel frei sind.

## 9. Eingabe-Architektur [E] §11

### 9.1 Stufen
Rohzustand → Binding-Auflösung → Detektoren (Tap/Hold/Chord) → Kontextverfügbarkeit → Priorität/Verbrauch → Aktionen an Flug/Autopilot/Kamera/Menü → Hinweise. Eine Tabelle (Aktion × Kontext → verfügbar, Binding, Hinweistext) speist Ausführung **und** Hinweise.

### 9.2 Prioritäten (hoch nach niedrig)
1. **Emergency Hover** (LB+RB / Z+X, Acro Manual). Verbraucht beide Schultern bis beide los sind.
2. **Exit** (F6; Start). Esc und Start schließen zuerst ein offenes Menü.
3. **MXB-UI-Fenster offen** (soweit erkennbar, 10.3): Gesichtstasten, D-Pad, Select, Enter/Pfeile gehören MXB-UI. Sticks und Trigger fliegen weiter, Hover bleibt.
4. **Quick Menu offen**: D-Pad, A, B, Select, Pfeile, Enter, Esc gehören dem Menü. X, Y, R3 sind gesperrt. Sticks, Trigger und LB/RB-Zoom bleiben (O6).
5. Select tippen/halten.
6. Land-Abbruch (Stick > 35 %, B).
7. A/Y/B/X, D-Pad, R3.
8. Zoom.
9. Flugachsen und Kameraachsen.

### 9.3 Detektoren
- Tap/Hold Select: Schwelle 0,5 s über die QPC-Zeit (A14). Genau eine Aktion pro Druck.
- Zoom/Hover (Acro Manual) [E]: Einzeldruck startet Zoom nach `kChordDelay = 0,120 s` (eine zentrale Konstante). Kommt die zweite Schulter, Hover sofort (wartet nie), laufender Zoom stoppt, beide Reihenfolgen gehen. Danach löst Loslassen nichts aus, beide Schultern bleiben verbraucht, bis beide los sind. Kein FM-Wechsel. Außerhalb Acro Manual: Zoom sofort; beide gedrückt = kein Zoom.
- Latch: verbrauchte Kombinationen lösen beim Loslassen nichts aus; Achsen, deren Bedeutung gewechselt hat, warten auf < 10 %.
- Deadzones unverändert (Stabilized/Follow 17 % radial, Acro 5 %), einstellbar in F8.

### 9.4 MXB-UI-Eingabe und Drohne
- Pad: Die Drohne liest XInput selbst; das Spiel bekommt über `pad_route` neutrale Werte. MXB-UI navigiert mit demselben Pad. Deshalb Priorität 3.
- Tastatur: MXB-UI bekommt Tasten nur bei Mausfokus bzw. bei Tastenaufnahme (`kbd 1`, Typ `key`); davon erfährt die Drohne nichts. Grenze [!]: Wer in F8 eine Taste neu belegt, löst sie in der Drohne mit aus.
- Hinweise: aus dem zuletzt benutzten Gerät (Taste/Maus oder Pad > 30 %).

## 10. MXB-UI-Integration [V]

### 10.1 Bestand
Registrierung `fpvdrone` mit `Publish(json)`, Callback für `set/step/press/action/open/page/preview/close`, `designPage` aus `preview`. Interface-Schalter: Die Drohne blendet MXB-UI beim Fliegen aus (`SetUiHidden`, API ≥ 3) und stellt nur zurück, was sie selbst ausgeblendet hat. Ohne MXB-UI: alles läuft, Einstellungen über INI und Export/Import.

### 10.2 "Advanced Settings" im Quick Menu und `ShowWindow`
Geprüft in `loader.cpp` (ExtShowWindow) und `plugins.js` (wantWindow/tryWanted):
- `api->version >= 2` nötig, Seiten-ID ≤ 64 Zeichen `[A-Za-z0-9_-]`, leer = erste Seite. Rückgabe 1 heißt "Anfrage angenommen", nicht "geöffnet".
- Ist Settings > Plugins im Menü offen: Seite wird sofort gezeigt.
- **Sonst wartet die Anfrage aufs Hauptmenü**. Während der Fahrt und im Replay öffnet sie nichts, auch nicht bei offenem F8-Fenster (`tryWanted` bricht bei `floating` ab). Die Anfrage bleibt bestehen und springt später im Hauptmenü auf.
- Folge [!]: Die Zeile "Advanced Settings" darf `ShowWindow` beim Fahren **nicht** aufrufen. Stattdessen [R]: Menü schließen und Hinweis "Open plugin settings: Pause menu > Plugin settings" (ohne feste Taste). Ohne MXB-UI: Zeile zeigt "Advanced settings need MXB-UI".
- Bessere Lösung [R], **O9**: MXB-UI API 4 (Repo mxb-ui) mit `OpenWindow(h, page)` (öffnet das schwebende Fenster auch beim Fahren), Ereignis `{"type":"window","on":bool}` an alle Plugins und dem Namen der eingestellten Fenstertaste für Hinweise. Die Drohne nutzt das nur bei `version >= 4`.

### 10.3 Lebenszyklus (geprüft, `plugins.js` Zeilen 150, 151, 158, 227–229, 240)
- Öffnen (schwebend): `open(page)` → `preview on(page)`.
- Seitenwechsel: `page(p2)` → `preview on(p2)` (kein `preview off` dazwischen).
- Pluginwechsel: an die Drohne `preview off` → `close`; das Fenster bleibt aber offen.
- Schließen: `preview off` → `close`.
- Settings > Plugins im Menü: `open`/`page`/`close` ohne `preview`.
- Folge: `preview on` bedeutet "das Fenster zeigt gerade diese Seite der Drohne", nicht "Fenster offen" [E bestätigt]. Fenster offen mit fremdem Plugin ist für die Drohne mit API 3 nicht erkennbar (A10). Bis API 4: Eingabesperre nur zwischen eigenem `open` und `close`.

### 10.4 Sichtbarkeit, vier getrennte Ebenen [E]
`osdVisible = osdPref && viewAllowsOsd && !menuCovers && !tempHidden`
- `osdPref`: gespeicherter Wunsch (Space/H, Quick Menu). Nur der Spieler ändert ihn.
- `viewAllowsOsd`: Action = nein.
- `tempHidden`: Vorschau/Design-Seite und optional MXB-UI-Interface-Schalter durch andere (`ui`-Ereignis mit `by` ≠ Drohne). Ob das Drohnen-OSD dem Schalter folgt: **O8**.
- Kein Pfad schreibt `osdPref` aufgrund einer fremden Ausblendung.
- A11: Ob das F8-Fenster bei ausgeblendetem Interface erscheint, sagt die Doku widersprüchlich; Pflichttest im Spiel.

## 11. Quick Menu [E] §6

### 11.1 Einträge (nur sinnvolle sichtbar)
| Eintrag | Werte | sichtbar |
|---|---|---|
| Flight Mode | Stabilized, Angle, Horizon, Acro, Acro Trainer, Custom, Race (Preset) | immer; im Autopilot "applies after release" |
| Camera Control | Fixed, Free Look, Target Lock | wenn > 1 Wert zulässig |
| Body Heading | Movement Direction, Heading Lock | Stabilized Manual, CC ≠ Fixed |
| Camera Return | Hold, Spring, Smooth | CC ≠ Fixed |
| Viewpoints | Overview, 1–4, Save here 1–4 | immer |
| Centerline | an/aus | Follow |
| OSD | an/aus | nicht in Action |
| Drone Sound | an/aus | immer |
| Land Here | Bestätigung | Manual |
| Advanced Settings | Hinweis / API 4: öffnen | immer |
Keine 1.5-Funktionen als bedienbare Zeilen.

### 11.2 Bedienung
Pad: Select halten öffnen/schließen, D-Pad ↑/↓ Zeile, D-Pad ←/→ Wert, A bestätigen, B zurück/zu. Tastatur: Quick-Menu-Taste, Pfeile, Enter, Esc. Werte wirken sofort und werden gespeichert (wie F8). Land Here braucht A ein zweites Mal ("Press A to land").

### 11.3 Flugverhalten bei offenem Menü [R], O6
| Zustand | Verhalten |
|---|---|
| Stabilized Manual | Sticks/Trigger fliegen weiter; WASD fliegen weiter; ←/→/↑/↓ gehören dem Menü (kein Yaw, keine Neigung). RS ↔ Kamera weiter. |
| Follow | Autopilot fliegt weiter; LS/Trigger-Versatz weiter; RS Framing weiter. |
| Watch | wie Follow. |
| Acro-Familie | Physik und Sticks unverändert (eine echte Drohne kann man nicht anhalten); LB+RB Hover bleibt Priorität 1; Hinweis "LB+RB hover" im Menü. |
| Land | Landung läuft weiter; Stick > 35 % bricht wie immer ab. |
Kein Moduswechsel durch das Öffnen. Alternative für Stabilized: beim Öffnen Position halten. Entscheidung O6.

## 12. Bildratenunabhängigkeit
- Glättung `1−e^(−k·dt)`, Raten · dt, Begrenzungen in °/s.
- Federn (Flug, Kamera-Gimbal, Look-Spring aus `chase.h`) in Teilschritten ≤ 10 ms (A13).
- Zeiten (Select-Hold, Chord, Delays, Hysterese-Dauern) über die QPC-`dt`-Summe, nicht `GetTickCount64` (A14).
- Testpunkte: 30, 60, 144 FPS und ein künstlicher Ruckler (dt = 0,1 s).

## 13. Modell, Studio, Relay
- Modell: `drawn` = Körper (`body.yaw`, sichtbare Lage), FPV-Teil (`pk 1`) = Montage + Gimbal, Action-Teil (`pk 2`) = Montage + Action-Gimbal. Gilt für eingebaute und Studio-Modelle (Referenzszenario §7).
- Studio: Format `mxbfpv1` unverändert, keine Gimbal-Markierung im Export (Laufzeitoption).
- Relay: Pose bleibt 28 Byte. Peers sehen Körperkurs statt Blickrichtung (Änderung zu 1.3.2, wo beides gleich war). Optional (O14): Pan/Tilt in Bytes 25–26.

## 14. Migration
| Alt (fpvdrone_settings8.ini) | Neu | Regel |
|---|---|---|
| `fmode`, `c_*`, Custom | gleich | Ints unverändert |
| `cinema` 1/0 | `cc_manual` Free Look / Fixed | nur Stabilized |
| – | `cc_auto` | Target Lock (= heutiger Follow-Blick) |
| – | `body_heading` | Movement Direction |
| `pan` (versteckt) | entfällt | beim Laden ignoriert |
| `uptilt`, `atilt`, `tdh`, `layout`, `thr_in`, `inv_pitch`, `osd` | gleich | |
| – | `return_manual`, `return_auto`, Speeds, Delay, Limits, `horizon_lock`, `action_gimbal`=0, `key_menu`, Deadzones | Standards 5.3 |
| `info_seen` 131 | 140 | Hinweis "Controls changed (1.4)" einmal |
- Feld `cfg_ver=2`. Vor dem ersten Schreiben `fpvdrone_settings8.ini.bak_1_3_2`. Geprüft in `tune.h`: 1.3.2 liest nur bekannte Schlüssel und schreibt beim Speichern die ganze Datei neu, nur mit seinen eigenen Schlüsseln. Folgen: (1) Ein Downgrade auf 1.3.2 läuft, verliert aber die 1.4-Werte; 1.4 erkennt das am fehlenden `cfg_ver` und migriert erneut. (2) 1.4 muss beim Speichern unbekannte Schlüssel **mitschreiben** (neu, heute nicht so), damit spätere Versionen nichts verlieren.
- Export-Codes `FPVD1;<seite>;…`: alte Seiten-IDs bleiben als Aliase lesbar.
- Funktionen alt → neu: LB/RB-Tipp Flugmodus → Quick Menu/F8; R3+RB/LB → LB/RB, PageUp/Down; R3+Y / G Cinema → CC (X/G); R3+RS X → RS X im Free Look; R3-Tipp Viewpoint → Tasten 0–4, Menü; Select halten Land Here → Menü, T; X Centerline → Menü, C; B Offset-Reset → Menü "Reset follow offset" [R] (R3 setzt nur noch den Framing-Versatz zurück [E]).

## 15. Zustandsübergänge
### 15.1 Autopilot
| Von | Ereignis | Bedingung | Nach | Nebenwirkung |
|---|---|---|---|---|
| Manual | A | Auswahl oder Fadenkreuz | Follow | Acro ruht, CC = `cc_auto`, Übergang |
| Manual | A/Y | nichts gefunden | Manual | "No rider selected" |
| Manual | Y | wie A | Watch | Haltepunkt = Position, `refYaw` = Körper |
| Follow | A, B | | Manual | Übergabe 15.4 |
| Follow | Y | | Watch | Haltepunkt = Position |
| Watch | A | | Follow | Offsets aus Lage |
| Watch | Y, B | | Manual | Übergabe |
| Follow/Watch | D-Pad | | gleich | Zielwechsel mit `switchT` |
| Follow/Watch | Ziel weg > 4 s | | Manual | Meldung, Übergabe |
| Manual | Land Here bestätigt | | Land | |
| Land | Stick > 35 %, B | | Manual | |
| Land | gelandet | | Manual (Acro: Motoren aus) | wie heute |
| beliebig | Sessionwechsel / Replay zu | | aus | wie heute |
### 15.2 Camera Control
| Von | Ereignis | Kontext | Nach |
|---|---|---|---|
| Fixed | X | Stabilized Manual | Free Look |
| Free Look | X | Stabilized Manual | Target Lock (ohne Ziel: zeigt "No rider selected", bleibt bedienbar) |
| Target Lock | X | Stabilized Manual | Fixed (Pan per Return zurück) |
| beliebig | X | Acro Manual | Fixed, Meldung "Camera is fixed in acro" (O4) |
| Target Lock → Free Look → Fixed → Target Lock | X | Follow/Watch | |
| beliebig | FM → Acro-Familie | Manual | Fixed, Pan läuft zurück |
### 15.3 Ansicht und Menü
| Zustand | Ereignis | Folge |
|---|---|---|
| Menü zu | Select < 0,5 s / V | nächste Ansicht, Zoom der Ansicht, Gimbal-Zustände bleiben |
| Menü zu | Select ≥ 0,5 s / Menütaste | Menü offen |
| Menü offen | Select ≥ 0,5 s, B auf oberster Ebene, Esc, Menütaste, Start (O7) | Menü zu |
| Menü offen | A auf "Advanced Settings" | Menü zu, Hinweis bzw. API 4 |
### 15.4 Übergabe Autopilot → Manual
Position und Geschwindigkeit bleiben, `refYaw` = Körper, CC = `cc_manual`. Stabilized: Ausrollen per Feder-Dämpfer. Acro-Familie: eben legen, Höhe halten, Gas auf Schweben, Assistenz endet bei Stick > 25 % (wie Stand 1, offen als O13b).

## 16. Offene Produktentscheidungen
Erledigt durch dmkrtz [E]: alte Nr. 3 (Body Heading), 4 (Target Lock jenseits der Grenze), 5 (Watch dreht den Körper), 7 (120 ms nur Acro Manual), 9 (R3 = Recenter / Framing-Reset, kein Offset-Reset), 12 (Orbit 1.5), 13 (Action Gimbal Off, ±90°), 14 (kein Rückfall auf den Führenden), 20 (keine Gimbal-Markierung im Export).

Weiter offen bzw. neu:
- **O1** Quick-Menu-Taste: F7 kollidiert mit MX-Bikes-Telemetrie und dem Runtime-Fixes-Menü. Wie soll es weitergehen? (Ich wähle nicht selbst.)
- **O2** Bewegungsbezug am Pad in Free Look / Target Lock mit Movement Direction: Einrasten auf die Kamerarichtung beim Ansetzen des Sticks (Empfehlung) oder auf den Körper?
- **O3** Follow jenseits der Grenze: Body Assist wie Watch (Empfehlung), Orbit ≤ 80° oder Klemmen wie entschieden?
- **O4** Acro Manual: nur Fixed (1.3.1-Regel, Empfehlung) oder Target Lock erlaubt (§2-Text)?
- **O5** Heading Lock am Pad ohne Yaw-Eingabe: über X kurz auf Fixed drehen (Empfehlung) oder eigene Eingabe?
- **O6** Flug bei offenem Quick Menu (Tabelle 11.3) bestätigen, oder Stabilized hält die Position?
- **O7** Start bei offenem Menü: erst Menü zu (Empfehlung) oder sofort Exit?
- **O8** Drohnen-OSD folgt dem MXB-UI-Interface-Schalter anderer (Strg+Shift+I)? Empfehlung: nein, eigene Taste Space/H.
- **O9** MXB-UI API 4 (`OpenWindow`, Ereignis `window`, Tastenname) im mxb-ui-Repo bauen?
- **O10** Land Here per T direkt oder mit Bestätigung?
- **O11** Top-Down-Assist (Angle + Höhe halten in Top Down) als eigene Einstellung, Bestand = heutiges Verhalten?
- **O12** Return-Standards (5.3) bestätigen.
- **O13** Race-Preset-Werte; b) Acro-Übergabe nach Release (Stick > 25 % beendet Assistenz).
- **O14** Relay: Kamera-Pan/Tilt in den freien Pose-Bytes senden?
- **O15** Kleinere: X = Camera Control (Centerline ins Menü), D-Pad ↑/↓ in Stabilized = Montagewinkel, Startup "Follow race leader" bleibt.
- **O16** Hinweise max. 8 Einträge; Deadzone-Tests 7/5/3 % in 1.4 oder später.

## 17. Meilensteine (einzeln spielbar)
Vor jedem Actions-Lauf `syntax-check.sh`. Jeder Schritt ist ein Preview, alles außerhalb seines Themas bleibt wie 1.3.2.
| Version | Inhalt | automatisch | im Spiel (dmkrtz) |
|---|---|---|---|
| alpha.1 | Eingabe-Schicht (Bindings, Detektoren, Verbrauch, QPC-Zeiten), alte Belegung 1:1 dahinter | Syntax, Tabellen-Skript Eingabe × Kontext | alle 1.3.2-Aktionen, Select-Grenzen, Pad + Tastatur |
| alpha.2 | Zustandsmodell, Migration + Backup, `cfg_ver` | alte INIs laden (Cinema an/aus, Custom, alle fmode) | alte Profile starten wie vorher |
| alpha.3 | `refYaw`, Körperkurs (Movement Direction / Heading Lock), Kamera-Rig, `heading` aufgelöst, Gimbal-Feder in Teilschritten | Unit-Tests: Referenzszenario −32°/−17,6°, Kreis-Test (LS rechts 10 s = gerade Bahn), Rückwärts, Hysterese, 30/60/144 FPS | Flug Stabilized in allen CC/BH, Modell stimmt |
| alpha.4 | Fixed / Free Look / Target Lock, Grenzen, PAN LIMIT, Watch/Follow-Body-Verhalten, Return Behavior, Action Gimbal | Grenz- und ±180°-Tests | Whip, Sprung, Sturz, Respawn, Kurven-Orbit |
| alpha.5 | Neue Belegung, Fahrerwahl, A/Y/B/X, Zoom/Hover mit 120 ms, Hinweis "Controls changed" | Doppelbelegungs-Skript | Hover-Reihenfolgen, Tasten im Spiel frei |
| alpha.6 | Quick Menu, MXB-UI-Eingabesperre, Advanced Settings (Hinweis bzw. API 4), OSD-Ebenen | JSON-Schema F8 | Menü in jedem Flugzustand, F8 offen + Pad |
| alpha.7 | Hinweise je Gerät, F8-Ordnung, Deadzones, Doku | Hinweis-Generator gegen Tabelle | Gerätewechsel |
| 1.4.0 | Stabilisierung, Stable-Ablauf (Doku, Facts-Check, VirusTotal, Go) | Gesamtregression | Checkliste 18 |
Getrennt, falls O9 ja: MXB-UI API 4 im mxb-ui-Repo, eigenes Preview vor alpha.6.

### 17.1 Nachträge aus dem statischen Review (dmkrtz, 18.12., keine Blocker für alpha.3)
| # | Thema | Plan |
|---|---|---|
| R-A | Fokusverlust und Pad-Trennung wirken heute wie Loslassen gehaltener Tasten. 1.4: aktive Detektoren ausdrücklich abbrechen statt synthetische Release-Aktionen; betroffene Tasten müssen erst neutral werden, bevor neue Aktionen gelten (kein ungewollter Viewpoint-, Flugmodus-, Ansichtswechsel, keine Landung, nichts beim Fokus-Rückkehr). Gleiches bei Pad-Trennung und Wechsel der Eingabe-Hoheit (MXB-UI). | alpha.5 (Eingabe/Belegung), Eingabe-Hoheit MXB-UI in alpha.6 |
| R-B | `tune.h::load()`: unterscheiden zwischen Datei fehlt / nicht zu öffnen / nur teilweise gelesen / zu groß. Nach fehlgeschlagenem oder unvollständigem Lesen nie mit Standards überschreiben, Schreiben sperren bis sichere Wiederherstellung. Regressionstests. | eigener Sonnet-Wartungsauftrag vor dem ersten öffentlichen 1.4-Preview |
| R-C | `cfg_ver` größer als unterstützt (`cfg.h::migrate()`, `tune.h::save()`): kein Downgrade, kein zerstörendes Neuschreiben; bevorzugt nur lesen mit klarer Meldung, solange Erhalt nicht garantiert ist. Regressionstest mit künftigem `cfg_ver`. | zusammen mit R-B |
| R-D | Rearm-Schwellen (0,25 / 0,15) gegen die effektive physische Stick-Auslenkung nach der Deadzone (17 % roh, Kurve in `input::axis`) prüfen. | später, kein Blocker (dmkrtz 18.12.) |
| R-E | Optional lokale Interpolation der empfangenen Kamera-Pan/Tilt-Werte fremder Drohnen (O14), ohne zusätzlichen Netzverkehr. | später, kein Blocker (dmkrtz 18.12.) |

## 18. Prüfliste
### 18.1 Regression (muss wie 1.3.2 laufen)
- F6 an/aus, Start in Follow (eigener Fahrer), 2-s-Rückfall Free.
- Alle Flugmodi und Layouts, Mode-2-Gasprofile (RT, LS 0–100 %, LS-Mitte = Hover), Acro-Deadzone 5 %.
- Follow: Offsets, Sprünge, Sturzkamera, Fahrerwechsel-Übergang, MRP3-/Spielauswahl, Idle-Orbit, Centerline.
- Top Down: Rider Up, Höhe, Landen. Land Here (Stabilized und Acro).
- Viewpoints 0–4 / Strg+1–4. Zoom je Ansicht. Action ohne OSD, OSD-Wunsch bleibt.
- Studio-Modelle (eingebaut und importiert), Kamera-Teile, Relay (fremde Drohnen sichtbar, Upload).
- MXB-UI: F8-Seiten, Design-Vorschau, Export/Import, Interface wird beim Fliegen aus- und danach wieder eingeblendet. Ohne MXB-UI startet alles.
- Replay-Free-Roam, Sessionwechsel schaltet aus.
### 18.2 Abnahme 1.4
- Referenzszenario [E]: Fahrer geradeaus, Drohne 8 m hinten / 5 m rechts / 3 m hoch, Körper vorn, parallele Bahn, FPV ≈ −32° Pan / −17° Tilt, Action am Körper, Pan ändert weder Bahn noch Körper; Modell zeigt beide Kamerawinkel.
- LS voll rechts 10 s in Movement Direction: gerade Bahn, kein Kreis; Körper dreht einmal und bleibt.
- Rückwärts kurz: kein 180°-Schwenk. Schweben: keine Drehung. Um 1 m/s: kein Pendeln.
- Free Look: Bild dreht nicht mit, wenn der Körper nachdreht. R3 = Recenter.
- Target Lock: Grenze ±90°, PAN LIMIT erscheint/verschwindet, kein Flip bei ±180°, Watch dreht den Körper weich, Follow nach O3.
- Zoom/Hover Acro Manual: LB→RB, RB→LB, schnell/langsam, Loslassen startet keinen Zoom; außerhalb Acro Zoom sofort.
- Quick Menu in Stabilized, Follow, Watch, Acro, Land: keine Eingabe sickert durch; Esc schließt erst das Menü.
- F8-Fenster offen: B/D-Pad wirken nicht in der Drohne (soweit erkennbar), Pluginwechsel im Fenster.
- Advanced Settings beim Fahren: kein späteres Aufspringen im Hauptmenü.
- Tastatur-Hinweise ↔ Pad-Hinweise beim Gerätewechsel.
- 30/60/144 FPS gleiches Verhalten. Migration aus 1.3.2 und Rückweg über `.bak_1_3_2`.

## 19. Risiken
- Auflösen von `heading` (viele Lesestellen) ist der größte Umbau; alpha.3 macht das allein.
- Movement Direction ist neu und subjektiv; Werte (2,5/s, 120°/s, 120°/1,5 s) brauchen dmkrtz's Spieltest.
- Pad-Konflikt mit MXB-UI ist ohne API 4 nur teilweise lösbar.
- Tastenkonflikte mit dem Spiel sind erst nach Prüfung der Standardbelegung sicher.
- Kein Spieltest in der Cloud; alle Spielpunkte macht dmkrtz, HomeServer prüft nur Laden.
