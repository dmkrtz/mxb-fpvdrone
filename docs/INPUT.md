# Eingabeschicht (ab 1.4.0-alpha.1)

Alle Eingaben der Drohne laufen durch `input_core.h` (Logik, ohne Windows, nativ testbar) und `input.h` (Windows: Tastatur, XInput, QPC-Zeit). `drone.h` liest nur noch das `Frame`, nie ein Gerät.

```
Raw (ein Abtastzeitpunkt: Fokus, Pad, Tasten)
  -> Bindings (Aktion -> Tasten/Knöpfe mit Modifikatoren "mit/ohne R3, Strg")
  -> Detektoren (Edge, TapHold, ShoulderTap, R3-Tap)
  -> Frame (Ereignisse: ein Bild lang, Pegel: solange gehalten, Achsen)
```

- **Bindings:** `Bindings::defaults()` ist die Belegung von 1.3.2, unverändert. Spätere Meilensteine ändern nur diese Tabelle und die Aufrufer. Die F8-Taste von MXB-UI ist vom Spieler umbelegbar (z. B. F2/F3) und wird nie fest angenommen; die Drohne belegt sie nicht.
- **Zeit:** nur die QPC-Frame-Zeit `dt` (wie 1.3.2 auf 50 ms begrenzt), summiert in den Detektoren. Kein `GetTickCount64` für Eingaben (A14). Select: Halten ab 0,6 s, Zielen ab 0,15 s. LB/RB-Tipp: kürzer als 0,4 s.
- **Verbrauch:** Select-Halten feuert genau einmal und löst beim Loslassen keinen Tipp aus. LB+RB (auch nacheinander losgelassen, auch mit R3) schaltet nie den Flugmodus.
- **Fokus:** ohne Fensterfokus liefert die Schicht Nullwerte (Pad und Tasten); F6 und Esc nur mit Fokus.
- **Vorgesehen (noch nicht aktiv):** Kontext-/Prioritätstabelle (Konzept 9.2), Eingabesperre von MXB-UI (`GetInputCapture`, API 4), F6 halten (500 ms) für das Quick Menu. Die Schicht ist dafür vorbereitet: ein Detektor je Taste mit eigenem Latch, Aktionen statt Tasten.

Test: `sh tools/input_test.sh` (nur g++). Vergleicht die Schicht mit der Auswertung von 1.3.2 an gleichen Eingabesequenzen (30/60/144 fps, Ruckler, Fokusverlust, zufällige Kontexte).


## Alpha 5A: Modern und Classic

Ein Eingabeweg: `Layer::frame()` wertet je nach `Scheme` entweder `classic()` (die Auswertung von 1.3.2 / alpha.4, unverändert, gegen 1.3.2 geprüft) oder `modern()` aus. Beide liefern dasselbe `Frame`; `drone.h` kennt keinen zweiten Controller.

- **Modern:** kein R3-Modifikator. Start Ausgang, Select-Tippen = Ansicht, Select-Halten (0,6 s) für das Quick Menu reserviert (`Frame::quick`, tut nichts), Select als Akkord-Ebene (A Land Here, X Mittellinie, B Offset zurück, Y nächster Viewpoint, ←/→ Flugmodus, ↑ OSD, ↓ Sound, RB Action-Gimbal). A/Y/B wirken nach Flugzustand (`Ctx.chase`): Manuell A Follow / Y Watch / B Ziel lösen, Follow A,B lösen / Y Watch, Watch A Follow / Y,B lösen. LB/RB = Zoom aus/ein (`ZoomPad`): nur im manuellen Acro 120 ms Verzögerung, zweite Schulter = sofort Hover und bricht den Zoom ab, Loslassen des Paars löst nichts aus (alles bleibt gesperrt, bis beide oben sind). R3 = `recenter`.
- **Abbruch ohne künstliche Loslass-Ereignisse:** `cancel()` bei Fokusverlust, Pad-Trennung, Schemawechsel und Wechsel des Besitzers (Acro/Follow/Watch/Kameramodus, nur Modern). Danach zählen gehaltene Knöpfe/Tasten erst nach dem Loslassen (`blockBtn/blockKey`), die rechte Stick-Achse erst wieder, wenn sie neutral ist (|Rohwert| < 7000), Schultern/L3 laufen bei Kontextwechsel weiter. Auch das erste Bild nach dem Start nimmt, was gehalten wird (der F6-/Options-Druck).
- **Tests:** `sh tools/input_test.sh` (Classic gegen 1.3.2, 1,6 Mio. Bilder; gleiche Eingaben werden in beiden mit derselben, unabhängig geschriebenen Neutral-Sperre versehen) und `sh tools/input_modern_test.sh` (jede Modern-Belegung, Select-Grenzen 0,15/0,6 s bei 30/60/144 fps, Schultern, Abbruch, Zufall).

## Alpha 5D: Recovery-Aktionen, R3-Ausrichtung, OSD-Hinweise

- **Recenter Camera:** R3 tippen (Modern, beim Loslassen). Kamera zur Körper-/Bezugsrichtung zurück, Zoom bleibt.
- **Align Body (manuelles Target Lock):** R3 halten ≥ 0,5 s, Select + LB oder Taste B. Der Körper dreht mit höchstens 90°/s zur Zielrichtung, die Kamera bleibt über den Gimbal auf dem Ziel (`rig::alignStep`). Ein ausdrückliches Drehen (RS X, Pfeile) beendet es, Verlassen von Target Lock stellt den Versatz mit ≤ 90°/s zurück, Movement Direction löscht ihn. Gehaltenes R3 wird verbraucht (kein zusätzliches Recenter). Nur wenn `drone::alignAble` (Subject Relative aktiv); sonst ist R3 halten = Recenter.
- **Reset Shot:** Select + R3 (Modern) oder Taste Y (Modern und Classic). Setzt Zoom der aktuellen Ansicht auf 1,0 (weich, `zoomEase`), beendet Flug zu Wegpunkt und in Follow die manuelle Formation (`chase::resetForm`). Classic bekommt kein neues Pad-Chord, damit das Verhalten bitgleich zu 1.3.2 bleibt (`tools/input_test.sh`).
- **Reset Follow Position** (bestehend) löscht jetzt zusätzlich die manuelle Orbit-Offsets (`manualT`, `idleUp`).
- **Hinweis-Modi** (F8 > Acro > OSD, Schlüssel `hint_mode`): Minimal (3 Gruppen), Contextual (bis 6, Standard), Extended (alle, eigene Spalte), Off. Die Zeile wird vom Layout (`osd_layout.h`) nach Priorität gekürzt; ausgeblendete Gruppen erscheinen als "+N".
- **Fahrer-Info** (Name, P x/n, Ping, Debug) hat eine eigene Platte unter der Signalplatte und fließt nicht mehr in die Hinweiszeile.
- **Diagnose Fisheye:** `fovdiag:` Zeilen im Log (Ziel-/Zustandswechsel, Spielkameramodus, Projektions-FOV, fovK, Feldbasis, Tempo, Fahrerabstand), 2×/s für 10 s nach jedem Wechsel. `holdExternalCamera()` erzwingt den Kameramodus 2 neu, falls das Spiel ihn beim Wechsel des Zuschauerziels verlässt (Hypothese, nicht im Spiel bestätigt).

Tests: `tools/layout_test.sh` (5824 Prüfungen: 9 Auflösungen, 4 Hinweismodi, 1,0/1,35-fache Textbreite, Grenzen, Überlappungen), `tools/input_modern_test.sh` Abschnitt 8, `tools/cam_test.sh` Abschnitt 7 (Ausrichtung bei 30/60/144/60+Stall fps).

## Alpha 5E: L3-Boost
In Follow bewegt der Stick die Kameradrohne unabhängig vom Verfolgen (Orbit/Distanz/Höhe, `docs/FOLLOWER.md` Alpha 5E). L3 hält Boost ×`man_boost` (Standard 2); mit `man_toggle` wird L3 zum Umschalter (nur im Follow-Modus, Zustand wird beim Verlassen verworfen). Keine neue Belegung für Classic.
