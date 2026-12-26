# Bewegungsbezug, Körperkurs und Kamera-Rig (ab 1.4.0-alpha.3)

> Hinweis: Die Bezeichnungen alpha.N sind Entwicklungsstufen; alles hier Beschriebene ist in Stable 1.4.1 enthalten (Stand 26.12.2026). Wo ein Absatz vom Code abweicht, gilt der Code.

Konzept: `docs/CONCEPT-1.4.md` Abschnitte 2, 4, 5.1, 6.1, 6.4, 12, 13. Code: `rig.h` (reine Mathematik, ohne Windows), angewendet in `drone.h`. Test: `sh tools/rig_test.sh [Ordner für CSV]`.

## Was sich ändert
1.3.2 hatte eine Größe `heading`: Körper, Kamera und Bezug der Stickbewegung zugleich. alpha.3 trennt sie:

| Größe | Bedeutung | Wer sie ändert |
|---|---|---|
| `drone::ref` (refYaw) | Richtung, in die der linke Stick die Drohne bewegt | nur ausdrückliche Eingaben: Drehen (RS X / Pfeiltasten), Einrasten beim Ansetzen des Sticks, Viewpoint-Flug |
| `drone::body` | wohin der Quad zeigt: Modell, Schatten, Ton, Relay, 3rd Person, Action, Top Down, OSD-Kompass | Fixed / Heading Lock: = refYaw. Movement Direction: folgt der Bewegung. Acro: Rahmen-Nase. Autopilot: Blick des Followers (wie 1.3.2) |
| `drone::gim` | FPV-Kamera: `pan` relativ zum Körper, `panWorld` gehaltene Welt-Richtung | Free Look (Cinema): Pan-Eingabe; Fixed / Acro: läuft auf 0; Watch/Follow: Feder wie 1.3.2 |
| `drone::pitch` | Blickneigung der Kamera (Stabilized), wie bisher | RS Y |

Die Stickbewegung bezieht sich immer auf `ref`, nie auf den Körper. Der Körper folgt der Bewegung, die Bewegung nie dem Körper: keine Rückkopplung, kein Kreis (Konzept 4.1).

## Regeln
- **Movement Direction** wirkt nur in Stabilized, manuell, mit Cinema (Free Look) und `body_heading=0`. Fixed (Cinema aus) und Heading Lock (`body_heading=1`): Körper = refYaw, also genau wie 1.3.2. Neue Auswahl "Body heading" auf der F8-Seite Free unter dem Cinema-Schalter.
- **Einrasten (O2):** Verlässt der linke Stick die Neutralzone (Betrag > 0,25, zurück unter 0,15) nach mindestens 0,2 s neutral, wird refYaw auf die Welt-Blickrichtung der Kamera auf dem Bildschirm gesetzt (FPV: Körper + Pan; 3rd/Action/Top Down: deren Kamera). Solange der Stick ausgelenkt bleibt, bleibt refYaw fest. Kurzes Loslassen (< 0,2 s) rastet nicht neu ein.
- **Körperdrehung (6.1):** Eingang ist die Soll-Geschwindigkeit, solange der Stick eingerastet ist, sonst die Ist-Geschwindigkeit. Aktiv ab 1,2 m/s, aus unter 0,8 m/s. Fehler > 120° gilt als rückwärts: keine Drehung, erst nach 1,5 s über 3 m/s mit Höchstrate. Drehung `e·(1−e^(−2,5·dt))`, höchstens 120°/s.
- **Ausdrückliches Drehen** (RS X ohne R3, Pfeiltasten) dreht refYaw, Körper und die gehaltene Kamerarichtung gemeinsam; die Automatik ruht bis 1,0 s danach. Viewpoint-Flüge ebenso (Automatik ruht).
- **Free Look hält die Welt-Richtung:** dreht der Körper von selbst, bleibt das Bild stehen, bis der Pan an ±45° stößt; dann wird die Richtung mitgezogen. Magnetische Mitte (< 2° rastet auf 0) nur in Heading Lock, weil der Körper dort nicht von selbst dreht.
- **Wechsel:** Movement Direction aus (Cinema aus, Heading Lock, Rider-Lock): refYaw = Körper, die Kamera springt nicht (Pan läuft wie 1.3.2 auf 0). Autopilot → Manual: refYaw = Körper (15.4). Acro: refYaw = Körper (Nase), Kamera starr (O4).
- **Kamera-Rig:** FPV-Bild = Körper + Pan, Blickneigung; 3rd Person, Action und Top Down sitzen am Körper (Action fest montiert, 5.4). Gimbal-Zustand bleibt beim Ansichtswechsel erhalten. Das Modell zeigt am FPV-Teil Pan und Neigung relativ zum Körper: Stabilized die tatsächliche Blickneigung (vom geneigten Körper aus gesehen), Acro den Montagewinkel `uptilt`.
- **Follower-Kamerafeder** (`chase.h`) rechnet in Teilschritten ≤ 10 ms (A13). Die Zielrichtung kommt aus der geschlossenen Target-Lock-Formel `rig::solve` (gleiches Ergebnis wie vorher).

## Relay (O14)
Bytes 25–26 der 28-Byte-Pose waren `followed` (i16, immer −1). Geprüft: Kein Client liest sie (1.3.2 kopiert nur Bytes 1–24), `relay.js` reicht sie unverändert weiter. alpha.3 sendet dort Pan und Neigung des FPV-Teils relativ zum Körper (i8, ganze Grad) und setzt Flag-Bit 1. Empfänger ohne Bit 1 (ältere Sender) zeichnen wie bisher. Peers sehen jetzt den Körperkurs, nicht die Blickrichtung. Relay-Server unverändert (nur Kommentar), kein Deploy nötig.

## Bewusst noch wie 1.3.2 (spätere Meilensteine)
- Belegung (RS X dreht im Free Look weiterhin, Pan mit R3 + RS X bzw. J/K), R3-Recenter, Quick Menu: alpha.5 / alpha.6.
- Flugphysik (Acro, Momentum-Feder) unverändert. Acro bleibt Fixed (O4).

## Zusatzprüfungen (18.12., `tools/rig_test.sh`, Ergebnisse in `rig_test_output.txt` und den CSV-Dateien)
- **Rearm-Verzögerung 50/100/150/200 ms:** Neu eingerastet wird genau ab der eingestellten Neutralzeit (auf ein Bild genau). Eine schnelle Umkehr rechts nach links (Stick linear über S ms) rastet bei 200 ms erst ab S ≈ 1,2 s neu ein, bei 50 ms schon ab 400 ms. Echte Drift unter der Deadzone rastet nie ein. Ein abgenutzter Stick unter 0,15 plus echte Berührungen rastet bei jeder Verzögerung gleich oft ein, das bestimmt die Schwelle 0,25, nicht die Zeit. Umgesetzt bleibt 200 ms. Korrigiert: Das Bild, in dem der Stick neutral wird, zählt jetzt mit (vorher 200 ms + 1 Bild).
- **Kamerafeder (Follower-Blick):** Teilschritte treffen die analytischen Werte (t90 = 1,94·tau, Einschwingen 2 % = 2,92·tau) bei 30, 60 und 144 FPS bis auf ein Bild, ohne Überschwingen. Die 1.3.2-Einzelschritt-Feder schwang bei der Standard-Look-Zeit 0,06 s und 30 FPS dauerhaft (97 % Überschwingen, kein Einschwingen in 3 s), bei 0,04 s schon ab 60 FPS. Abstimmung unverändert.
- **Relay:** 1.3.2 → alpha.3, alpha.3 → 1.3.2, alpha.3 → alpha.3 über die Weiterleitung von `relay.js` geprüft: Pose bitgleich, Kamera nur mit Flag-Bit 1, Vorzeichen in beide Richtungen, Rundung höchstens 0,5°, NaN/inf → 0, über ±127 geklemmt, kaputte Pakete verworfen. 28 Byte, alle 50 ms, unverändert. Modelle ohne bewegliche Kamerateile (Studio-Teile ohne `tilt`/`pan`) lesen die Werte nicht. Kodierung jetzt in `rig::encodePose` / `rig::decodePose`, die `online.h` selbst benutzt.

# Kamerasteuerung, Body Assist, Return, Horizon (ab 1.4.0-alpha.4)
Reine Mathematik in `rig.h` (Abschnitt "alpha.4"), nativ geprüft mit `sh tools/cam_test.sh [Ordner für CSV]` (62 Checks, Daten in `/mnt/project-files/fpvdrone/alpha4/`). `drone.h` ruft dieselben Funktionen auf (`camStep` pro Bild nach dem Körper).

## Camera Control
- `cc_manual` (freier Flug) und `cc_auto` (Watch/Follow): 0 Fixed, 1 Free Look, 2 Target Lock. G / R3 + Y schaltet weiter: freier Flug Fixed → Free Look → Target Lock → Fixed; Watch/Follow Target Lock → Free Look → Fixed → Target Lock. `cinema` wird nur noch gespiegelt (an bei Free Look/Target Lock), damit ein Downgrade auf 1.3.2 weiter geht.
- **Fixed:** Kamera starr am Körper, Pan läuft mit `exp(-8 dt)` auf 0. Watch/Follow: Körper = Blick des Followers wie 1.3.2 (`assistSpring(exact)`), Neigung vom Follower.
- **Free Look:** Pan bis `pan_limit` (45°), Stick = Rate (Hold) bzw. Winkel (Spring) bzw. Rate mit Rückkehr nach Verzögerung (Smooth Return). Gleiche Mathematik wie alpha.3 (`freeLook`, bis auf Float-Rundung 1,2e-6 rad geprüft).
- **Target Lock:** manuell: Fadenkreuz-Fahrer beim Einschalten, D-Pad wählt den nächsten/vorigen (nach Rennposition), >4 s verloren = kein Ziel (Hinweis "NO RIDER SELECTED", das Fadenkreuz wählt neu). Der Tracker (`rig::Tracker`) ist die Feder des Followers (tau = `locksmooth`). Der rechte Stick verschiebt nur den Bildausschnitt (Framing, innerhalb des Bildes), nie das Tracking. Pan-Grenze `lock_limit` (90°, einstellbar 15–120°), Anzeige PAN LIMIT, wenn mehr als die Grenze + 2° länger als 0,25 s nötig ist.
- **Neigung:** Manuell und Free Look 1,25 rad/s wie 1.3.2; Watch/Follow `tilt_speed`; Target Lock folgt dem Ziel plus Framing.

## Body Assist (O3)
Nur Watch und Follow. Körper = bevorzugter Kurs + Assist `a`. Bevorzugter Kurs: Follow = Bewegungsrichtung (steht die Drohne, wandert er zum Blick), Watch = Kurs beim Start. `a` folgt dem Überschuss über der Grenze (Grenze 90°: nötig 60 → Assist 0; 90 → 0; 120 → 30; 150 → 60; gemessen exakt). Kritisch gedämpfte Feder (w = 8 1/s) mit Vorsteuerung durch die Zielgeschwindigkeit, höchstens 120°/s. Der nötige Winkel wird fortlaufend gezählt (kein Sprung bei ±180°); die Wahl der ganzen Umdrehung ändert sich nur, wenn eine andere um 60° näher liegt (Hysterese), also keine Richtungswechsel bei einem Ziel genau hinten. Zurück zum bevorzugten Kurs von selbst, wenn der Überschuss weg ist. Manuell (Stabilized) bleibt die Kamera nur geklemmt, kein Assist.

## Return Behavior (O12)
Je Zustand ein Wert (`ret_*`): Hold / Spring / Smooth Return. Standard: Stabilized Free Look Hold, Manual Target Lock Hold Framing, Follow Free Look Smooth Return, Follow Target Lock Smooth Return, Watch Free Look Hold, Watch Target Lock Hold Framing. In Target Lock betrifft die Rückkehr nur den Framing-Versatz, das Tracking wird nie unterbrochen. Smooth Return: `return_delay` (1 s), `return_speed` (60°/s); startet auf das Bild genau zur Verzögerung, in 30/60/144 FPS gleich (Prüfung: nach 2,5 s 15,00° in allen drei).

## Horizon Stabilization
`hz_stab` / `hz_follow` / `hz_watch` / `hz_action` / `hz_acro` in Prozent. 0 % = Roll wie bisher (Stabilized: kleine Seitenneigung `bank`; Acro: Lage des Rahmens, Matrix bitgleich), 100 % = waagerecht. Neue Profile: 50 / 50 / 100 / 0 / 0; eine vorhandene Datei ohne diese Schlüssel bekommt 0 (sieht aus wie bisher). `horizon_lock` bleibt gespeichert, wird aber nie gelesen. Beeinflusst weder Physik noch Körper noch Bewegungsrichtung. Nahe senkrecht (Blick zwischen 64° und 82°) blendet die Korrektur aus, die Kamera kippt nie um.

## Action Camera Gimbal
`action_gimbal` an: eigener Zustand (Pan/Neigung, Framing, Return), Grenze ±90°, in Target Lock verfolgt sie dasselbe Ziel mit eigenem Framing; die aktive Ansicht bekommt den Stick. Aus: wie 1.3.2 (Körperkurs, Neigung = Blickneigung).

## Absichtliche Änderungen gegenüber alpha.3 / 1.3.2
- Follow/Watch mit Target Lock (Standard `cc_auto`=2): der Körper zeigt nicht mehr auf den Fahrer, sondern in Bewegungsrichtung bzw. Startkurs plus Assist; das FPV-Bild ist innerhalb der Grenze gleich. Die **Action-Ansicht ohne Gimbal zeigt dort die Körperrichtung** (1.3.2: Blickrichtung). Die 3. Ansicht hängt in Target Lock hinter der Kamerarichtung.
- Rückkehr-Standard Follow: Smooth Return (1.3.2: Feder zurück). Die alten Schlüssel `return_manual`, `return_auto`, `horizon_lock` werden gespeichert, aber nicht mehr ausgewertet.
- `cc_manual` ist der lebende Schalter (alpha.3: `cinema`). Kompass in der OSD zeigt die Kamerarichtung.
- Das D-Pad wählt in manuellem Target Lock den Fahrer (statt Follow zu starten).
- OSD (Spieltest 18.12.): Oben links unter dem Kopf steht immer `CAMERA FIXED / FREE LOOK / TARGET LOCK`; PAN LIMIT und "NO RIDER SELECTED" stehen unter dem Kompass (vorher unter dem Bedienfeld verdeckt).
- Follow, stehender Fahrer: Der Orbit mit dem linken Stick war seit 1.3.x seitenverkehrt (Stick rechts flog nach links ums Bild). Vorzeichen in `chase.h` (`orbitAng`) korrigiert; die Auto-Umkreisung bleibt wie sie war.
- Streckenwechsel (Spieltest 18.12.): Der von der Tiefenkarte gelernte Boden (`zbuf::surf` / `top`, niedrigster Wert je Zelle) wurde nie geleert; nach einem Wechsel auf eine andere Strecke oder einen anderen Server blieben alte tiefe Zellen und man flog unter das neue Terrain. Jetzt wird er geleert, wenn sich der Strecken-Feed ändert (`chase::sample`) oder Strecke/Server der Event-Info wechseln (`drone::frame`); Log-Zeilen `new track: learned ground cleared` / `event changed`.
- Ansichtenfolge per Select: FPV → Action → 3rd person → Top Down (vorher FPV → 3rd → Action → Top Down).
- Top Down in Follow / Watch: die Kamera sitzt jetzt immer senkrecht über der Drohne (1.3.1: zentriert über dem Fahrer). Die Ausrichtung bleibt "Rider Up" (Bewegungsrichtung des Fahrers).

## Alpha 5B: manuelles Target Lock

**Subject Relative** (Modern, Standard; Einstellung `tl_move` 0, Classic und `tl_move` 1 = Bezug von alpha 4): der linke Stick ist relativ zum verfolgten Fahrer. Vor = auf ihn zu, zurück = weg, links/rechts = um ihn herum zur Bildschirmseite (die Kamera schaut auf ihn, die Tangente ist „Bildschirm rechts"). `rig::subjectIntent`: Basis aus der horizontalen Richtung Drohne→Fahrer, Diagonalen normiert, Höhe nur RT/LT. Beim Umkreisen (Vorwärtsstick < 0,1) wird die eigene Radialgeschwindigkeit herausgerechnet und, solange der Fahrer (fast) steht, der Abstand vom Beginn des Umkreisens per PI-Regler gehalten (ein bewegter Fahrer wird NICHT gehalten: das wäre Follow). Unter 1 m horizontalem Abstand bleibt die Basis auf der letzten gültigen Richtung eingefroren; ungültige Werte (NaN/inf) = Stick tut nichts, keine NaN. Die Drohne dreht, folgt und steigt nie von selbst; Movement Direction ist in diesem Zustand aus (Körper bleibt, die Kamera schwenkt bis zum Pan-Limit, danach „PAN LIMIT"; Körper drehen: Pfeiltasten, oder mit X auf Fixed wechseln).

**Tracking** (`tl_track_manual` 1 = Horizontal Only [Modern-Standard, Classic immer Full], `tl_track_auto` 0 = Full [Follow/Watch-Standard]): *Full Tracking* = Kamera folgt horizontal und vertikal, RS verschiebt das Framing in beiden Achsen, R3 setzt es zurück, Return Behavior wirkt nur auf das Framing. *Horizontal Only* = Kamera folgt nur horizontal; RS Y neigt von Hand (Rate 1,25 rad/s) und nichts überschreibt die Neigung; R3 stellt die Neigung weich auf waagerecht (0,8 s, ein bewegter Stick gewinnt). Alle Grenzen (Free-Look-Limit, Target-Lock-Limit, Body Assist in Follow/Watch, Fixed in Acro, unabhängige Action-Kamera, Horizon Stabilization) bleiben.

**Kompass:** Kamerarichtung (oranger Marker), Körperrichtung (B, blau) und Bewegungsrichtung (M, grün, ab 1 m/s) auf demselben Band, darunter eine Zeile `CAM / BODY / MOVE`. Außerhalb des Bandes sitzt der Marker abgeblendet am Rand. **F8 > Camera control:** Action-Kamera-Gimbal und Target-Lock-Optionen stehen oben; Select + RB / Taste N schaltet den Gimbal.

Test: `sh tools/tl_test.sh [Ordner]` (468 Prüfungen: Vor/Zurück-Richtungsfehler, Orbit-Radius bei 30/60/144 fps und mit Rucklern, Diagonalen, Rider/Drohne überholen, Abstand < 1 m, direkt darüber, NaN-Zufallstest, Wechsel des Bezugs, Full gegen Horizontal Only, R3, hinter der Drohne). Rechenmodell, kein Spiel.
