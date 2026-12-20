"""German texts for the late-game tables (Cosmos, Prism, Periodic Table, daily quests, themes, banners).
Shared by tools/gen_tables.py (achievements) and tools/gen_ext.py (tables). Translated from the original's English
data files (src/lib/data/cosmos.ts, chromatic.ts, elements.ts, sites.ts, dailyQuests.ts, quarkShop.ts)."""

OBJ_DE = {
    "sun": ("Sonne", "Sie enthält 99,8 % der Masse des Sonnensystems."),
    "earth": ("Erde", "Die einzige bekannte Welt, die Leben trägt."),
    "moon": ("Mond", "Er entfernt sich jedes Jahr 3,8 cm weiter von der Erde."),
    "venus": ("Venus", "Ihre Wolken halten so viel Wärme fest, dass sie heißer ist als Merkur."),
    "tycho": ("Tychos Supernova", "Ein neuer Stern überstrahlte wochenlang die Venus – ein Weißer Zwerg, der sich selbst zerriss."),
    "jupiter": ("Jupiter", "Er wiegt mehr als doppelt so viel wie alle anderen Planeten zusammen."),
    "mars": ("Mars", "Sein Rot stammt von Eisenoxid-Staub, der die ganze Oberfläche bedeckt."),
    "mercury": ("Merkur", "Sein Jahr dauert 88 Tage, von einem Sonnenaufgang zum nächsten vergehen aber 176."),
    "saturn": ("Saturn", "So leicht, dass er im Mittel eine geringere Dichte hat als Wasser."),
    "mira": ("Mira", "Der erste Stern mit erkanntem Zyklus: ein Roter Riese, der alle 332 Tage anschwillt und schrumpft."),
    "ganymede": ("Ganymed", "Der größte Mond im Sonnensystem, breiter als Merkur."),
    "io": ("Io", "Die vulkanisch aktivste Welt im Sonnensystem."),
    "europa": ("Europa", "Unter ihrem Eispanzer liegt ein Ozean aus flüssigem Wasser."),
    "callisto": ("Kallisto", "Eine der am dichtesten verkraterten Oberflächen, die man kennt."),
    "orion_nebula": ("Orionnebel", "Eine leuchtende Wasserstoffwolke in 1.300 Lichtjahren Entfernung, in der neue Sterne entstehen."),
    "titan": ("Titan", "Der einzige Mond mit dichter Atmosphäre – dichter als die der Erde."),
    "saturn_rings": ("Saturnringe", "Meist Wassereis, Hunderttausende km breit und oft nur etwa zehn Meter dick."),
    "crab_nebula": ("Krebsnebel", "Der Rest eines 1054 gesehenen Sternenendes, um einen Pulsar, der sich 30-mal pro Sekunde dreht."),
    "halley": ("Halleyscher Komet", "Halley erkannte, dass die Kometen von 1531, 1607 und 1682 derselbe waren – 1758 kehrte er zurück."),
    "uranus": ("Uranus", "Er rollt auf der Seite um die Sonne, seine Achse ist um 98° geneigt."),
    "ceres": ("Ceres", "Für den fehlenden Planeten zwischen Mars und Jupiter gehalten; heute ein Zwergplanet."),
    "asteroid_belt": ("Asteroidengürtel", "Millionen Felsen zwischen Mars und Jupiter – zusammen leichter als 4 % des Mondes."),
    "neptune": ("Neptun", "Auf dem Papier gefunden, bevor ihn jemand sah – keine 1° neben Le Verriers Vorhersage."),
    "triton": ("Triton", "Er umläuft Neptun rückwärts: ein eingefangener Zwergplanet von jenseits des Neptun."),
    "deimos": ("Deimos", "Vom Mars aus kaum mehr als ein heller Stern."),
    "phobos": ("Phobos", "Er umkreist den Mars schneller, als dieser sich dreht, und geht im Westen auf."),
    "eros": ("Eros", "Der erste Asteroid, der näher kommt als Mars; NEAR Shoemaker landete 2001 auf ihm."),
    "cosmic_rays": ("Kosmische Strahlung", "Je höher Hess flog, desto geladener die Luft: Teilchen regneten aus dem All."),
    "andromeda": ("Andromedagalaxie", "1924 maß Hubble ihre Entfernung: 2,5 Mio. Lichtjahre – die Milchstraße ist eine von unzähligen Galaxien."),
    "pluto": ("Pluto", "76 Jahre lang ein Planet. Sein herzförmiger Gletscher heißt Tombaugh Regio."),
    "cmb": ("Kosmische Hintergrundstrahlung", "Ein Rauschen aus allen Richtungen: das Licht des Urknalls, abgekühlt auf 2,7 Kelvin."),
    "uranus_rings": ("Uranusringe", "Ein Stern blinkte fünfmal vor und fünfmal nach Uranus aus: dünne Ringe, dunkler als Kohle."),
    "sedna": ("Sedna", "Eine der rötesten bekannten Welten; ihr Jahr dauert über 11.000 unserer Jahre."),
    "eris": ("Eris", "Fast so groß wie Pluto und schwerer – wegen ihr verlor Pluto 2006 seinen Planetenstatus."),
    "kilonova": ("Kilonova GW170817", "Zwei Neutronensterne verschmolzen: erst kamen die Gravitationswellen, dann ein Leuchten voller Gold."),
}
DISCOVERER_DE = {
    "Everyone": "Alle", "Prehistoric skywatchers": "Himmelsbeobachter der Vorzeit", "Babylonian astronomers": "Babylonische Astronomen",
    "Johann Palitzsch, as Edmond Halley predicted": "Johann Palitzsch, wie Halley vorhersagte",
    "Urbain Le Verrier and Johann Galle": "Urbain Le Verrier und Johann Galle",
    "Arno Penzias and Robert Wilson": "Arno Penzias und Robert Wilson",
    "James Elliot, Edward Dunham and Jessica Mink": "James Elliot, Edward Dunham und Jessica Mink",
    "Michael Brown, Chad Trujillo and David Rabinowitz": "Michael Brown, Chad Trujillo und David Rabinowitz",
    "LIGO, Virgo and some 70 observatories": "LIGO, Virgo und rund 70 Observatorien",
}
YEAR_DE = {"Prehistory": "Vorzeit", "Antiquity": "Antike"}
INSTR_DE = {
    "eye": ("Bloßes Auge", "Die Planeten wandern zwischen den Fixsternen."),
    "refractor": ("Galileis Fernrohr", "Monde um Jupiter, Ringe um Saturn."),
    "reflector": ("Herschels Spiegelteleskop", "Ein Spiegel, groß genug, um Planet und Stern zu unterscheiden."),
    "prediction": ("Le Verriers Vorhersage", "Uranus weicht von seiner Bahn ab – etwas Unsichtbares zieht an ihm."),
    "spectroscope": ("Spektroskop", "Kirchhoffs und Bunsens Prisma zerlegt Sternenlicht in Linien – Fingerabdrücke der Elemente."),
    "great_refractor": ("Großer Äquatorial-Refraktor", "Die größte Linse der Welt holt winzige Monde aus dem Glanz des Mars."),
    "balloon": ("Hess' Ballon", "Elektroskope steigen 5 km hoch und entladen sich immer schneller."),
    "blink_comparator": ("Lowells Blinkkomparator", "Zwei Fotos derselben Sterne, hin und her, bis ein Punkt springt."),
    "horn_antenna": ("Holmdel-Hornantenne", "Ein 15-m-Horn, so leise, dass jedes Rauschen vom Himmel kommen muss."),
    "airborne_observatory": ("Kuiper Airborne Observatory", "Ein Teleskop über den Wolken misst einen Stern, vor den Uranus gleitet."),
    "sky_survey": ("Palomar-Himmelsdurchmusterung", "Eine Weitwinkelkamera sucht Nacht für Nacht jenseits des Neptun."),
    "ligo": ("LIGO und Virgo", "Laserarme spüren, wie sich der Raum um ein Tausendstel Proton dehnt."),
}
STAT_DE = {
    "photon_value": "Photonenwert", "global": "Produktion", "click": "Klickkraft", "power_up_duration": "Power-up-Dauer",
    "power_up_multiplier": "Power-up-Stärke", "red_light_gain": "Rotes Licht", "green_light_gain": "Grünes Licht",
    "blue_light_gain": "Blaues Licht", "xp_gain": "EP", "electron_gain": "Elektronen", "proton_gain": "Protonen",
    "excited_photon_chance": "Chance angeregter Photonen", "generator": "Generator-Leistung",
    "stability_capacity": "Stabilitätsfeld-Kapazität", "stability_speed": "Stabilitätsfeld-Tempo",
    "stability_boost": "Stabilitätsfeld-Stärke",
}
GUEST_DE = [
    ("SN 185", "Chinesische Astronomen sahen sie 185 acht Monate lang – die älteste aufgezeichnete Supernova."),
    ("SN 1006", "Das hellste Sternereignis der Geschichte, etwa Helligkeit −7,5."),
    ("SN 1054", "23 Tage lang am Taghimmel sichtbar; sie hinterließ den Krebsnebel."),
    ("SN 1181", "Chinesische und japanische Astronomen beobachteten sie 185 Tage lang."),
    ("SN 1604", "Keplers Stern, die letzte mit bloßem Auge gesehene Supernova der Milchstraße."),
    ("Nova Persei 1901", "Sie erreichte Helligkeit 0,2, entdeckt vom Amateur Thomas Anderson."),
    ("Nova Aquilae 1918", "Die hellste Nova des 20. Jahrhunderts, Helligkeit −0,5."),
    ("SN 1987A", "Ihre Neutrinos erreichten die Detektoren Stunden vor ihrem Licht."),
]
NEUTRINO_DE = [
    "Billionen Neutrinos fliegen jede Sekunde durch deinen Körper – fast keines berührt ihn.",
    "Etwa 60 Milliarden Sonnenneutrinos durchqueren jeden Quadratzentimeter von dir pro Sekunde.",
    "Cowan und Reines wiesen Neutrinos 1956 am Savannah-River-Reaktor nach.",
    "Wolfgang Pauli schlug das Neutrino 1930 vor, um die Energieerhaltung zu retten.",
    "Ein Neutrino könnte ein Lichtjahr Blei durchqueren und käme wohl unbehelligt heraus.",
]

PRISM_DE = {
    "blue_focus": ("Blauer Fokus", lambda l: "Antippen macht %d Schaden an blauen Photonen" % (1 + l)),
    "blue_yield": ("Blaue Ausbeute", lambda l: "+%d %% Blaues Licht pro Bruch" % (25 * l)),
    "green_focus": ("Grüner Fokus", lambda l: "Antippen macht %d Schaden an grünen Photonen" % (1 + l)),
    "green_yield": ("Grüne Ausbeute", lambda l: "+%d %% Grünes Licht pro Bruch" % (25 * l)),
    "red_focus": ("Roter Fokus", lambda l: "Antippen macht %d Schaden an roten Photonen" % (1 + l)),
    "red_yield": ("Rote Ausbeute", lambda l: "+%d %% Rotes Licht pro Bruch" % (25 * l)),
    "prism_frequency": ("Prisma-Frequenz", lambda l: "Farbige Photonen erscheinen %d %% öfter" % round((1 / 0.92 ** l - 1) * 100)),
    "prism_persistence": ("Prisma-Ausdauer", lambda l: "Farbige Photonen bleiben %d s länger" % l),
    "prism_afterglow": ("Nachglühen", lambda l: "Farbige Photonen bleiben %s s länger" % fmt1(0.5 * l)),
    "prism_autofocus": ("Prisma-Autofokus", lambda l: "Der Photonen-Autoklicker trifft farbige Photonen mit %d %% der Antipp-Wirkung" % (25 + 15 * l)),
    "prism_excitation": ("Prisma-Anregung", lambda l: "%d %% Chance, dass ein angeregtes Photon ein farbiges freisetzt" % l),
    "prism_excited_chance": ("Angeregtes Spektrum", lambda l: "+%s %% Chance auf angeregte Photonen" % fmt1(0.5 * l)),
    "prism_resonance": ("Prisma-Resonanz", lambda l: "%d %% Chance, dass ein angeregtes Photon ein farbiges trifft" % (10 * l)),
    "prism_tuning": ("Prisma-Abstimmung", lambda l: "50-nm-Fenster: Linien darin kosten ×0,2 Licht, außerhalb ×2 (nie mehr als ohne)"),
    "red_ember": ("Rote Glut", lambda l: "×%s Atomproduktion" % fmt1(1 + 0.1 * l)),
    "red_spark": ("Roter Funke", lambda l: "×%s Klickkraft" % fmt1(1 + 0.2 * l)),
    "green_bloom": ("Grüne Blüte", lambda l: "×%s Protonen beim Protonisieren" % fmt1(1 + 0.1 * l)),
    "green_charge": ("Grüne Ladung", lambda l: "×%s Elektronen beim Elektronisieren" % fmt1(1 + 0.1 * l)),
    "blue_enrichment": ("Blaue Anreicherung", lambda l: "+%d %% Reaktorleistung" % (10 * l)),
    "blue_coolant": ("Blaues Kühlmittel", lambda l: "Reaktor-Obergrenze +%d %%" % (10 * l)),
    "white_spectrum": ("Volles Spektrum", lambda l: "+%d %% Licht jeder Farbe" % (50 * l)),
    "white_radiance": ("Weißes Strahlen", lambda l: "×%s Atomproduktion" % fmt1(1 + 0.5 * l)),
    "white_prism": ("Breiteres Prisma", lambda l: "%d farbige Photonen gleichzeitig" % (5 + l)),
    "white_pulse": ("Weißer Puls", lambda l: "+%d Photonen-Autoklicks alle 5 Sekunden" % l),
}


def fmt1(v):
    s = ("%.1f" % v).rstrip("0").rstrip(".")
    return s.replace(".", ",")


ELEM_DE = ("Wasserstoff Helium Lithium Beryllium Bor Kohlenstoff Stickstoff Sauerstoff Fluor Neon Natrium Magnesium Aluminium "
           "Silicium Phosphor Schwefel Chlor Argon Kalium Calcium Scandium Titan Vanadium Chrom Mangan Eisen Cobalt Nickel Kupfer "
           "Zink Gallium Germanium Arsen Selen Brom Krypton Rubidium Strontium Yttrium Zirconium Niob Molybdän Technetium Ruthenium "
           "Rhodium Palladium Silber Cadmium Indium Zinn Antimon Tellur Iod Xenon Caesium Barium Lanthan Cer Praseodym Neodym "
           "Promethium Samarium Europium Gadolinium Terbium Dysprosium Holmium Erbium Thulium Ytterbium Lutetium Hafnium Tantal "
           "Wolfram Rhenium Osmium Iridium Platin Gold Quecksilber Thallium Blei Bismut Polonium Astat Radon Francium Radium "
           "Actinium Thorium Protactinium Uran Neptunium Plutonium Americium Curium Berkelium Californium Einsteinium Fermium "
           "Mendelevium Nobelium Lawrencium Rutherfordium Dubnium Seaborgium Bohrium Hassium Meitnerium Darmstadtium Roentgenium "
           "Copernicium Nihonium Flerovium Moscovium Livermorium Tenness Oganesson").split()
assert len(ELEM_DE) == 118

FAMILY_DE = {
    "actinide": "Actinoide", "alkali": "Alkalimetalle", "alkaline": "Erdalkalimetalle", "halogen": "Halogene",
    "lanthanide": "Lanthanoide", "metalloid": "Halbmetalle", "noble": "Edelgase", "nonmetal": "Nichtmetalle",
    "post": "Metalle", "transition": "Übergangsmetalle",
}
SITE_DE = {
    "accelerator": ("Beschleuniger", "Teilchenbeschleuniger verschmelzen Strahl und Ziel zu superschweren Elementen.", "Fermium identifizieren"),
    "bigbang": ("Urknall", "Die ersten Minuten des Universums schufen Wasserstoff, Helium und eine Spur Lithium.", "Von Anfang an"),
    "cosmic": ("Kosmische Strahlung", "Schnelle Kerne aus dem All spalten C, N und O in Beryllium und Bor.", "Kosmische Strahlung entdecken"),
    "decay": ("Radioaktiver Zerfall", "Uran und Thorium zerfallen über eine Kette kurzlebiger Elemente.", "Uran und Thorium identifizieren"),
    "lowmass": ("Rote Riesen", "Sonnenähnliche Sterne blähen sich auf und fangen langsam Neutronen ein.", "Mira entdecken"),
    "massive": ("Supernovae", "Sterne über acht Sonnenmassen enden als Supernova und schmieden bis über Eisen.", "Den Krebsnebel entdecken"),
    "neutron": ("Kilonova", "Verschmelzende Neutronensterne schleudern Gold, Platin und die schwersten Elemente hinaus.", "Die Kilonova GW170817 entdecken"),
    "reactor": ("Reaktor", "Dein Reaktor beschießt Uran und erzeugt Elemente, die die Natur kaum hinterlässt.", "Uran identifizieren"),
    "whitedwarf": ("Weiße Zwerge", "Ein zu schwerer Weißer Zwerg explodiert und erzeugt das meiste Eisen im Universum.", "Tychos Supernova entdecken"),
}

QUEST_DE = {
    "atoms_earned": "Verdiene heute %s Atome.",
    "buildings_purchased": "Kaufe heute %s Generatoren.",
    "chromatic_breaks": "Zerbrich heute %s farbige Photonen.",
    "chromatic_each_color": "Zerbrich heute je %s rote, grüne und blaue Photonen.",
    "clicks_100": "Klicke heute %s-mal.",
    "clicks_250": "Klicke heute %s-mal.",
    "power_ups_collected": "Sammle heute %s Power-ups.",
    "achievements_ten": "Schalte heute %s Erfolge frei.",
    "electronize_three_times": "Elektronisiere heute %s-mal.",
    "fuel_injected": "Spritze heute %s u Brennstoff in den Reaktor.",
    "higgs_bosons_collected": "Fange heute %s Higgs-Bosonen.",
    "complete_other_daily_quests": "Erledige die anderen 2 Tagesaufgaben.",
    "protonise_once": "Protonisiere heute mindestens einmal.",
    "upgrades_purchased": "Kaufe heute %s Upgrades.",
    "starlight_earned": "Sammle heute %s Sternenlicht.",
    "cosmos_studies": "Schließe heute %s Studien im Kosmos ab.",
}

THEME_DE = {
    "theme_atoms_amethyst": ("Amethyst", "Färbt das Atom-Reich violett."),
    "theme_atoms_ember": ("Glut", "Färbt das Atom-Reich in warmer Glut."),
    "theme_atoms_emerald": ("Smaragd", "Färbt das Atom-Reich smaragdgrün."),
    "theme_atoms_frost": ("Frost", "Färbt das Atom-Reich eisig blau."),
    "theme_photons_gold": ("Goldenes Photon", "Färbt das Photonen-Reich golden."),
    "theme_photons_crimson": ("Purpurflackern", "Färbt das Photonen-Reich purpurrot."),
    "theme_photons_teal": ("Türkisdrift", "Färbt das Photonen-Reich türkis."),
    "theme_photons_silver": ("Silberhalo", "Färbt das Photonen-Reich silbern."),
    "theme_photons_prism": ("Prisma", "Teilt das Photonen-Reich in rotes, grünes und blaues Licht."),
    "theme_radiation_cherenkov": ("Tscherenkow-Blau", "Färbt das Strahlungs-Reich im blauen Tscherenkow-Leuchten."),
    "theme_radiation_amber": ("Bernsteinkern", "Färbt das Strahlungs-Reich bernsteinfarben."),
    "theme_radiation_crimson": ("Purpurkern", "Färbt das Strahlungs-Reich purpurrot."),
    "theme_radiation_violet": ("Violetter Kern", "Färbt das Strahlungs-Reich violett."),
}
BANNER_DE = {
    "banner_up": ("Up-Quark", "Ein helles, energiegeladenes Banner."),
    "banner_down": ("Down-Quark", "Ein erdiges Banner."),
    "banner_charm": ("Charm-Quark", "Ein leuchtendes Banner."),
    "banner_strange": ("Strange-Quark", "Ein geheimnisvolles Banner mit Sternbildern."),
    "banner_top": ("Top-Quark", "Ein schweres, goldenes Banner."),
    "banner_bottom": ("Bottom-Quark", "Ein tief kastanienrotes Banner."),
    "banner_gluon": ("Gluon", "Rot, Grün und Blau wie eine Farbladung."),
    "banner_boson": ("Higgs-Boson", "Ein edles Banner in Weiß und Gold."),
    "banner_neutrino": ("Neutrino", "Ein blasses, geisterhaftes Banner."),
    "banner_hadron": ("Hadronenjet", "Ein dunkles, zusammengesetztes Banner."),
    "banner_atom": ("Atom", "Ein blaues Banner mit Elektronenschalen."),
    "banner_proton": ("Proton", "Ein goldenes Banner mit drei Quarks."),
    "banner_electron": ("Elektron", "Ein grünes Banner aus einer Elektronenwolke."),
    "banner_photon": ("Photon", "Ein violettes Banner mit einer Lichtwelle."),
    "banner_red_light": ("Rotes Licht", "Glüht wie ein zähes rotes Photon."),
    "banner_green_light": ("Grünes Licht", "Webt wie ein flinkes grünes Photon."),
    "banner_blue_light": ("Blaues Licht", "Wellt sich wie ein blaues Photon beim Teilen."),
    "banner_cosmos": ("Kosmos", "Tiefer Raum mit Milchstraße, ferner Sonne und Ringplanet."),
}
PATTERNS = ["rays", "cells", "waves", "constellation", "chevrons", "hazard", "lattice", "rings", "aurora", "stripes",
            "orbitals", "nucleus", "cloud", "beam", "facets", "weave", "split", "galaxy"]
