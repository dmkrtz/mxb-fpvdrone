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
