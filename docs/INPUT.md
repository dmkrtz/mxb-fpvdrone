# Eingabeschicht (ab 1.4.0-alpha.1)

> Hinweis: Die Bezeichnungen alpha.N sind Entwicklungsstufen; alles hier Beschriebene ist in Stable 1.4.1 enthalten (Stand 26.12.2026). Wo ein Absatz vom Code abweicht, gilt der Code.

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
- **Vorgesehen (Eingabesperre `GetInputCapture` und F6 halten sind seit Alpha 6 umgesetzt, siehe dort):** Kontext-/Prioritätstabelle (Konzept 9.2), Eingabesperre von MXB-UI (`GetInputCapture`, API 4), F6 halten (500 ms) für das Quick Menu. Die Schicht ist dafür vorbereitet: ein Detektor je Taste mit eigenem Latch, Aktionen statt Tasten.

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
- **Hinweis-Modi** (F8 > HUD & Sound, Schlüssel `hint_mode`): Compact (3 Gruppen), Full (bis 6, Standard), Full + list (alle, eigene Spalte), Off. Die Zeile wird vom Layout (`osd_layout.h`) nach Priorität gekürzt; nicht passende Hinweise werden durch "Menu > Controls" ersetzt.
- **Fahrer-Info** (Name, P x/n, Ping, Debug) hat eine eigene Platte unter der Signalplatte und fließt nicht mehr in die Hinweiszeile.
- **Diagnose Fisheye:** `fovdiag:` Zeilen im Log (Ziel-/Zustandswechsel, Spielkameramodus, Projektions-FOV, fovK, Feldbasis, Tempo, Fahrerabstand), 2×/s für 10 s nach jedem Wechsel. `holdExternalCamera()` erzwingt den Kameramodus 2 neu, falls das Spiel ihn beim Wechsel des Zuschauerziels verlässt (Hypothese, nicht im Spiel bestätigt).

Tests: `tools/layout_test.sh` (5824 Prüfungen: 9 Auflösungen, 4 Hinweismodi, 1,0/1,35-fache Textbreite, Grenzen, Überlappungen), `tools/input_modern_test.sh` Abschnitt 8, `tools/cam_test.sh` Abschnitt 7 (Ausrichtung bei 30/60/144/60+Stall fps).

## Alpha 5E: L3-Boost
In Follow bewegt der Stick die Kameradrohne unabhängig vom Verfolgen (Orbit/Distanz/Höhe, `docs/FOLLOWER.md` Alpha 5E). L3 hält Boost ×`man_boost` (Standard 2); mit `man_toggle` wird L3 zum Umschalter (nur im Follow-Modus, Zustand wird beim Verlassen verworfen). Keine neue Belegung für Classic.

## Alpha 5F: Kalibrierung, Barrierefreiheit, Presets, Single Stick

Alle Werte stehen in einem Struct (`input::Cal`, `input_core.h`), das `drone.h` einmal je Bild aus den Einstellungen füllt (`input::g_cal`) und die Schicht sicher begrenzt (`Cal::safe()`: NaN/unendlich/außerhalb des Bereichs → nächster sicherer Wert). **Die Vorgaben sind das Verhalten von 1.3.2** (bitgleich: `tools/input_test.sh`, alle 65 536 Stickwerte und 256 Triggerwerte; `tools/ctl_test.sh` liest zusätzlich die Standardwerte aus `tune.h` und vergleicht sie mit `Cal{}`: eine alte Einstellungsdatei ohne die neuen Schlüssel ändert nichts).

| Einstellung (F8 > Controller) | Schlüssel | Standard | Wirkung |
|---|---|---|---|
| Linker / rechter Stick Totzone (Flug) | `dz_l`, `dz_r` | 17 % | je Achse (wie 1.3.2), unabhängig links/rechts |
| Trigger-Totzone | `dz_t` | 12 von 255 | LT/RT, auch in Acro-Gas |
| Stick-Empfindlichkeit | `in_sens` | 100 % | multipliziert den Ausgang, auf ±1 begrenzt (über 100 % wird Vollausschlag früher erreicht) |
| Kurve (weiches Zentrum) | `in_curve` | 65 % | Anteil des quadratischen Teils (0 % = linear) |
| Kamera-Empfindlichkeit | `cam_sens` | 100 % | Schwenk-/Neigegeschwindigkeit des Gimbals |
| Acro-Totzone | `ac_dz` | 5 % | `acro::stick`; Acro behält Totzone, Expo und Raten dort (nie doppelt) |
| Acro-Gier-Empfindlichkeit | `yaw_sens` | 100 % | multipliziert `ycrate`/`yawrate` |
| Haltedauer | `hold_k` | 100 % | skaliert Select-Halten (0,6 s), R3-Halten (0,5 s), F6-Halten (0,5 s), 40–300 % |
| Boost umschalten | `man_toggle` | aus | L3/Shift schaltet Boost ein/aus (alle Modi); Fokus-/Pad-Verlust, Schemawechsel, Aus/Ein der Drohne löschen ihn |
| Schrittzoom | `step_zoom` | aus | ein Schritt je LB/RB-Druck (Faktor 0,8 je Schritt, 1,0× bis 0,1×); PageUp/PageDown bleiben stetig |
| Sticks tauschen | `swap_sticks` | aus | nicht in Acro (dort bleibt die Belegung) |
| Select-Tipp öffnet Quick Menu | `menu_tap` | aus | Alpha 6; Select-Halten bleibt (feuert genau einmal) |
| Controller-Vorschau | `in_diag` | aus | OSD-Panel; automatisch bei geöffneter F8-Seite "Controller" |

**Controller-Presets** (`ctl_presets.h`, Vorschlagswerte als Testeingaben): Precise (Acro-Totzone 12 %, Expo 0,40, Angle-Limit 20°, Gier 55 %, Kamera 60 %), Standard (5 %, 0,35, 55°, 100 %, 100 % = bisheriges Verhalten), Aggressive (5 %, 0,10, 55°, 130 %, 120 %), Custom. Sie wirken auf Acro-Familie und Kamera (`ac_dz`, `expo`, `maxtilt`, `yaw_sens`, `cam_sens`). Die Totzonen der Flugsticks (17 %) und die Flugkurve gehören **nicht** zu einem Preset, damit ein Preset Drift-Einstellungen nie überschreibt. Wer einen dieser Werte von Hand ändert, steht auf Custom, die übrigen bleiben. **Befund:** die 12 % von Precise sind größer als die 5 % von Standard (Acro), die 17 % der Flugsticks aber größer als beide; die Tabelle der Spezifikation ist nur für die Acro-Sticks stimmig. Wirkung (`ctl_curves.csv`): Rollrate bei 25 % Stick 36 / 56 / 61 °/s, bei 50 % 140 / 165 / 190 °/s, Gier bei 50 % 60 / 126 / 182 °/s (Precise / Standard / Aggressive).

**Single Stick Broadcasting** (`ctrl_profile` = 1): läuft auf der Modern-Schicht (das gespeicherte Schema und alle Belegungen bleiben unverändert und kommen beim Ausschalten zurück; beim Umschalten verfällt alles Gehaltene). Der rechte Stick wird ignoriert (Drift stört das Bild nicht); LS bewegt Drohne/Formation, LB/RB Zoom, LT/RT Höhe, D-Pad links/rechts Fahrer, A Follow, Y Watch, B lösen, X Reset Shot, L3 Boost (immer Umschalter), Select öffnet das Quick Menu (Alpha 6). Nichts davon braucht zwei Tasten gleichzeitig; die Akkorde von Modern bleiben zusätzlich. In Acro gilt der normale rechte Stick. Kamerasteuerung, Body Heading usw. über das Quick Menu.

**Vorschau** (`osd.h` `controllerPreview`, `input::Diag`): Rohposition (orange), Wirkung nach Totzone/Kurve/Empfindlichkeit (weiß), Totzonenkreis, Trigger-Balken, gemessene Ruhelage (cyan; EMA, nur wenn ein Stick ≥ 0,75 s ruhig und nahe der Mitte ist, nie ohne Fokus) und ein Vorschlag für die Totzone. **Nur Anzeige**: die Neutralstellung wird nie automatisch verändert oder im Flug gelernt.

Tests: `sh tools/ctl_test.sh` (808 Prüfungen: Totzonengrenzen 0–60 %, Monotonie, Symmetrie, Vollausschlag, Empfindlichkeit 25/250 %, Kurve, Trigger 0–100, niedrige/hohe Drift, Diagonalen, Ruhelagen-Messer, Presets gegen die echten Acro-Kurven, Haltedauer ×0,5/1/2 bei 30/60/144 fps, Boost-Umschalter mit allen Abbrüchen, Schrittzoom Modern/Classic, Sticktausch, Single Stick mit je einer Taste, Select-Tipp-Menü, Tastaturbetrieb ohne Pad, 400 zufällige Kalibrierungen inkl. NaN).

## Alpha 6: Quick Menu

Das Quick Menu ist ein **Teil der Drohne**: ein Modell (`qmenu.h`, reine Logik), ein Dispatcher (`drone.h` `menuExec`), ein Renderer (`osd.h` `quickMenuDraw`, eigene Schrift). Es funktioniert mit stock MX Bikes und nur dem Plugin der Drohne. MXB-UI ist **nie** Voraussetzung (nicht vorhanden, ausgeschaltet, alt, API < 4, defekt: alle Menüs und alle Einstellungen sind trotzdem da). Genau ein Besitzer, genau ein Zeichenweg; die Drohne simuliert keine Tastatureingabe und belegt F8 nie.

### Öffnen

| Eingabe | Drohne aus | Drohne an |
|---|---|---|
| F6 tippen | schaltet ein (dieser Druck öffnet nie das Menü) | schaltet beim **Loslassen** aus |
| F6 halten (0,5 s × `hold_k`) | schaltet ein | öffnet das Menü genau einmal; Loslassen tut danach nichts |
| Modern: Select halten (0,6 s) | – | öffnet das Menü |
| Modern: Select tippen | – | öffnet das Menü nur mit `menu_tap` (Single Stick Broadcasting: immer) |
| Classic: R3 + Select | – | öffnet das Menü (verbraucht Select-Tipp/-Halten und den R3-Tipp "Viewpoint") |
| eigene Taste (`key_menu`: Keine, Einfügen, Entf, Tab, F10, F11, F12) | – | öffnet / schließt; Standard: keine |

**Änderung gegenüber Alpha 5:** F6 schaltete bisher beim Drücken ein/aus. Aktiv schaltet es jetzt beim Loslassen aus, damit ein Halten nicht erst ausschaltet. Ein- und Ausschalten bleibt ein Tipp. Verlust des Fokus beim Halten löst nichts aus.

### Navigation

Pad: D-Pad hoch/runter = Auswahl, links/rechts = Wert ändern (Auswahlwerte rollen, Zahlen in der Schrittweite der Einstellung), A = bestätigen / Aktion, B = zurück (an der Wurzel: schließen), Select/Start = schließen. Tastatur: Pfeile, Enter, Esc (Esc, das das Menü schließt, schaltet die Drohne nicht aus), F6, eigene Taste. Halten wiederholt nach 0,45 s alle 0,12 s (zeitbasiert, bei 30/60/144 fps gleich). Alles, was beim Öffnen gehalten wird, muss erst losgelassen werden ("armed"), nichts leckt hinein oder hinaus. Maus/Mausrad: nicht unterstützt (die Drohne hat auf der Strecke keinen Zeigerzugriff).

### Inhalt

Hauptseite: Betriebsarten (Watch, Follow, Broadcast, Free Flight, Target Lock, FPV Acro, Angle, Horizon, Acro Trainer, Custom), Fahrerwahl (Rennreihenfolge), Kamera, Follow, Mehr (OSD, Controller, Ton, Erweitert, Steuerungsübersicht). Die Seiten zeigen nur, was im aktuellen Zustand gilt (z. B. keine Kamera-/Follow-/Shot-Einträge im manuellen Acro). Erweiterte Seiten (Advanced: Follow, Manual, Camera, Free, Acro, Controller, Sound) decken dieselben Schlüssel ab wie F8; `tools/qmenu_test.sh` prüft, dass jede F8-Einstellung erreichbar ist. Alle Änderungen laufen über **einen** Speicher (`tune::menuSet`, dieselbe Logik wie F8: Presets, Custom, Pilot). **Das Menü ändert nie das OSD** (Sichtbarkeit nur über den eigenen Eintrag "OSD", nie als Nebenwirkung).

**Betriebsarten** (`qmenu::plan`): sie setzen Einstellungen und drücken danach (zwei Bilder später) die 1.3.2-Tasten von `chase::update` (A = Follow/Freigeben, Y = Watch/Wechsel). Watch/Follow/Broadcast brauchen ein Ziel; ohne Fahrer wird das gemeldet, nichts umgestellt. Broadcast = Follow + Preset "Broadcast". Free Flight / Target Lock setzen `cc_manual` 0/2 und beenden einen laufenden Follow.

**Fahrerwahl:** wählt in Follow/Watch den Fahrer (`chase::pickId`), im manuellen Target Lock `tlId`, sonst den Vorzugsfahrer.

**Flug während das Menü offen ist:** die Drohne bekommt ein leeres Eingabebild. Im manuellen Acro hält sie über Emergency Hover (`menuHold`) und gibt erst frei, wenn Sticks und Gas wieder neutral sind. Fokus-/Padverlust oder Pad-Trennung (bei per Pad geöffnetem Menü) schließen das Menü; alle Halte-Zustände werden verworfen (`inp.cancel`).

### MXB-UI (optional, API 4)

API 4 (`OpenWindow`, `CloseWindow`, `GetWindowState`, `GetInputCapture`, `GetSettingsKey`, Ereignis `window`) ist seit **MXB-UI 1.2.20** (Preview) bzw. **1.2.30 (Stable)** veröffentlicht (API 4 selbst gibt es ab MXB-UI 1.2.20; das Fensterrechteck, `GetWindowState` x/y/w/h, und die Vorschau am F8-Fenster brauchen 1.2.30); davor gab es API 3. `mxbui_plugin_api.h` ist die Kopie des veröffentlichten Headers von MXB-UI 1.2.30 (nur lesen). Die Drohne ruft ihn nur mit `api->version >= 4` auf (`tune::uiApi4()`), nie mit veralteten Zeigern.
- `GetInputCapture` (Tasten/Pad hat MXB-UI): die Drohne ignoriert F6/Esc/Tasten/Pad, bricht Gehaltenes ab und schließt ihr Menü.
- Eintrag "Open in MXB-UI" erscheint **nur**, wenn `OpenWindow` verfügbar ist (`tune::uiCanOpen`); öffnet das Fenster nur auf Anforderung; erscheint innerhalb von 1,5 s kein Fenster (`GetWindowState`), meldet die Drohne "MXB-UI did not open its window: use these pages" und die eigenen Seiten bleiben nutzbar. Das Kürzel von MXB-UI (`GetSettingsKey`) wird nur gezeigt, wenn es geliefert wird; sonst steht kein Kürzel da.
- Ohne MXB-UI fehlt der Eintrag; kein Fenster wird je in eine Warteschlange gestellt.

Nicht getestet im Spiel (Stand dieser Zeile): alles, was MXB-UI und das echte Spiel betrifft; getestet sind die Modelle (`tools/qmenu_test.sh`, 301 Prüfungen: Struktur, Relevanz, Pläne aller Kombinationen, Navigation bei 30/60/144 fps, Fahrerwahl, Einstellungsabdeckung, mit/ohne MXB-UI, Steuerungsübersicht, Layout 9 Auflösungen × 2 Skalierungen, Aktivierungswege, Abhängigkeitsscan).

**Abschlussreview (Alpha 6, unabhängige Durchsicht des Codes, keine Spieltests):** bestätigt und behoben: (1) Telemetriepuffer wird beim erneuten Sperren desselben Fahrers (Pause > 0,5 s) und bei langer Stille (> 2 s, `tele_filter.h`) neu gestartet, vorher kroch der Zielpunkt vom alten Ort (Simulation: 481 m daneben, nach 9 s noch 121 m; jetzt 0 m); (2) Betriebsarten prüfen das Ziel **zuerst**, ohne Fahrer wird nichts verändert; (3) Classic, manueller Flug: der im Menü gewählte Fahrer wird beim Follow/Watch-Start verwendet (`chase::pickId`); (4) Acro-Hover wird auch übernommen, wenn Acro erst im Menü eingeschaltet wird; (5) eigene Menütaste funktioniert ohne Controller; (6) die letzte Menüzeile überlappt die Fußzeile nicht mehr (`qm::layout`, 3,9 Zeilen Rand); (7) Meldungen verfallen nach 4 s, ein angefragtes MXB-UI-Fenster wird beim Schließen des Menüs vergessen; (8) Target Lock aus dem Menü merkt sich die vorherige Kamerasteuerung für B. Offen/bekannt: `qm::pages` wird bei offenem Menü zweimal je Bild gebaut (nur dann, kein Einfluss auf den Flug); `sendSpace` (simulierte Leertaste für das Ausblenden der Replay-Oberfläche) ist seit 1.3.x vorhanden und gehört nicht zum Menü; `altitude.h lookHeight` setzt bei > 6 m Sprung neu auf (nicht reproduziert, nicht geändert).

## Alpha 6.1: Select-Ebene, Classic-Menü, Hinweise

- **Select + D-Pad links/rechts (Flugmodus -/+) sporadisch:** Zwei Ursachen. (1) Ein Flugmodus-Wechsel (Free <-> Acro-Familie) ändert den Kontext; `contextChanged()` hat die Select-Ebene gelöscht und Select bis zum Loslassen gesperrt, der nächste Tipp mit gehaltener Select-Taste zählte nicht. Jetzt bleibt Select eine Ebene (`keepSel`), nur der auslösende Knopf bleibt bis zum Loslassen gesperrt. (2) Ein Knopf, der im selben Frame wie Select gedrückt wurde (bei 30 FPS 33 ms), galt als "schon vorher gehalten" und wurde blockiert; blockiert wird jetzt nur, was im Frame davor schon unten war (`prevPb`).
- **R3 + Select:** in jeder Reihenfolge ein Akkord, nie ein Kameraumschalten. Classic-Ebene: Quick Menu (wie Alpha 6). Modern-Ebene mit Classic-Schema (Single Stick): Quick Menu. Modern: Reset Shot (auch wenn R3 zuerst gehalten wird; vorher löste das beim Loslassen den Ansichtswechsel aus).
- **Classic-Belegung (unverändert, dokumentiert):** Select tippen = nächste Ansicht (genau einmal), Select halten (0,6 s) = Land Here. Das Quick Menu hat in Classic drei unabhängige Zugänge: R3 + Select, F6 halten (0,5 s) und die eigene Taste (`key_menu`).
- **Hinweise (OSD):** kein "+N"-Chip mehr; was nicht passt, wird durch "Menu > Controls" ersetzt (Quick Menu, erste Ebene: Controls). Neue Hinweise nach echter Belegung: Modern `SEL hold` (bzw. `SEL` bei Single Stick oder "Select tippen öffnet das Menü") = Quick Menu, `SEL+R3` = Reset shot; Classic `R3+SEL` = Quick Menu. Stufen: Compact (3), Full (bis 6, Standard), Full + list (alle, Zusatzspalte), Off; die Werte 0 bis 3 behalten ihre Bedeutung.
- **HUD-Schalter:** `osd` = Drone HUD (Hauptschalter), `osd_telem` = Telemetrie (Wertezellen), `osd_rider` = Fahrerinformation (Fahrerplatte), `hint_mode` = Steuerungshinweise, `in_diag` = Reglervorschau. Fehlende Schlüssel = an (bestehende Profile ändern sich nicht). Leertaste / H blendet alles vorübergehend aus (`hideHud`, nicht gespeichert) und stellt genau die Auswahl wieder her; das Quick Menu bleibt erreichbar.
- **Quick Menu:** Backspace = eine Ebene zurück (schließt auf der ersten); Fußzeile zeigt die Tasten des zuletzt benutzten Geräts; unten steht die volle Beschreibung der markierten Zeile (`Item::desc`, bis zu 3 Zeilen, nichts abgeschnitten).
- Tests: `tools/classic_menu_test.sh` (alle Druck-/Loslass-Reihenfolgen, 30/60/144 FPS, Select + D-Pad im selben Frame, 6 Tipps hintereinander, Kontextwechsel zwischen den Tipps).
- **Spieltest 6.1 (dmkrtz, Video jgf7T08sIk):** Die Hinweise stehen jetzt in zwei Zeilen unten (Full / Full + list), alle Steuerungen nach Priorität, Reihenfolge und Skala so, dass nichts abgeschnitten wird (`oslay::planTwoRows`, Panel um 40 px x u höher, `Env::hintRows`); was nicht passt, ersetzt die Route "Menu > Controls". Die Striche neben den Menüzeilen waren Schriftzeichen-Überlauf im Glyphen-Atlas (fett kursive Segoe UI Glyphen ragten in die Nachbarzellen): jetzt pro Zelle beschnitten (`ETO_CLIPPED`) und ein Texel eingerückt.
- **Modern: R3 + Select = Reset Shot** (kein Menü); das Quick Menu öffnet Select halten oder F6 halten. R3 + Select öffnet das Menü nur im Classic-Schema (unabhängig von MXB-UI).

## Alpha 6.1c: slim Quick Menu, Settings, session resume

- **Quick Menu** (first level): Operating mode, Camera view, Rider, Reset Shot, HUD, Controls, Settings, Close. Nothing else - it stays quick.
- **Settings** (drone-owned, works without MXB-UI; same settings model, same file, same `tune::menuSet` as the F8 page): Online (switch, status line, what is sent), Camera, Follow, Flight and controls, and the detail pages (Follow and jumps, Moving the camera drone, Camera control, Free flight, Acro and Angle, Controller and accessibility, Sound and menu, Presets and pilot level, Drone design incl. Studio drone from the clipboard, Share settings = copy / load a page code). With MXB-UI API 4 the first row opens the MXB-UI window.
- `tools/qmenu_test.sh` checks the parity: every F8 setting and button has an entry on the Settings pages (a new F8 setting without a menu entry fails the test).
- **Session change** (`resume.h`): when a session change switches the running drone off (stage leaves 2), it remembers that and starts again by itself (Follow, like F6) once the same event (track + server) has a rider on the track for 1 s, within 90 s. F6 / Esc / pad exit disarm it. `tools/resume_test.sh`.

### Alpha 6.1c: Follow fixes from the ride log, no snap when leaving Watch
- `follow_fix61c.h` (+ `tools/fix61c_test.sh`, data `tools/data/flw61b_ride.csv`): the rider switch ends when the drone is in place horizontally (before: it lingered 25 s / 12 s after the arrival), the wall rule is not used while the rider climbs / descends steeply or flies (a ramp is not a wall: goal 3.7 m -> 6 m), the crash camera starts one metre further out.
- `handover.h` (+ `tools/handover_test.sh`): leaving Watch / Follow (B or automatic) keeps the view direction exactly; the body turns to the view (max 150 deg/s, 720 deg/s2) and the gimbal pan shrinks by as much. Cancelled by a turn / pan / recentre input, Target Lock, acro, Movement Direction or a viewpoint flight. Before: the picture swung to the body at 420-470 deg/s.
  Alpha 6.1d: both gimbals (FPV camera and Action camera) are handled. The one you fly by (Action cam in the Action view, else the FPV cam) keeps its world direction; the other holds its world direction while the body turns and eases to the body afterwards with the same bounded rates. 6.1c used the camera control from BEFORE the release (stale Target Lock) and the Movement-Direction state of the release frame, so the hand-over never started in Follow + Third Person.
- Ctrl+D log: `flwcsv` (see FOLLOWER.md).

## Alpha 7 test checklist

- F6 opens the drone. Switch between a keyboard key, a mouse click and a pad button. Deflect a stick or trigger past 30%, press a key while holding it, then release below 20% and deflect again. Hints should change once per action. Focus loss and MXB-UI capture should not change flight inputs.
- Check Modern and Classic in Free, Follow and Watch. L corresponds to A and F to Y. Modern Watch uses L to follow and F to release. Classic Watch uses L to release and F to follow. Check Single Stick and Select tap separately.
- (History, checklist from Alpha 7) F8 has eight pages, see MENUS.md. Check the original profile before adjusting dead zones. Flight defaults are 17% per stick and Acro defaults to 5%. The 3%, 5% and 7% Acro boundaries are covered offline.
- Switch the MXB-UI language while the drone is active. Check F8, telemetry labels, hints, Quick Menu navigation and fallback to English. Verify the language after a restart. Some longer help text remains English.
- Compare Classic Chase, Broadcast and Hybrid FPV with the same 6.1e profile. Test Watch to Free and Follow to Free with both gimbals. No change to flight parameters is intended.
