# CLAUDE.md – Atom Clicker für die PS Vita (Unterordner `vita/`)

## Zusammenarbeit mit Mike
- Sprache Deutsch, kurz und ehrlich. Mike testet auf der PS Vita Slim PCH-2016 (HENkaku), nutzt Linux
  (Raspberry Pi 5) und schickt `ux0:data/AtomClicker/atomclicker-log.txt` (+ `_prev`), Screenshots, `save.bin`.
- Repo `github.com/bit-wmike/atom-clicker-vita` (Fork von Ayfri/Atom-Clicker), Branch `main`, Push nur nach origin.
  Das Original (alles außerhalb von `vita/`) bleibt unverändert.
- Commit-Autor `bit-wmike <295828+bit-wmike@users.noreply.github.com>`, Nachricht `Vita x.y.z: <Zusammenfassung>`
  + englische Stichpunkte. Keine Modellnamen in Code/Commits.

## Aufbau
- `src/game.c/.h` – Spiellogik als C-Port von `src/lib/helpers/managers` + `src/lib/data` (Formeln mit Quelle im
  Kommentar). Zahlen sind normale `double` wie die JS-Numbers des Originals (das Original verlässt den
  double-Bereich nie); `num.c` (log10-Darstellung aus Prismenwerk) dient nur der Formatierung (Suffixe K, M, B, …).
- `src/gamedata.c/.h` – **generiert**: `bun vita/tools/dump_data.ts` (im Repo-Wurzelordner, Svelte-Runes werden
  gestubbt) → `data/gamedata.json` → `tools/gen_tables.py` (deutsche Namen/Beschreibungen, Bedingungen,
  Effekt-Codes). Nach Datenänderungen im Original beide Schritte ausführen.
- `src/app.c` – Reiter, Overlays, Eingabe (Tasten + Touch über Trefferflächen `hit()`), Toasts, Speichern
  (`save.bin` = rohes `Save`-Struct, Magic `ATCL`, Version 2; neue Felder vor `reserve` anhängen und Reserve
  verkleinern), `settings.ini`, Offline-Fortschritt (auch nach Standby: dt > 5 s).
- `src/scene.c` – linke Szene: glühendes Atom, Photonenfeld (+ farbige Photonen), Reaktor, Kosmos-Himmel, Periodensystem,
  Higgs-Boson, Partikel.
- `src/draw.c`, `font.c`, `audio.c` – aus Prismenwerk (Drawlist → vita2d bzw. Software-Rasterizer).
- `platform/host/main_host.c` (headless, Screenshots), `platform/vita/main_vita.c` (vita2d, Audio-Thread, Log),
  `platform/vita/vpk.mk` (TITLE_ID `ATCL00001`).
- `tools/make_atlas.py` – Sprite-Atlas aus den SVG-Icons des Originals (braucht `pip install cairosvg`) und den
  Kenney-Partikeln; `tools/make_art.py` – LiveArea-Bilder (8-Bit-Palette, Pflicht für die LiveArea),
  `tools/stamp_version.py` stempelt die Version beim VPK-Bau ein.

## Bauen und Testen
```sh
export VITASDK=/usr/local/vitasdk PATH=$VITASDK/bin:$PATH
make TARGET=vita vpk -j8      # build/vita/AtomClicker_Vita_<VERSION>.vpk + atomclicker_vita-<VERSION>.elf
make TARGET=host -j8          # build/host/atomclicker_host <frames> <ordner> [skript]
make sim && build/host/sim <stunden> [klicks/s] [save.bin]   # Bot mit echter Spiellogik
```
- Version in `VERSION`; zu jeder VPK die ELF mitliefern (`out/`, nicht im Repo).
- Host-Skript: Zeilen `<frame> <tasten-hex> [tx ty]` (Touch solange tx/ty), Tasten: hoch 1, runter 2, links 4,
  rechts 8, ✕ 10, ○ 20, △ 40, □ 80, L 100, R 200, Start 400, Select 800. `SHOT=f1,f2`, `SHOT_EVERY=n`,
  `CLOCK=<unix-s>`, `CMDSTAT=1` (Vertex-Zahlen, GPU-Regel: kein Aufruf > 65535 Vertices).
- Fortgeschrittene Spielstände für Screenshots: `build/host/sim 16 6 x.bin`, nach `<ordner>/save.bin` kopieren und
  den Host mit `CLOCK=$((1800000000+16*3600))` starten (Bot-Uhr beginnt bei 1,8e9).
- Der Host-Rasterizer zeigt feine Diagonalen an Dreieckskanten (Füllregel) – nur auf dem Host.

## Spätspiel (seit 0.2.0)
- `src/late.c` – Kosmos (CosmosManager), Prisma (ChromaticManager/ChromaticField), Periodensystem (PeriodicManager.tick
  mit Uhren je Quelle), Farbthemen (seit 0.3.0 ohne Tagesaufgaben/Banner).
  Hooks in `game.c`: `late_effects` (Effektquellen), `late_derive`, `late_tick`, `late_offline`, `late_ionize_flash`,
  Blaues Kühlmittel in `rad_max_cpm`.
- `src/extdata.c/.h` – **generiert**: `bun --preload ./tests/preload.ts vita/tools/dump_ext.ts` (Wurzel, nach `bun install`)
  → `data/ext.json` → `tools/gen_ext.py` (deutsche Texte in `tools/de_ext.py`). `gen_tables.py` liest ext.json für die
 neuen Erfolge.
- Spielstand Version 3 (Kapazitäten `CUR_CAP`, `ACH_CAP` … in `game.h`); ältere Stände: `save_load()` liefert 3, `app.c`
  benennt sie in `save.bin.old` um, schreibt eine Logzeile und zeigt beim Intro einen Hinweis (keine Übernahme).
- Original-Simulation: `bun --preload ./tests/preload.ts vita/tools/orig_sim.ts balanced <stunden>` (Meilensteine des
  Originals). Der Original-Bot „Balanced“ prestigt höchstens 2× pro Stunde und tankt max. 20 Elektronen je Tick –
  deshalb ist unser Bot (durchgehend, aggressiv) 2–3× schneller. `ORIGBOT=1 build/host/sim …` ahmt Tank-/Stabregel nach.
- Erkenntnis: Die Wand bei der 2. Ionisierung (Reaktorgrenze 11.000 < 12.000 ZpM) löst nicht Sternenlicht, sondern das
  Prisma-Upgrade **Blaues Kühlmittel** (+10 % Grenze je Stufe, Blaues Licht ab Spektrum 5).

## Stand 0.3.0 (Umbau nach Durchsicht, neues Spielstandformat)
- Datenumbau in den Generatoren: `vita_030()` in `tools/gen_tables.py` (Upgradeketten zusammengefasst: 250 Upgrades,
  69 Familien; Gemeinschaftskraft entfernt; Auto-Kauf 3 Stufen; 14 Fertigkeiten ohne Boost-Verteilung/Collider/
  „Ruhig“-Zweig; 175 Erfolge mit Kategorie `cat`, Raster in „Fortschritt“; neues Upgrade „Auto-Protonisieren“ nach
  der 1. Ionisierung), `tools/gen_ext.py` (Blende 12 Stufen, Zerfallspreise max. ×1,15, 5 Farbthemen à 15 Quarks,
  keine Tagesaufgaben/Banner). Quark-Laden 5 Artikel.
- Entfernt: Tagesaufgaben, Banner, Collider, Reiter „Automatik“ (Automatik immer an), Boost-Zuweisung (automatisch
  gleich verteilt, ✕ setzt einen Fokus), Overdrive ein Schalter für alle (`overdrive_set_all`).
- `late.c`: `APERTURE_STEP 3.5`, `FORGE_SPEED 5.0` (Schmieden + Zerfälle); Kühlmittelpumpen Kostenfaktor 1,3.
- Auto-Protonisieren (`game_update`): Lauf > 30 s, Gewinn ≥ 1 und ≥ 3× letzter Gewinn (`autoProtonLast`).
- Kontext-Hinweise (17, `HINTS`, Bits in `hintsSeen`, Menü „Hinweise“, ini `hints`), Karte rechts über der Fußzeile.
- Bot 200 h: Protonisieren 0 h 53, Elektronisieren 4 h 09, Ionisieren 8 h 02/10 h 17, alle Instrumente 18 h 47,
  Elemente 1/10/45/100/118 bei 13 h 31/16 h 11/42 h 03/112 h 51/136 h 35 (größte Lücke 4,7 h), 163/175 Erfolge.

## Stand 0.2.2 (Feinschliff nach Durchsicht, Spielstand kompatibel)
- Reiter je Reich (`REALM_TABS`, Lucide-Symbole `SPR_L_*` + Namen), Seite „Fortschritt“ (Erfolge/Quark-Laden/
  Tagesaufgaben, SELECT wechselt, erst nach dem ersten Protonisieren); Kopfzeile nur Währungen des Reichs + Quarks.
- Fehler: Overdrive offline pausiert (`OfflineSummary.odPaused`, Reaktormasse vorher/nachher in „Willkommen zurück“),
  Higgs fangen setzt das Stabilitätsfeld nicht zurück (Ruhig-Regeln immer), Quark-Laden ✕ kauft / ◀ gibt zurück.
- Zahlen ab 1e33 wissenschaftlich (`SCI_FROM` in num.c), Prestige 0,4 s halten, nächster Generator mit Namen,
  Menü 7 Punkte, Kaufmenge ×1/×10/Max, ausgebaute Zeilen ans Ende, Klickzahlen verschmelzen
  (`scene_float_merge`), Stufen-Toasts nur bei runden Stufen. Bot unverändert (Og 430 h 55).

## Stand 0.2.0 (0.2.1: deutsche Kommazahlen, Bannerfarben, Toast-Text; Sim `QUARKS=n` für Testspielstände)
- Bot 600 h (6 Klicks/s): 1. Ionisieren 12 h 08, 2. 14 h 24, alle 12 Instrumente 23 h 19, 33 Entdeckungen 23 h 49,
  1. Element 17 h 17, 10/45/100/118 Elemente 24 h/94 h/266 h/431 h, alle 401 Prisma-Stufen, 435/435 Upgrades,
  312/344 Erfolge (es fehlen nur Grind-/Klick-Erfolge wie 1500 je Generator, Links, Stufe 1000), 59 Ionisierungen
  (danach erreicht der Reaktor die Ionisierungslinie nicht mehr – wie im Original gedeckelt).
- Fehlt: Online-Teile (Konto, Bestenliste, Cloud). Collider/Gemeinschaftskraft lokal.

## Stand 0.1.0
- Bot (6 Klicks/s, Regeln wie der Benchmark-Bot des Originals: Prestige bei 5× letztem Gewinn oder Stillstand):
  1. Protonisieren 33 min, Photonenreich 1 h 09, 1. Elektronisieren + Strahlungsreich 3 h 25, 1. Ionisieren 14 h 51, nach 48 h alle
  28 Fertigkeiten, 418/435 Upgrades, 154/221 Erfolge, aber keine 2. Ionisierung (Reaktor 11.000 von 12.000 ZpM;
  Sternenlicht, die Belohnung des Ionisierens, fehlt noch – im Original beschleunigt es genau diese Phase).
- Fehlt (geschätzt): Sternenlicht-Upgrades (~1 Tag), Prisma/Chromatic-Linse + farbiges Licht (~2 Tage),
  Kosmos/Neutrinos (~2 Tage), Periodensystem, Tagesaufgaben, Designs. Online-Teile bewusst weggelassen.
- Steuerung: □ Atom (bzw. Photon/Himmelsobjekt/Signal/Neutrino je Reich), ✕ kaufen, ○ Higgs, △ Reich, L/R Reiter,
  Select Kaufmenge/alle Upgrades, Start Menü.
- Log-Regel (Wurzel-`../CLAUDE.md`): Log `atomclicker-log.txt` + `_prev`, `[status]` alle 2 min, `[perf]` alle 30 s,
  `[hitch]`, Prestige/Erfolge/Reichwechsel; Menü: 30/60 FPS und Eckanzeige FPS/CPU/Akku (`show_stats`).
