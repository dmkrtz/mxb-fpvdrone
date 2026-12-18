# Bewegungsbezug, Körperkurs und Kamera-Rig (ab 1.4.0-alpha.3)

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
- Watch und Follow: Körper = Blick des Followers, LS in Watch relativ zu diesem Blick (6.2/6.3, O3: alpha.4).
- Target Lock in manuellem Flug, Grenzen ±90°, PAN LIMIT, Return Behavior, Action Gimbal, R3 Recenter: alpha.4.
- Belegung (RS X dreht im Free Look weiterhin, Pan mit R3 + RS X bzw. J/K): alpha.5.
- Horizon Lock: Die Kamera übernimmt wie in 1.3.2 die kleine Seitenneigung `bank` (max. ~6°, Follower bis 12°). Der Konzepttext "heute schon so" (5.3) stimmt nicht; Entscheidung mit alpha.4.
- Flugphysik (Acro, Momentum-Feder) unverändert.

## Zusatzprüfungen (18.12., `tools/rig_test.sh`, Ergebnisse in `rig_test_output.txt` und den CSV-Dateien)
- **Rearm-Verzögerung 50/100/150/200 ms:** Neu eingerastet wird genau ab der eingestellten Neutralzeit (auf ein Bild genau). Eine schnelle Umkehr rechts nach links (Stick linear über S ms) rastet bei 200 ms erst ab S ≈ 1,2 s neu ein, bei 50 ms schon ab 400 ms. Echte Drift unter der Deadzone rastet nie ein. Ein abgenutzter Stick unter 0,15 plus echte Berührungen rastet bei jeder Verzögerung gleich oft ein, das bestimmt die Schwelle 0,25, nicht die Zeit. Umgesetzt bleibt 200 ms. Korrigiert: Das Bild, in dem der Stick neutral wird, zählt jetzt mit (vorher 200 ms + 1 Bild).
- **Kamerafeder (Follower-Blick):** Teilschritte treffen die analytischen Werte (t90 = 1,94·tau, Einschwingen 2 % = 2,92·tau) bei 30, 60 und 144 FPS bis auf ein Bild, ohne Überschwingen. Die 1.3.2-Einzelschritt-Feder schwang bei der Standard-Look-Zeit 0,06 s und 30 FPS dauerhaft (97 % Überschwingen, kein Einschwingen in 3 s), bei 0,04 s schon ab 60 FPS. Abstimmung unverändert.
- **Relay:** 1.3.2 → alpha.3, alpha.3 → 1.3.2, alpha.3 → alpha.3 über die Weiterleitung von `relay.js` geprüft: Pose bitgleich, Kamera nur mit Flag-Bit 1, Vorzeichen in beide Richtungen, Rundung höchstens 0,5°, NaN/inf → 0, über ±127 geklemmt, kaputte Pakete verworfen. 28 Byte, alle 50 ms, unverändert. Modelle ohne bewegliche Kamerateile (Studio-Teile ohne `tilt`/`pan`) lesen die Werte nicht. Kodierung jetzt in `rig::encodePose` / `rig::decodePose`, die `online.h` selbst benutzt.
