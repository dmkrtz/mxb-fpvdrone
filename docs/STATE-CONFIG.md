# Zustandsmodell und Konfiguration (ab 1.4.0-alpha.2)

> Hinweis: Die Bezeichnungen alpha.N sind Entwicklungsstufen; alles hier Beschriebene ist in Stable 1.4.1 enthalten (Stand 26.12.2026). Wo ein Absatz vom Code abweicht, gilt der Code.

## Zustandsmodell (`state.h`)
Getrennte Achsen: Flugmodus, Autopilot (Manual/Watch/Follow/Land), Camera Control (Fixed/Free Look/Target Lock), Body Heading, Ansicht, Layout, Return Behavior, Action Gimbal. In alpha.2 wird sie **nur abgeleitet** (`drone::syncState()`, einmal pro Bild, aus `chase::mode`, `landing`, `freeLand`, `acro::active`, `tune::fmode`, `cinema`, `view`) und bei Änderung als Zeile `state: fm .. ap .. cc .. view ..` ins Log geschrieben. Geflogen wird weiter mit den alten Variablen; spätere Meilensteine ziehen eine Achse nach der anderen auf das Modell um. `state::valid()` prüft die erlaubten Kombinationen (Konzept 3.2).

## Einstellungsdatei (`cfg.h`, `tune.h`), `fpvdrone_settings8.ini`
- **`cfg_ver=4`** (3 = alpha.5a bis 5c; 2 = alpha.2 bis alpha.4) wird mit jedem Speichern geschrieben. Fehlt es (Datei von 1.3.x oder älter), wird beim Laden migriert.
- **Backup:** vor dem ersten Schreiben im neuen Format wird die Datei einmal als `fpvdrone_settings8.ini.bak_1_3_2` kopiert; ein vorhandenes Backup wird nie überschrieben. Schlägt das Backup fehl, bleibt die Datei unverändert (kein Speichern in dieser Sitzung, Log-Zeile `settings: migrating ... FAILED`).
- **Migration** fügt nur fehlende Schlüssel hinzu, vorhandene Werte bleiben: `cc_manual` (aus `cinema`: an = Free Look, aus = Fixed), `cc_auto=2` (Target Lock), `body_heading=0`, `return_manual=0`, `return_auto=1`, `return_delay=1`, `return_speed=60`, `pan_speed=90`, `tilt_speed=90`, `horizon_lock=1`, `action_gimbal=0`, `key_menu=0`. Alle diese Werte haben in alpha.2 noch keine Wirkung. Ab alpha.3 wirkt `body_heading` (0 Movement Direction, 1 Heading Lock; siehe `docs/RIG.md`). `cinema` bleibt der aktive Schalter; `cc_manual` spiegelt ihn.
- **Wiederholbar:** eine Datei mit `cfg_ver>=3` wird nicht angefasst; erneuter Start gibt byte-identische Dateien.
- **Unbekannte Schlüssel** (von einer neueren Version) bleiben erhalten und werden mitgeschrieben (max. 200 Zeilen).
- **Schreiben** atomar (`.tmp` im selben Ordner, dann ersetzen): ein Absturz hinterlässt keine halbe Datei.
- **Robust:** fehlende oder leere Datei = Standardwerte (neuer Nutzer: `info_seen=131`), unvollständige Datei ergänzt die Standards, Zeilen ohne Zahl, ohne `=`, `nan`/`inf` werden ignoriert.
- Downgrade auf 1.3.2: läuft, schreibt die Datei ohne `cfg_ver` und ohne die 1.4-Werte neu; 1.4 migriert dann erneut (das erste Backup bleibt bestehen).
- `info_seen` bleibt in alpha.2 unverändert (der Hinweis "Controls changed (1.4)" kommt mit der neuen Belegung).

Tests: `sh tools/rig_test.sh` (Bewegungsbezug, Körperkurs, Kamera-Rig, ab alpha.3), `sh tools/cfg_test.sh` (Migration, Backup, atomares Schreiben, Zustandskombinationen), `sh tools/input_test.sh` (Eingabeschicht).

## Neue Schlüssel ab alpha.4 (Kamerasteuerung, `docs/RIG.md`)
`pan_limit` (45), `lock_limit` (90), `ret_stab_free` / `ret_stab_lock` / `ret_follow_free` / `ret_follow_lock` / `ret_watch_free` / `ret_watch_lock` (0 Hold, 1 Spring, 2 Smooth Return), `hz_stab` / `hz_follow` / `hz_watch` / `hz_action` / `hz_acro` (0–100 %). Eine vorhandene Datei ohne `hz_*` bekommt 0 (Aussehen wie bisher), ein neues Profil 50 / 50 / 100 / 0 / 0. `cc_manual` / `cc_auto` wirken jetzt, `cinema` spiegelt `cc_manual` (für ein Downgrade). `return_manual`, `return_auto`, `horizon_lock` bleiben gespeichert und werden nicht mehr gelesen (`return_delay`, `return_speed`, `pan_speed`, `tilt_speed`, `action_gimbal` wirken ab alpha.4).

## Alpha 5A: Konfigurationssicherheit

- Neue Schlüssel (nur ergänzt, wenn sie fehlen): `ctrl_scheme` 0 Modern (Standard, auch für bestehende Dateien) / 1 Classic, `tl_track_manual` 1, `tl_track_auto` 0, `tl_move` 0, `follow_style` 0 (die drei letzten werden in 5B/5C wirksam). Eine ausdrücklich gewählte Einstellung wird nie zurückgesetzt, unbekannte Schlüssel bleiben.
- `cfg::readFile` unterscheidet Ok / Missing / OpenFailed / ReadFailed / TooLarge (> 1 MiB). Nur `Missing` ist ein neuer Spieler; bei allen anderen Fehlern, bei einer Datei mit höherem `cfg_ver` (neueres Plugin) und bei fehlgeschlagenem Backup wird die Datei **nie** neu geschrieben (`cfgWriteBlocked`, Logzeile), die Standardwerte gelten nur im Speicher.
- Backups vor der ersten Migration: `.bak_1_3_2` (aus 1.3.x) bzw. `.bak_alpha4` (aus cfg_ver 2); ein vorhandenes Backup wird nie überschrieben.
- Tests: `sh tools/cfg_test.sh` (Migration aus 1.3.2 und alpha.4, Idempotenz, explizite Wahl bleibt, readFile-Zustände, Zukunftsversion, Backups).

## Alpha 5E: cfg_ver 4
`cfg_ver` 4 ergänzt `alt_ctrl` (Follow Dynamic → 2, sonst 1 = Terrain Follow; Standard für neue Dateien über `altCtrlFor`). Backup beim Migrieren: `.bak_1_3_2` (von < 2), `.bak_alpha4` (von 2), `.bak_alpha5` (von 3). Neue Schlüssel (alle `keep`): `alt_ctrl`, `vtrack`, `man_indep`, `man_orbit`, `man_orbit_acc`, `man_dist`, `man_up`, `man_boost`, `man_toggle`, `sw_smooth`, `shot_preset`. Höhe max. 3 → 6 m. Tests: `tools/cfg_test.sh` (Migration 1.3.2/Alpha 4/5C → 4).

## Alpha 5F: neue Schlüssel (cfg_ver bleibt 4)
`dz_l`, `dz_r`, `dz_t`, `in_sens`, `in_curve`, `cam_sens`, `ac_dz`, `yaw_sens`, `hold_k`, `step_zoom`, `swap_sticks`, `ctrl_profile`, `menu_tap`, `in_diag`, `ctl_preset` (alle `keep`, Standardwerte = 1.3.2-Verhalten). Eine Datei ohne diese Schlüssel (1.3.2, Alpha 4, 5C–5E) lädt mit den Standardwerten und verhält sich wie vorher; keine Migration nötig, kein neues Backup. `man_toggle` (5E) zieht auf die Seite Controller um und gilt für alle Modi.

## Alpha 6: keine neue Version

`cfg_ver` bleibt 4. Das Quick Menu verwendet nur vorhandene Schlüssel (`key_menu`, `menu_tap`, `hold_k`, alle F8-Schlüssel); es speichert keinen eigenen Zustand (Menüposition/Seite sind nicht persistent). Das Menü schreibt nur über `tune::menuSet` in dieselbe Einstellungsdatei wie F8. `tools/cfg_test.sh` prüft Dateien mit und ohne die 5F-/6-Schlüssel und einen unbekannten Schlüssel (nicht migriert, nichts verloren, unbekannter Schlüssel bleibt), eine neuere Datei bleibt unberührt, 1.3.2/2/3 migrieren einmal.
