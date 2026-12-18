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
