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
  (`save.bin` = rohes `Save`-Struct, Magic `ATCL`, Version 1; neue Felder vor `reserve` anhängen und Reserve
  verkleinern), `settings.ini`, Offline-Fortschritt (auch nach Standby: dt > 5 s).
- `src/scene.c` – linke Szene: glühendes Atom, Photonenfeld, Reaktor, Higgs-Boson, Partikel.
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

## Stand 0.1.0
- Bot (6 Klicks/s, Regeln wie der Benchmark-Bot des Originals: Prestige bei 5× letztem Gewinn oder Stillstand):
  1. Protonisieren 33 min, Photonenreich 1 h 09, 1. Elektronisieren + Strahlungsreich 3 h 25, 1. Ionisieren 14 h 51, nach 48 h alle
  28 Fertigkeiten, 418/435 Upgrades, 154/221 Erfolge, aber keine 2. Ionisierung (Reaktor 11.000 von 12.000 ZpM;
  Sternenlicht, die Belohnung des Ionisierens, fehlt noch – im Original beschleunigt es genau diese Phase).
- Fehlt (geschätzt): Sternenlicht-Upgrades (~1 Tag), Prisma/Chromatic-Linse + farbiges Licht (~2 Tage),
  Kosmos/Neutrinos (~2 Tage), Periodensystem, Tagesaufgaben, Designs. Online-Teile bewusst weggelassen.
- Steuerung: □ Atom, ✕ kaufen, ○ Higgs, △ Reich, L/R Reiter, Select Kaufmenge/alle Upgrades, Start Menü.
- Log-Regel (Wurzel-`../CLAUDE.md`): Log `atomclicker-log.txt` + `_prev`, `[status]` alle 2 min, `[perf]` alle 30 s,
  `[hitch]`, Prestige/Erfolge/Reichwechsel; Menü: 30/60 FPS und Eckanzeige FPS/CPU/Akku (`show_stats`).
