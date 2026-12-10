# Atom Clicker für die PS Vita

Native Homebrew-Fassung von [Atom Clicker](https://github.com/Ayfri/Atom-Clicker) (Ayfri, GPLv3),
neu geschrieben in C mit vita2d. 960×544, 60 FPS, Deutsch, Tasten und Fronttouch.

## Installieren
`AtomClicker_Vita_<Version>.vpk` mit VitaShell installieren. Spielstand, Einstellungen und Log
liegen in `ux0:data/AtomClicker/` (`save.bin`, `settings.ini`, `atomclicker-log.txt`,
`atomclicker-log_prev.txt`).

## Steuerung
| Taste | Funktion |
|---|---|
| □ | Atom klicken (Photonenreich: farbiges bzw. markiertes Photon · Kosmos: Himmelsobjekt, Signal, Gaststern · Periodensystem: Neutrino fangen, Element bestimmen) |
| ✕ | kaufen / wählen (halten = mehrfach, Prestige: 1,2 s halten) |
| ○ | Higgs-Boson fangen |
| △ | Reich wechseln (Atome, Photonen, Strahlung, Kosmos, Periodensystem) |
| L / R | Reiter wechseln |
| Steuerkreuz / linker Stick | Auswahl; ◀ ▶ ändern Boosts, Steuerstab, Einspeisemenge, Prisma-Abstimmung; ▶ studiert eine Quelle |
| SELECT | Generatoren: Kaufmenge ×1/×10/×100/Max · Upgrades: alle kaufen |
| START | Menü (Musik, Lautstärke, 30/60 FPS, Statistik, Credits, Speichern, Löschen) |

Alles geht auch per Touch: Atom, Photonen und Higgs-Boson antippen, Zeilen antippen = kaufen,
Finger halten = mehrfach kaufen bzw. Prestige auslösen, Listen mit dem Finger schieben.
Abweichung vom Wunsch „✕ oder R = Atom“: R wechselt die Reiter und ✕ kauft, deshalb klickt □ das Atom.

## Inhalt (0.2.0)
9 Generatoren, 435 Upgrades (75 Familien), Fertigkeitenbaum (28), Higgs-Bosonen mit 5 Power-ups,
Stabilitätsfeld, Stufen/Erfahrung, Protonisieren, Elektronisieren, Photonenreich (25 Upgrades,
angeregte Photonen), Strahlungsreich mit Reaktor (9 Upgrades) und Ionisieren, Währungs-Boosts,
Overdrive, Collider, Autoklicker/Autokauf/Auto-Upgrade, Offline-Fortschritt, Quark-Laden (7 Gegenstände).

Spätspiel (seit 0.2.0): **Sternenlicht und Kosmos** (35 Himmelsobjekte, 12 Instrumente, Blende, Studien,
Beobachten, Himmel antippen, Gaststerne, Lichtblitz beim Ionisieren), **Prisma** (farbige Photonen im
Photonenreich, Blaues/Grünes/Rotes/Weißes Licht, Spektrum, 24 Upgrades – „Blaues Kühlmittel“ hebt die
Reaktorgrenze für die weiteren Ionisierungen), **Periodensystem** (118 Elemente aus 9 Quellen, Schmieden,
Zerfälle, Prisma-Abstimmung, Neutrinos), **Tagesaufgaben** (lokale Uhr, ohne Server), **Farbthemen und
Banner** im Quark-Laden (prozedural gezeichnet), **344 Erfolge**.

Ohne Internet und daher nicht enthalten: Konto, Cloud-Speicher, Bestenliste.
Lokal nachgebildet: Collider (eigener Ring), „Gemeinschaftskraft“ (fest 10.000 Spieler), Quarks
(1 je Erfolg, 1 je Tagesaufgabe, 1 von 300 Higgs-Bosonen). Spielstände von 0.1.x werden übernommen.

## Bauen
Siehe `CLAUDE.md`. Kurz: `make TARGET=host`, `make TARGET=vita vpk`, `make sim`.
