# Credits

- **Spiel:** *Atom Clicker* von **Ayfri** (https://github.com/Ayfri/Atom-Clicker, https://ayfri.com),
  GNU GPL v3. Die Vita-Fassung ist ein Neuschrieb in C; Mechanik, Formeln, Zahlenwerte, Upgrades,
  Fertigkeiten, Erfolge und Icons stammen aus dem Original (Daten per `tools/dump_data.ts` aus
  `src/lib/data` gelesen, Texte ins Deutsche übertragen). Die Vita-Fassung steht ebenfalls unter
  der GPL v3 (siehe `../LICENSE`).
- **Icons:** die SVG-Icons des Originals (`static/currencies/*.svg`,
  `src/lib/components/icons/**/*.svelte`), GPL v3, beim Bau mit cairosvg gerastert
  (`tools/make_atlas.py`). Die LiveArea-Bilder (`tools/make_art.py`) nutzen das Atom-Icon.
- **Partikel:** Kenney (kenney.nl) Particle Pack, CC0 (`assets/src_art/particles/`).
- **Schrift:** Murecho (The Murecho Project Authors), SIL Open Font License 1.1
  (`assets/fonts/OFL-Murecho.txt`).
- **Musik:** kaino.dev – „Northern Satellite“, „Sleepy Comet“, „Frozen Comet“, CC0.
- **Soundeffekte:** Kenney Interface Sounds, CC0 (`assets/sfx/License-Kenney.txt`); Klick-Töne und
  Akkorde werden zur Laufzeit synthetisiert.
- **Bibliotheken:** stb_truetype, stb_vorbis, stb_image_write (Sean Barrett, Public Domain / MIT);
  vita2d (xerpi, MIT); VitaSDK.
