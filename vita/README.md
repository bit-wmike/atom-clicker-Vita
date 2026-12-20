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
| ✕ | kaufen / wählen (halten = mehrfach, Prestige: kurz halten, 0,4 s) · Quark-Laden: nur kaufen |
| ○ | Higgs-Boson fangen |
| △ | Reich wechseln (Atome, Photonen, Strahlung, Kosmos, Periodensystem) |
| L / R | Reiter des aktuellen Reichs wechseln (jedes Reich hat seine Reiter plus „Fortschritt“) |
| Steuerkreuz / linker Stick | Auswahl; ◀ ▶ ändern Steuerstab, Einspeisemenge, Prisma-Abstimmung; ▶ studiert eine Quelle; ◀ gibt einen Quark-Artikel zurück |
| SELECT | Generatoren: Kaufmenge ×1/×10/Max · Upgrades: alle kaufen · Fortschritt: Erfolge/Quark-Laden |
| START | Menü (Musik: ◀▶ Lautstärke, ✕ Stück · Effekte · 30/60 FPS · Eckanzeige · Hinweise · Statistik · Credits · Löschen); das Spiel speichert selbst |

Alles geht auch per Touch: Atom, Photonen und Higgs-Boson antippen, Zeilen antippen = kaufen,
Finger halten = mehrfach kaufen bzw. Prestige auslösen, Listen mit dem Finger schieben.
Abweichung vom Wunsch „✕ oder R = Atom“: R wechselt die Reiter und ✕ kauft, deshalb klickt □ das Atom.

## Inhalt (0.3.0)
9 Generatoren, 250 Upgrades (69 Familien), Fertigkeitenbaum (14), Higgs-Bosonen mit 5 Power-ups,
Stabilitätsfeld (Klicks und Higgs setzen es nicht zurück), Stufen/Erfahrung, Protonisieren, Elektronisieren,
Photonenreich (angeregte Photonen), Strahlungsreich mit Reaktor und Ionisieren, Währungs-Boosts (automatisch
gleich verteilt; ✕ auf einen Boost = Fokus), Overdrive (ein Schalter für alle), Autoklicker/Autokauf/
Auto-Upgrade (immer an), Auto-Protonisieren (Upgrade nach der 1. Ionisierung), Offline-Fortschritt,
Quark-Laden (5 Gegenstände + 5 Farbthemen).

Spätspiel: **Sternenlicht und Kosmos** (35 Himmelsobjekte, 12 Instrumente, Blende in 12 Stufen, Studien,
Beobachten, Gaststerne), **Prisma** (farbige Photonen, Blaues/Grünes/Rotes/Weißes Licht, Spektrum – „Blaues
Kühlmittel“ hebt die Reaktorgrenze für die weiteren Ionisierungen), **Periodensystem** (118 Elemente aus
9 Quellen, Schmieden, Zerfälle, Prisma-Abstimmung, Neutrinos), **175 Erfolge** in 7 Kategorien.
Kurze Hinweise erklären neue Dinge beim ersten Auftauchen (antippen schließt, im Menü abschaltbar).
Ein durchgehend spielender Bot (6 Klicks/s) erreicht das letzte Element nach rund 140 Stunden.

0.3.0 entfernt Tagesaufgaben, Banner und Collider und fasst lange Upgradeketten zusammen.
**Spielstände älter als 0.3.0 werden nicht übernommen** (die alte Datei bleibt als `save.bin.old` liegen,
das Spiel beginnt neu und sagt das beim Start).

Ohne Internet und daher nicht enthalten: Konto, Cloud-Speicher, Bestenliste, Gemeinschaftskraft.
Quarks: 1 je Erfolg, 1 von 300 Higgs-Bosonen.

## Bauen
Siehe `CLAUDE.md`. Kurz: `make TARGET=host`, `make TARGET=vita vpk`, `make sim`.
