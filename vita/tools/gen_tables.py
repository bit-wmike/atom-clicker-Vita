#!/usr/bin/env python3
"""Turns vita/data/gamedata.json (dumped from the original TypeScript tables by tools/dump_data.ts)
into C tables: src/gamedata.c + src/gamedata.h.
Numbers (costs, multipliers, levels) come straight from the dump; German names and descriptions are
written here; conditions and live ("dyn") effect amounts, which are functions in the original, get rule
codes by id that src/game.c evaluates.
Usage: gen_tables.py <gamedata.json> <out.c> <out.h>"""
import json, math, os, re, sys

sys.path.insert(0, os.path.dirname(__file__))
from de_ext import OBJ_DE, INSTR_DE  # noqa

src, out_c, out_h = sys.argv[1:4]
D = json.load(open(src))


# ------------------------------------------------------------------ Vita 0.3.0: trimmed and compressed tables
# (plan "Durchsicht": fewer, more noticeable purchases; the original's balance otherwise stays)
def vita_030(D):
    ups = D["upgrades"]
    # Community Power (a faked online community) goes
    ups[:] = [u for u in ups if u["id"] != "proton_community_power"]

    # chains of small steps are merged: k consecutive tiers become one (effects combined, cost of the last)
    def merge(fam, k):
        members = [u for u in ups if u["family"] == fam]
        first = ups.index(members[0])
        out = []
        for j in range(0, len(members), k):
            grp = members[j:j + k]
            last = dict(grp[-1])
            effs = []
            for e in grp[0]["effects"]:
                e = dict(e)
                for o in grp[1:]:
                    oe = [x for x in o["effects"] if x["stat"] == e["stat"] and x["target"] == e["target"]][0]
                    if e["kind"] == "mul":
                        e["amount"] = round(e["amount"] * oe["amount"], 6)
                    else:
                        e["amount"] = round(e["amount"] + oe["amount"], 6)
                effs.append(e)
            last["effects"] = effs
            last["name"] = re.sub(r"\d+$", str(j // k + 1), last["name"])
            out.append(last)
        ups[first:first + len(members)] = out
    merge("global_boost", 5)          # 50 -> 10
    for g in GENS:
        merge(g.lower(), 2)           # 22 -> 11 per generator
    merge("click_power_mul", 2)       # 20 -> 10
    merge("click_power_val", 3)       # 15 -> 5
    merge("power_up_interval", 3)     # 15 -> 5
    merge("level_boost", 2)           # 10 -> 5
    merge("stability_speed", 2)       # 10 -> 5
    # 9 "Faster Auto-..." upgrades -> 3 (one per auto-buy skill, three generators each)
    trio = [GENS[0:3], GENS[3:6], GENS[6:9]]
    for t in trio:
        keep = next(u for u in ups if u["id"] == "electron_auto_buy_speed_" + t[0])
        keep["effects"] = [dict(keep["effects"][0], target=x) for x in t]
        keep["cost"] = next(u for u in ups if u["id"] == "electron_auto_buy_speed_" + t[2])["cost"]
        for x in t[1:]:
            ups[:] = [u for u in ups if u["id"] != "electron_auto_buy_speed_" + x]
    # fewer achievements -> each one counts double for Atom Soup
    for u in ups:
        for e in u["effects"]:
            if e["kind"] == "sum" and e["per"] == "achievementCount":
                e["amount"] = round(e["amount"] * 2, 6)
    # gap 2: Auto-Protonize as a late Electron upgrade (after the first ionize)
    ups.append({"id": "electron_auto_protonise", "name": "Auto-Protonize", "family": "electron_auto_protonise",
                "familyName": "Auto-Protonize", "category": "Automation", "cost": 5000, "currency": "Electrons",
                "icon": "proton", "description": "", "effects": [], "gated": False})

    sk = D["skills"]
    drop = {"boostAssignAll", "boostEvenSplit", "collider", "stableAutomation", "stableManipulation", "stableQuantumFlux",
            "stableInteraction", "stableAnomalies"}
    # 9 auto-buy skills -> 3
    by = {s["id"]: s for s in sk}
    for t in trio:
        head = by[t[0] + "AutoBuy"]
        head["effects"] = [dict(by[x + "AutoBuy"]["effects"][0]) for x in t]
        drop.update(x + "AutoBuy" for x in t[1:])
    by[GENS[3] + "AutoBuy"]["requires"] = [GENS[0] + "AutoBuy"]
    by[GENS[6] + "AutoBuy"]["requires"] = [GENS[3] + "AutoBuy"]
    by["higgsOverdrive"]["requires"] = ["unlockLevels"]
    sk[:] = [s for s in sk if s["id"] not in drop]
    for s in sk:
        assert all(r in by and r not in drop for r in s["requires"]), s["id"]

    # Quark shop: no daily quests, boosts distribute themselves; prices follow the smaller achievement income
    D["quarkShop"] = [q for q in D["quarkShop"] if q["id"] not in ("convenience_third_daily_quest", "convenience_keep_currency_boosts")]
    for q in D["quarkShop"]:
        q["cost"] = {"boost_click_power": 35, "boost_global_production": 65, "boost_xp_gain": 30,
                     "convenience_auto_buy_speed": 45, "convenience_power_up_duration": 40}[q["id"]]
    # the reactor wall before the first ionize: cheaper coolant pumps
    for r in D["radiationUpgrades"]:
        if r["id"] == "coolant_pumps":
            r["costMultiplier"] = 1.3


GENS = [g["id"] for g in D["generators"]]
GEN_DE = {
    "molecule": "Molekül", "crystal": "Kristall", "nanostructure": "Nanostruktur", "microorganism": "Mikroorganismus",
    "rock": "Gestein", "planet": "Planet", "star": "Stern", "neutronStar": "Neutronenstern", "blackHole": "Schwarzes Loch",
}
GEN_DE_PL = {
    "molecule": "Moleküle", "crystal": "Kristalle", "nanostructure": "Nanostrukturen", "microorganism": "Mikroorganismen",
    "rock": "Gesteine", "planet": "Planeten", "star": "Sterne", "neutronStar": "Neutronensterne", "blackHole": "Schwarze Löcher",
}
GEN_DESC_DE = {
    "molecule": "Grundbaustein der Materie", "crystal": "Geordnete Molekülstruktur", "nanostructure": "Gebaute Atomanordnung",
    "microorganism": "Lebende Atomfabrik", "rock": "Feste Atommasse", "planet": "Himmelskörper aus Atomen",
    "star": "Kosmische Atomschmiede", "neutronStar": "Ultradichter Atomkern", "blackHole": "Kosmischer Atomsammler",
}
EN_GEN = {g["id"]: g["name"] for g in D["generators"]}

CUR = {"Atoms": "CUR_ATOMS", "Protons": "CUR_PROTONS", "Electrons": "CUR_ELECTRONS", "Photons": "CUR_PHOTONS",
       "Excited Photons": "CUR_EXCITED", "Higgs Boson": "CUR_HIGGS", "Starlight": "CUR_STARLIGHT", "Blue Light": "CUR_BLUE",
       "Green Light": "CUR_GREEN", "Red Light": "CUR_RED", "White Light": "CUR_WHITE", "Decay Events": "CUR_DECAY"}
EXT = json.load(open(os.path.join(os.path.dirname(src), "ext.json")))
STATS = ["auto_buy", "auto_click", "auto_speed", "auto_upgrade", "click", "click_aps", "electron_gain",
         "excited_photon_chance", "excited_photon_double", "excited_photon_duration", "excited_photon_from_max",
         "excited_photon_stability", "generator", "global", "photon_auto_click", "photon_double_chance", "photon_duration",
         "photon_size", "photon_spawn_interval", "photon_stability", "photon_value", "power_up_duration",
         "power_up_interval", "power_up_multiplier", "proton_gain", "stability_boost", "stability_capacity",
         "stability_speed", "start_atoms", "xp_gain", "chromatic_damage", "red_light_gain", "green_light_gain",
         "blue_light_gain"]
CATS = ["Generators", "Click", "Production", "Utility", "Stability Field", "Electrons", "Automation"]
CAT_DE = ["Generatoren", "Klick", "Produktion", "Nützliches", "Stabilitätsfeld", "Elektronen", "Automatik"]
ICONS = ["none", "molecule", "crystal", "nanostructure", "microorganism", "rock", "planet", "star", "neutronStar",
         "blackHole", "atom", "proton", "electron", "photon", "excitedPhoton", "higgsBoson", "click", "globe", "level",
         "trophy", "offline", "generator", "stabilityField", "upgrade", "trendingUp", "players", "whiteLight", "boostMax",
         "balance", "collider", "overdrive", "magnet", "radiation", "moon", "moonStar", "shieldCheck", "shieldCog",
         "shieldPlus"]


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def de_num(v, dec=None):
    """German formatting: 1.000.000 / 1,5 / 2,5 Mio. like the game does."""
    if v >= 1e6:
        units = [(1e33, "Qi"), (1e30, "Qa"), (1e27, "Qd"), (1e24, "Sp"), (1e21, "Sx"), (1e18, "Trd."), (1e15, "Brd."),
                 (1e12, "Bio."), (1e9, "Mrd."), (1e6, "Mio.")]
        for u, n in units:
            if v >= u:
                x = v / u
                s = ("%.2f" % x).rstrip("0").rstrip(".")
                return s.replace(".", ",") + " " + n
    if v == int(v):
        s = "{:,}".format(int(v)).replace(",", ".")
        return s
    s = ("%.2f" % v).rstrip("0").rstrip(".") if dec is None else ("%." + str(dec) + "f") % v
    return s.replace(".", ",")


def mul_txt(m):
    return "×" + de_num(round(m, 4))


# ------------------------------------------------------------------ upgrades
FAM_DE = {
    "Atomic Bonding": "Atombindung", "Molecular Boost": "Molekularschub", "Nano Enhancement": "Nano-Verstärkung",
    "Biological Amplifier": "Bio-Verstärker", "Geological Force": "Geologische Kraft", "Click Power": "Klickkraft",
    "Click Value": "Klickwert", "Global Click Power": "Globale Klickkraft", "Global Multiplier": "Globaler Multiplikator",
    "Click Mastery": "Klick-Meisterschaft", "Level Mastery": "Stufen-Meisterschaft", "Power-up Mastery": "Power-up-Meisterschaft",
    "Global Boost": "Globaler Schub", "Atom Soup": "Atomsuppe", "Offline Cap": "Offline-Grenze",
    "Power-up Interval": "Power-up-Takt", "Level Boost": "Stufenschub", "Proton Power": "Protonenkraft",
    "Electron Yield": "Elektronenausbeute", "Electron Residue": "Elektronenrest", "Protonize Master": "Protonisier-Meister",
    "Quick Start": "Schnellstart", "Auto Clicker Speed": "Autoklicker-Tempo", "Chromatic Lens": "Chromatische Linse",
    "Community Power": "Gemeinschaftskraft", "Electron Harvester": "Elektronenernter", "Proton Collector": "Protonensammler",
    "Prestige Bonus": "Prestige-Bonus", "Quantum Resonance": "Quantenresonanz", "Stellar Core": "Stellarkern",
    "Particle Accelerator": "Teilchenbeschleuniger", "Field Strength": "Feldstärke", "Field Coherence": "Feldkohärenz",
    "Temporal Expansion": "Zeitdehnung", "Faster Auto Upgrade": "Schnelleres Auto-Upgrade",
    "Faster Power-ups": "Schnellere Power-ups", "Cosmic Synergy": "Kosmische Synergie", "Matter Retention": "Materie-Erhalt",
    "Deep Retention": "Tiefer Erhalt",
}
for g in GENS:
    en, de = EN_GEN[g], GEN_DE[g]
    FAM_DE[en + " Boost"] = de + "-Boost"
    FAM_DE[en + " Multiplier"] = de + "-Multiplikator"
    FAM_DE[en + " Level Mastery"] = de + "-Rangmeister"
    FAM_DE["Faster Auto " + en] = "Schneller Auto-" + de
SPECIAL_NAME = {
    "proton_electron_boost_1": "Doppelte Elektronen", "proton_electron_boost_2": "Doppelte Elektronen II",
    "proton_electron_boost_3": "Dreifache Elektronen", "electron_auto_protonise": "Auto-Protonisieren",
    "electron_auto_buy_speed_molecule": "Schnellerer Auto-Kauf I", "electron_auto_buy_speed_microorganism": "Schnellerer Auto-Kauf II",
    "electron_auto_buy_speed_star": "Schnellerer Auto-Kauf III",
}
OFFLINE_CAP_HOURS = {"offline_cap_12h": 12, "offline_cap_1d": 24, "offline_cap_1_5d": 36, "offline_cap_2d": 48, "offline_cap_3d": 72}


def gen_of(t):
    return GENS.index(t) + 1 if t else 0


def gen_list_de(targets):
    names = [GEN_DE[t] for t in targets]
    return names[0] if len(names) == 1 else ", ".join(names[:-1]) + " und " + names[-1]


def upg_desc(u):
    i = u["id"]
    fam = u["familyName"]
    e = u["effects"]
    def tgt():
        return [x["target"] for x in e if x["target"]]
    if fam.endswith(" Boost") and e and e[0]["stat"] == "generator" and u["family"] in [g.lower() for g in GENS]:
        return "%s Produktion: %s" % (mul_txt(e[0]["amount"]), GEN_DE[e[0]["target"]])
    if i.endswith("_multiplier") and e[0]["stat"] == "generator":
        g = e[0]["target"]
        return "×2 Produktion: %s (ab 100 %s)" % (GEN_DE[g], GEN_DE_PL[g])
    if i.endswith("_level_mastery"):
        g = e[0]["target"]
        return "+10 %% Produktion je %s-Rang (100 Stück)" % GEN_DE[g]
    if e and all(x["stat"] == "generator" for x in e) and len(e) >= 1:
        return "%s Produktion: %s" % (mul_txt(e[0]["amount"]), gen_list_de(tgt()))
    if fam == "Click Power":
        return "%s Klickkraft" % mul_txt(e[0]["amount"])
    if fam == "Click Value":
        return "+%s Grundwert pro Klick" % de_num(e[0]["amount"])
    if fam == "Global Click Power":
        return "+%s %% der Atome/s pro Klick" % de_num(round(e[0]["amount"] * 100, 2))
    if i == "global_multiplier" or fam in ("Global Boost", "Proton Power"):
        return "%s gesamte Produktion" % mul_txt(e[0]["amount"])
    if i == "click_mastery":
        return "+10 % Produktion je 100 Klicks im Lauf"
    if i == "level_mastery":
        return "+20 % Produktion je 10 Stufen"
    if i == "power_up_mastery":
        return "×0,9 Power-up-Abstand, ×1,1 Dauer"
    if fam == "Atom Soup":
        return "+%d %% Produktion je Erfolg" % round(e[0]["amount"] * 100)
    if fam == "Offline Cap":
        h = OFFLINE_CAP_HOURS[i]
        return "Offline-Grenze: %s" % ("%d Stunden" % h if h < 24 else ("%s Tag%s" % (de_num(h / 24), "" if h == 24 else "e")))
    if fam == "Power-up Interval":
        return "%s Power-up-Abstand" % mul_txt(e[0]["amount"])
    if fam == "Level Boost":
        return "+%d %% Produktion je Stufe" % round(e[0]["amount"] * 100)
    if fam == "Electron Yield" or i == "proton_electron_harvester":
        return "%s Elektronen beim Elektronisieren" % mul_txt(e[0]["amount"])
    if i == "proton_electron_boost_total_protonises":
        return "+1 Elektron je Protonisierung"
    if fam == "Protonize Master":
        k = int(i.rsplit("_", 1)[1])
        return "+%d %% Produktion je Protonisierung" % (25 * k)
    if fam == "Quick Start":
        return "Start mit %s Atomen nach Protonisieren" % de_num(e[0]["amount"])
    if fam == "Auto Clicker Speed":
        n = int(e[0]["amount"])
        return "Autoklicker: +%d Klick%s pro Sekunde" % (n, "" if n == 1 else "s")
    if fam == "Chromatic Lens":
        return "×2 Schaden an farbigen Photonen"
    if i == "proton_community_power":
        return "+10 % Produktion (Gemeinschaft, offline fest)"
    if i == "proton_collector":
        return "×1,5 Protonen beim Protonisieren"
    if i == "proton_prestige_bonus":
        return "+1 % Produktion je Elektronisierung"
    if i == "proton_quantum_resonance":
        return "+20 % Produktion je 100 Generatoren"
    if i == "proton_particle_accelerator":
        return "+25 % Produktion je Protonisierung"
    if fam == "Field Strength":
        k = int(i.rsplit("_", 1)[1])
        return "+%d %% Stabilitätsfeld-Bonus" % (25 * k)
    if fam == "Field Coherence":
        return "Stabilitätsfeld wächst %d %% schneller" % round(e[0]["amount"] * 100)
    if fam == "Temporal Expansion":
        return "+220 % Feld-Maximum, füllt sich 220 % langsamer"
    if i.startswith("electron_auto_buy_speed_"):
        return "Auto-Kauf %s: Abstand −5 Sekunden" % gen_list_de(tgt())
    if fam == "Faster Auto Upgrade":
        return "Auto-Upgrade: Abstand −5 Sekunden"
    if fam == "Faster Power-ups":
        k = int(i.rsplit("_", 1)[1])
        return "Power-ups erscheinen %d %% öfter" % (10 * k)
    if i == "electron_cosmic_synergy":
        return "+5 % Produktion je Generatorart im Besitz"
    if i == "electron_keep_generators":
        return "Generatoren bleiben beim Protonisieren"
    if i == "electron_keep_generators_deep":
        return "Generatoren bleiben auch beim Elektronisieren"
    if i == "electron_auto_protonise":
        return "Protonisiert selbst, sobald es sich lohnt (3× letzter Gewinn)"
    raise SystemExit("no German description for " + i)


def upg_name(u):
    if u["id"] in SPECIAL_NAME:
        return SPECIAL_NAME[u["id"]]
    n = u["name"]
    for en in sorted(FAM_DE, key=len, reverse=True):
        if n.startswith(en):
            return FAM_DE[en] + n[len(en):]
    if n.startswith("Faster Power-ups") or n.startswith("Even Faster Power-ups"):
        k = u["id"].rsplit("_", 1)[1]
        return "Schnellere Power-ups " + k
    raise SystemExit("no German name for " + u["id"])


# condition codes (see game.c: upg_condition)
def upg_cond(u, ids):
    i, fam = u["id"], u["family"]
    for g in GENS:
        gl = g.lower()
        if fam == gl:
            tier = int(i.rsplit("_", 1)[1])
            return "UC_GEN_BOOST", gen_of(g), tier
        if i == gl + "_multiplier":
            return "UC_GEN_COUNT100", gen_of(g), 0
        if i == gl + "_level_mastery":
            return "UC_GEN_UNLOCKED", gen_of(g), 0
    groups = {"atomic_stability": "molecule", "molecular_boost": "molecule", "nano_enhancement": "nanostructure",
              "biological_amplifier": "microorganism", "geological_force": "rock"}
    if i in groups:
        return "UC_GEN_UNLOCKED", gen_of(groups[i]), 0
    if i == "level_mastery" or fam == "level_boost":
        return "UC_FEATURE", 0, "FT_LEVELS"
    if fam == "global_achievements_mul":
        return "UC_SOUP", 0, int(i.rsplit("_", 1)[1])
    if fam == "offline_cap":
        return "UC_FEATURE", 0, "FT_OFFLINE_PROGRESS"
    if fam == "power_up_interval":
        return "UC_HIGGS_EARNED", 0, 0
    if i == "proton_electron_boost_2":
        return "UC_OWNS", 0, ids.index("proton_electron_boost_1")
    if fam == "proton_auto_click":
        return "UC_SKILL", 0, "SK_autoClicker"
    if fam == "proton_chromatic_lens":
        return "UC_IONIZES", 0, 3
    if i == "proton_stellar_core":
        return "UC_STAR5", 0, 0
    if fam.startswith("stability_"):
        return "UC_FEATURE", 0, "FT_STABILITY_FIELD"
    if i.startswith("electron_auto_buy_speed_"):
        return "UC_SKILL", 0, "SK_" + i[len("electron_auto_buy_speed_"):] + "AutoBuy"
    if fam == "electron_auto_upgrade":
        n = int(i.rsplit("_", 1)[1])
        return ("UC_SKILL", 0, "SK_autoUpgrade") if n == 2 else ("UC_OWNS", 0, ids.index("electron_auto_upgrade_%d" % (n - 1)))
    if fam == "electron_power_up_interval":
        n = int(i.rsplit("_", 1)[1])
        return ("UC_NONE", 0, 0) if n == 1 else ("UC_OWNS", 0, ids.index("electron_power_up_interval_%d" % (n - 1)))
    if i == "electron_keep_generators_deep":
        return "UC_DEEP_RETENTION", 0, ids.index("electron_keep_generators")
    if i == "electron_auto_protonise":
        return "UC_IONIZES", 0, 1
    return "UC_NONE", 0, 0


DYN = {
    "click_mastery": "DY_CLICK_MASTERY", "level_mastery": "DY_LEVEL_MASTERY",
    "proton_electron_boost_total_protonises": "DY_PROTONISES_RUN", "proton_community_power": "DY_COMMUNITY",
    "proton_prestige_bonus": "DY_PRESTIGE_BONUS", "proton_quantum_resonance": "DY_QUANTUM",
    "proton_particle_accelerator": "DY_ACCELERATOR", "electron_cosmic_synergy": "DY_SYNERGY",
}


def eff_c(e, owner_id, dyn_param=0.0):
    kind = {"add": "EK_ADD", "mul": "EK_MUL", "sum": "EK_SUM"}[e["kind"]]
    stat = "ST_" + e["stat"].upper()
    tgt = gen_of(e["target"])
    dyn, amt = "DY_NONE", e["amount"]
    if e["kind"] == "sum":
        dyn = {"achievementCount": "DY_PER_ACHIEVEMENTS", "playerLevel": "DY_PER_LEVEL"}[e["per"]]
    elif amt is None:
        if owner_id.endswith("_level_mastery") and e["stat"] == "generator":
            dyn = "DY_GEN_LEVEL_MASTERY"
        elif owner_id.startswith("protonise_boost_"):
            dyn, amt = "DY_PROTONISE_MASTER", float(owner_id.rsplit("_", 1)[1])
        elif owner_id == "collider":
            dyn = "DY_COLLIDER"
        elif owner_id == "photon_efficiency" or owner_id == "photon_proton_boost":
            dyn = "DY_PHOTON_LEVELS"
        elif owner_id == "photon_stability" or owner_id == "excited_photon_stability":
            dyn, amt = "DY_STAB_SHARE", dyn_param
        else:
            dyn = DYN[owner_id]
        if amt is None:
            amt = 0.0
    return "{ %s, %s, %d, %s, %r }" % (kind, stat, tgt, dyn, float(amt))


# ------------------------------------------------------------------ skills
SKILL_DE = {
    "unlockLevels": ("Stufen freischalten", "Schaltet das Stufensystem frei"),
    "boostAssignAll": ("Boost-Abwurf", "Knopf: alle freien Punkte auf eine Währung"),
    "boostEvenSplit": ("Boost-Ausgleich", "Knopf: Punkte gleichmäßig auf alle Währungen"),
    "collider": ("Collider", "Ring: jede Minute 100 Teilchen einspeisen, je 1.000 Teilchen +0,1 % Produktion"),
    "higgsOverdrive": ("Higgs-Overdrive", "Generator ×2, kostet 1 Higgs-Boson je 5 Minuten"),
    "purpleRealm": ("Photonenreich", "Schaltet das geheimnisvolle Photonenreich frei"),
    "hoverCollection": ("Quantenmagnetismus", "Photonen per Wischen über den Bildschirm sammeln"),
    "radiationRealm": ("Strahlungsreich", "Schaltet das Strahlungsreich mit Reaktor frei"),
    "autoClicker": ("Autoklicker", "Klickt das Atom einmal pro Sekunde"),
    "autoUpgrade": ("Auto-Upgrade", "Kauft alle 30 s die günstigsten Upgrades"),
    "offlineProgress": ("Offline-Fortschritt", "Atome entstehen auch, während du weg bist"),
    "offlineAutoUpgrades": ("Offline-Auto-Upgrade", "Auto-Upgrade kauft offline weiter (1/120 Tempo)"),
    "offlineAutoClick": ("Offline-Autoklick", "Autoklicker klickt offline weiter (1/120 Tempo)"),
    "stabilityField": ("Stabilitätsfeld", "Produktionsbonus wächst, solange du nicht klickst"),
    "stableAutomation": ("Ruhiger Autoklicker", "Autoklicker im Atomreich setzt das Feld nicht zurück"),
    "stableManipulation": ("Ruhige Hände", "Atom-Klicks setzen das Feld nicht mehr zurück"),
    "stableQuantumFlux": ("Ruhiger Photonen-Autoklick", "Photonen-Autoklicker setzt das Feld nicht zurück"),
    "stableInteraction": ("Ruhige Photonenhände", "Photonen-Klicks setzen das Feld nicht zurück"),
    "stableAnomalies": ("Ruhiger Fang", "Higgs-Fang setzt das Feld nicht zurück (seit Vita 0.2.2 immer so)"),
}
for k, g in enumerate(GENS):  # Vita 0.3.0: three auto-buy skills for three generators each
    t = GENS[k:k + 3]
    SKILL_DE[g + "AutoBuy"] = ("Auto-Kauf " + "I" * (k // 3 + 1) if k < 6 else "Auto-Kauf III",
                               "Kauft %s automatisch" % gen_list_de(t))
FEATURES = {"hover_collection", "levels", "offline_auto_click", "offline_auto_upgrade", "offline_progress", "overdrive",
            "purple_realm", "radiation_realm", "stability_field"}
BRANCH = {"core": 0, "boosts": 1, "realms": 2, "automation": 3, "idle": 4}

# ------------------------------------------------------------------ photon / radiation upgrades
PH_DE = {
    "auto_buy_bulk": ("Serienfertigung", lambda l: "Auto-Kauf: %s" % ("so viele wie bezahlbar" if l == 4 else "bis zu %d Generatoren" % [1, 5, 15, 50][l])),
    "auto_clicker": ("Photonen-Autoklicker", lambda l: "Klickt %d Kreis%s alle 5 Sekunden" % (l, "" if l == 1 else "e")),
    "cheap_excited_spawn_boost": ("Instabiler Fluss", lambda l: "Angeregte Photonen öfter (+%s %%)" % de_num(round(0.06 * l, 2))),
    "circle_lifetime": ("Kreisdauer", lambda l: "Kreise bleiben %s s länger" % de_num(0.25 * l)),
    "circle_size": ("Größere Kreise", lambda l: "Kreise %d %% größer" % (5 * l)),
    "double_chance": ("Doppelte Photonen", lambda l: "%d %% Chance auf doppelte Photonen" % (2 * l)),
    "electron_boost": ("Elektronenverstärker", lambda l: "+%d %% Elektronen beim Elektronisieren" % (25 * l)),
    "electron_super_boost": ("Elektronen-Overdrive", lambda l: "+%d %% Elektronen beim Elektronisieren" % (50 * l)),
    "offline_progress": ("Offline-Photonen", lambda l: "Photonen-Klicks und Auto-Kauf auch offline"),
    "photon_efficiency": ("Photoneneffizienz", lambda l: "+1 % Atomproduktion je Photonen-Stufe"),
    "photon_proton_boost": ("Photonenkatalysator", lambda l: "+1 % Protonen je Photonen-Stufe"),
    "photon_spawn_rate": ("Schnellere Kreise", lambda l: "Kreise erscheinen %d %% schneller" % (4 * l)),
    "photon_stability": ("Stabile Photonen", lambda l: "Photonen erhalten %d %% des Feldbonus" % [20, 50, 100][l - 1]),
    "photon_value": ("Photonenwert", lambda l: "+%d Photon%s pro Kreis" % (l, "" if l == 1 else "en")),
    "proton_boost": ("Protonen-Multiplikator", lambda l: "+%d %% Protonen beim Protonisieren" % (15 * l)),
    "proton_super_boost": ("Protonen-Overdrive", lambda l: "+%d %% Protonen beim Protonisieren" % (40 * l)),
    "energetic_decay": ("Energischer Zerfall", lambda l: "Angeregte bleiben %d %% länger" % (20 * l)),
    "excited_auto_click": ("Angeregtes Zielen", lambda l: "Autoklicker trifft auch angeregte Photonen"),
    "excited_from_max_photons": ("Photonenanregung", lambda l: "+%d %% des max. Photonenwerts für Angeregte" % (5 * l)),
    "excited_stabilization": ("Feldüberladung", lambda l: "+%d %% Feld-Max., %d %% langsamer, Photonen-Klicks setzen zurück" % (200 * l, round(((1 + 2 * l) / (1 + l) - 1) * 100))),
    "excited_photon_stability": ("Stabile Angeregte", lambda l: "Angeregte erhalten %d %% des Feldbonus" % [20, 50, 100][l - 1]),
    "excited_yield": ("Doppelt Angeregte", lambda l: "%d %% Chance auf doppelte Angeregte" % (8 * l)),
    "quantum_fluctuation": ("Quantenfluktuation", lambda l: "Angeregte Photonen öfter (+%s %%)" % de_num(round(0.08 * l, 2))),
    "photon_overdrive": ("Photonen-Overdrive", lambda l: "Kreise erscheinen noch %d %% schneller" % (10 * l)),
    "resonant_frequency": ("Resonanzfrequenz", lambda l: "+%d Autoklicks alle 5 Sekunden" % l),
}
PH_COND = {"auto_buy_bulk": "PC_HAS_AUTOBUY", "electron_boost": "PC_ELECTRONS_GT0", "electron_super_boost": "PC_ELECTRONS_10",
           "offline_progress": "PC_OFFLINE", "photon_efficiency": "PC_THREE_UPGRADES", "photon_proton_boost": "PC_HAS_EFFICIENCY",
           "proton_boost": "PC_PROTONS_GT0", "proton_super_boost": "PC_PROTONS_5", "excited_auto_click": "PC_EXCITED_EARNED"}
RAD_DE = {
    "breeder_reactor": ("Brutreaktor", lambda l: "+%s u Brennstoff pro Sekunde" % de_num(round(0.2 * l, 1))),
    "cherenkov_glow": ("Tscherenkow-Leuchten", lambda l: "+%d %% Reaktor-Multiplikator" % (5 * l)),
    "coolant_pumps": ("Kühlmittelpumpen", lambda l: "Leistungsgrenze +%d %%" % (50 * l)),
    "fusion_ignition": ("Fusionszündung", lambda l: "Leistungsgrenze +%s ZpM" % de_num(1000 * l)),
    "graphite_moderators": ("Graphit-Moderatoren", lambda l: "Brennstoff brennt %d %% langsamer" % (10 * l)),
    "ion_lattice": ("Ionengitter", lambda l: "+%d %% Reaktor-Multiplikator" % (20 * l)),
    "isotopic_enrichment": ("Isotopenanreicherung", lambda l: "+%d %% Leistung aus gleichem Brennstoff" % (25 * l)),
    "magnetic_confinement": ("Magnetischer Einschluss", lambda l: "%d %% Chance pro Sekunde: halber Verbrauch" % (10 * l)),
    "neutron_reflector": ("Neutronenreflektor", lambda l: "Jedes Elektron gibt %d %% mehr Brennstoff" % (25 * l)),
}
QUARK_DE = {
    "boost_click_power": ("Schwerer Klick", "Verdoppelt die Klickkraft"),
    "boost_global_production": ("Produktionsschub", "+10 % gesamte Produktion"),
    "boost_xp_gain": ("Erfahrungsschub", "+25 % Erfahrung"),
    "convenience_auto_buy_speed": ("Schnellere Auto-Käufer", "Auto-Kauf 20 % schneller"),
    "convenience_power_up_duration": ("Längere Power-ups", "Power-ups halten 20 % länger"),
}

# ------------------------------------------------------------------ achievements
SKIP_GROUPS = {"Spectrum", "Red Light", "Green Light", "Blue Light", "White Light", "Discoveries", "Instruments", "Studies",
               "Guest Stars", "Neutrinos", "Starlight"}


ACH_GROUP = {}
# Vita 0.3.0: about half of the achievements (grind tiers, menu/link flags, sky clicks go), shown by category
ACH_CATS = ["Generatoren", "Atome und Klicks", "Prestige", "Photonen und Higgs", "Reaktor und Licht", "Kosmos", "Besonderes"]
ACH_KEEP = {
    "Generators Owned": {50, 250, 1000, 3000, 6000, 10000}, "Generator Levels": {1, 10, 30, 75, 150},
    "Clicks": {1, 1000, 10000, 100000, 1000000, 10000000}, "Player Level": {1, 10, 50, 100, 200, 300, 500},
    "Protonizes": {1, 5, 20, 100, 500}, "Electronizes": {1, 5, 20, 100, 500}, "Ionizes": {1, 5, 10, 20, 50},
    "Higgs Boson": {1, 10, 64, 512}, "Photons": {1, 1000, 1000000, 1000000000},
}
ACH_DROP = {"reset_modal_opener", "website_click", "coffee_click", "discord_click", "github_click", "changelog_modal_opener",
            "red_light_10000", "green_light_10000", "blue_light_10000", "white_light_100"}


def ach_cat(name):
    if name in EN_GEN.values() or name in ("Generators Owned", "Generator Levels"):
        return 0
    if name in ("Atoms per Second", "Clicks", "Player Level", "Atoms"):
        return 1
    if name in ("Protonizes", "Electronizes", "Ionizes"):
        return 2
    if name in ("Excited Photons", "Higgs Boson", "Photons", "Currency Boosts", "Photon Upgrades"):
        return 3
    if name in ("Reactor", "Spectrum") or name in LATE_CUR and name != "Starlight":
        return 4
    if name in ("Discoveries", "Instruments", "Studies", "Guest Stars", "Starlight"):
        return 5
    return 6


def ach_keep(name, i, k, n):
    if i in ACH_DROP or name.endswith(" Clicks"):
        return False
    if name in EN_GEN.values():
        return int(i.split("_")[0]) in (1, 50, 100, 500, 1000)
    if name == "Atoms per Second":
        return k % 2 == 0
    if name == "Atoms":
        return k in (0, 2, 4, 6, 8, 10, 11)
    if name in ACH_KEEP:
        return round(n) in ACH_KEEP[name]
    return True


def ach_rows():
    rows = ach_rows_all()
    out = []
    for r in rows:
        name, k = ACH_GROUP[r[0]]
        if ach_keep(name, r[0], k, r[5]):
            out.append(r)
    return out


def ach_rows_all():
    rows = []
    gname = {EN_GEN[g]: g for g in GENS}
    for grp in D["achievementGroups"]:
        name = grp["name"]
        n0 = len(rows)
        if name in LATE_CUR or name in LATE_GROUPS or name.endswith(" Clicks"):
            late_rows(name, grp, rows)
            for k, r in enumerate(rows[n0:]):
                ACH_GROUP[r[0]] = (name, k)
            continue
        ach_group(grp, name, gname, rows)
        for k, r in enumerate(rows[n0:]):
            ACH_GROUP[r[0]] = (name, k)
    return rows


def ach_group(grp, name, gname, rows):
    if True:
        for a in grp["achievements"]:
            i = a["id"]
            num = lambda: float(re.findall(r"[\d.]+(?:e\d+)?", i.split("_", 1)[1] if "_" in i else i)[-1])
            if name in gname:
                g = gname[name]
                n = int(i.split("_")[0])
                tiers = {1: "Ein", 10: "Zehn", 50: "Fünfzig", 100: "Hundert", 250: "250", 500: "500", 750: "750", 1000: "Tausend", 1500: "1500"}
                rows.append((i, "%s %s" % (tiers[n], GEN_DE_PL[g] if n > 1 else GEN_DE[g]),
                             ("Kaufe dein erstes %s" % GEN_DE[g]) if n == 1 else "Besitze %s %s" % (de_num(n), GEN_DE_PL[g]),
                             "AC_GEN_COUNT", gen_of(g), n, 0))
                continue
            simple = {
                "Generators Owned": ("total_", "%s Generatoren", "Besitze insgesamt %s Generatoren", "AC_TOTAL_GENS"),
                "Generator Levels": ("buildings_levels_", "%s Generator-Ränge", "Insgesamt %s Generator-Ränge (je 100 Stück)", "AC_GEN_LEVELS"),
                "Clicks": ("clicks_", "%s Klicks", "Klicke %s-mal", "AC_CLICKS"),
                "Player Level": ("levels_", "Stufe %s", "Erreiche Spielerstufe %s", "AC_LEVEL"),
                "Protonizes": ("protonises_", "%s× Protonisiert", "Protonisiere %s-mal", "AC_PROTONISES"),
                "Electronizes": ("electronizes_", "%s× Elektronisiert", "Elektronisiere %s-mal", "AC_ELECTRONIZES"),
                "Ionizes": ("ionizes_", "%s× Ionisiert", "Ionisiere %s-mal", "AC_IONIZES"),
            }
            if name in simple:
                pre, nm, ds, code = simple[name]
                n = float(i[len(pre):])
                one = {"Clicks": ("Erster Klick", "Klicke das Atom einmal an"),
                       "Generator Levels": ("Erster Generator-Rang", "Erreiche den ersten Generator-Rang (100 Stück)")}
                if n == 1 and name in one:
                    rows.append((i, one[name][0], one[name][1], code, 0, n, 0))
                else:
                    rows.append((i, nm % de_num(n), ds % de_num(n), code, 0, n, 0))
                continue
            if name == "Atoms per Second":
                n = APS[len([r for r in rows if r[3] == "AC_APS"])]
                rows.append((i, "%s Atome/s" % de_num(n), "Erzeuge %s Atome pro Sekunde" % de_num(n), "AC_APS", 0, n, 0))
                continue
            cur = {"Atoms": ("atoms_", "CUR_ATOMS", "Atome"), "Excited Photons": ("excited_photons_", "CUR_EXCITED", "Angeregte Photonen"),
                   "Higgs Boson": ("bonus_higgs_boson_clicked_", "CUR_HIGGS", "Higgs-Bosonen"), "Photons": ("photons_", "CUR_PHOTONS", "Photonen")}
            if name in cur:
                pre, c, label = cur[name]
                n = float(i[len(pre):])
                if c == "CUR_HIGGS":
                    nm = "%s Higgs-Boson%s" % ("Erstes" if n == 1 else de_num(n), "" if n == 1 else "en")
                    ds = "Fange %s Higgs-Boson%s" % (de_num(n), "" if n == 1 else "en")
                elif c == "CUR_EXCITED":
                    k = len([r for r in rows if r[4] == "CUR_EXCITED"])
                    nm = "Angeregt" + ("" if k == 0 else " %d" % (k + 1))
                    ds = "Sammle %s angeregte%s Photon%s" % (de_num(n), "s" if n == 1 else "", "" if n == 1 else "en")
                elif n == 1 and c == "CUR_PHOTONS":
                    nm, ds = "Erstes Photon", "Sammle 1 Photon"
                else:
                    nm, ds = "%s %s" % (de_num(n), label), "Sammle %s %s" % (de_num(n), label)
                rows.append((i, nm, ds, "AC_EARNED", c, n, 0))
                continue
            fixed = {
                "first_boost": ("Kraftverstärker", "Vergib deinen ersten Boost-Punkt", "AC_FIRST_BOOST", 0),
                "max_single_boost": ("Laserfokus", "Bringe einen Währungsboost auf 20 Punkte", "AC_MAX_BOOST", 0),
                "photon_collector": ("Photonensammler", "Kaufe insgesamt 50 Photonen-Upgrade-Stufen", "AC_PHOTON_LEVELS", 50),
                "radiation_mass_500": ("Kritische Masse", "Sammle 500 Masse im Reaktor", "AC_RAD_MASS", 500),
                "radiation_power_100": ("Volle Leistung", "Reaktor auf 100 % Leistung", "AC_RAD_POWER", 1),
                "radiation_cpm_1000": ("Radioaktiv", "Erreiche 1.000 ZpM (Zerfälle pro Minute)", "AC_RAD_CPM", 1000),
                "radiation_upgrades_20": ("Kerntechniker", "Kaufe 20 Reaktor-Upgrades", "AC_RAD_UPGRADES", 20),
                "hidden_atom_clicked": ("Atom-Entdecker", "Fand das versteckte Atom in den Credits", "AC_FLAG", 0),
                "skill_tree_master": ("Meister des Baums", "Alle Fertigkeiten gekauft", "AC_SKILL_MASTER", 0),
                "reset_modal_opener": ("Neugieriger Forscher", "Fand den Zurücksetzen-Knopf, drückte ihn aber nicht", "AC_FLAG", 0),
                "play_time_10min": ("Erste Schritte", "Spiele 10 Minuten", "AC_PLAYTIME", 600),
                "play_time_2h": ("Ausdauernd", "Spiele 2 Stunden", "AC_PLAYTIME", 7200),
                "play_time_30h": ("Atomsüchtig", "Spiele 30 Stunden", "AC_PLAYTIME", 108000),
                "play_time_123h": ("Herr der Zeit", "Spiele 123 Stunden", "AC_PLAYTIME", 442800),
                "time_since_start_10d": ("Zehn-Tage-Spieler", "Spiele seit 10 Tagen", "AC_SINCE_START", 864000),
                "time_since_start_123d": ("Jahrhundert-Spieler", "Spiele seit 123 Tagen", "AC_SINCE_START", 10627200),
                "website_click": ("Webseiten-Besucher", "Website des Autors in den Credits angesehen", "AC_FLAG", 0),
                "coffee_click": ("Kaffee-Unterstützer", "„Buy me a coffee“ in den Credits angesehen", "AC_FLAG", 0),
                "discord_click": ("Gemeinschaftsmitglied", "Discord in den Credits angesehen", "AC_FLAG", 0),
                "github_click": ("Open-Source-Fan", "GitHub-Seite in den Credits angesehen", "AC_FLAG", 0),
                "changelog_modal_opener": ("Änderungsleser", "Die Änderungsliste gelesen", "AC_FLAG", 0),
                "higgs_no_atoms": ("Reines Glück", "Fange ein Higgs-Boson vor dem ersten Atom eines Laufs", "AC_FLAG", 0),
                "atoms_1000_no_upgrades": ("Minimalist", "1.000 Atome im Lauf ohne Atom-Upgrade", "AC_MINIMALIST", 1000),
            }
            if i in fixed:
                nm, ds, code, n = fixed[i]
                rows.append((i, nm, ds, code, 0, n, 0))
                continue
            raise SystemExit("unhandled achievement " + i)
    return rows


LATE_CUR = {"Red Light": ("CUR_RED", "Rotes Licht"), "Green Light": ("CUR_GREEN", "Grünes Licht"),
            "Blue Light": ("CUR_BLUE", "Blaues Licht"), "White Light": ("CUR_WHITE", "Weißes Licht"),
            "Starlight": ("CUR_STARLIGHT", "Sternenlicht")}
LATE_GROUPS = {"Spectrum", "Discoveries", "Instruments", "Studies", "Guest Stars", "Neutrinos"}


def late_rows(name, grp, rows):
    objs = [o["id"] for o in EXT["objects"]]
    for k, a in enumerate(grp["achievements"]):
        i = a["id"]
        n = float(re.findall(r"\d+$", i)[0]) if re.search(r"\d+$", i) else 0
        if name in LATE_CUR:
            c, label = LATE_CUR[name]
            rows.append((i, "%s %s" % (de_num(n), label), "Sammle %s %s" % (de_num(n), label), "AC_EARNED", c, n, 0))
        elif name == "Spectrum":
            rows.append((i, "Spektrum %d" % n, "Erreiche Spektrum %d in allen drei Farben" % n, "AC_SPECTRUM", 0, n, 0))
        elif name == "Discoveries":
            total = len([o for o in EXT["objects"] if not o["given"]])
            if n == total:
                rows.append((i, "Ganzer Himmel", "Entdecke jedes Objekt im Kosmos", "AC_DISCOVERIES", 0, n, 0))
            else:
                rows.append((i, "%d Entdeckung%s" % (n, "" if n == 1 else "en"), "Entdecke %d Objekt%s im Kosmos" % (n, "" if n == 1 else "e"),
                             "AC_DISCOVERIES", 0, n, 0))
        elif name == "Instruments":
            iid = i[len("cosmos_instrument_"):]
            idx = [x["id"] for x in EXT["instruments"]].index(iid)
            nm = INSTR_DE[iid][0]
            rows.append((i, nm, "Baue: %s" % nm, "AC_INSTRUMENT", idx, 0, 0))
        elif name == "Studies":
            rows.append((i, "%d Studien" % n, "Schließe %d Studien im Kosmos ab" % n, "AC_STUDIES", 0, n, 0))
        elif name == "Guest Stars":
            nm = ["Gaststern", "Nova-Jäger", "Hüter der Gaststerne"][k]
            rows.append((i, nm, "Fange %d Gastst%s im Kosmos" % (n, "ern" if n == 1 else "erne"), "AC_GUEST_STARS", 0, n, 0))
        elif name == "Neutrinos":
            nm = ["Geisterteilchen", "Neutrino-Detektor", "Kamiokande"][k]
            ds = "Fange ein Neutrino im Periodensystem" if n == 1 else "Fange %d Neutrinos im Periodensystem" % n
            rows.append((i, nm, ds, "AC_NEUTRINOS", 0, n, 0))
        elif name.endswith(" Clicks"):
            oid = i[len("cosmos_clicks_"):].rsplit("_", 1)[0]
            on = OBJ_DE[oid][0]
            nm = ["Blick auf %s", "Gebannt von %s", "Verloren in %s"][k] % on
            rows.append((i, nm, "Klicke %s %s-mal im Kosmos an" % (on, de_num(n)), "AC_SKY_CLICKS", objs.index(oid), n, 0))
        else:
            raise SystemExit("unhandled late achievement " + i)


APS = [10, 1e3, 1e7, 1e11, 1e15, 1e19, 1e25, 1e30, 1e40, 1e50, 1e60, 1e75, 1e90]
GROUP_DE = {}


def main():
    vita_030(D)
    ups = D["upgrades"]
    ids = [u["id"] for u in ups]
    fams = []
    for u in ups:
        if u["family"] not in fams:
            fams.append(u["family"])
    skills = D["skills"]
    sids = [s["id"] for s in skills]
    H = []
    H.append("// generated by tools/gen_tables.py from data/gamedata.json - do not edit\n#pragma once\n#include <stdint.h>\n")
    H.append("enum { GEN_NONE, %s, GEN_END };\n#define NGEN 9\n" % ", ".join("G_" + g.upper() for g in GENS))
    H.append("enum { %s, ST_COUNT };\n" % ", ".join("ST_" + s.upper() for s in STATS))
    H.append("enum { CUR_ATOMS, CUR_PROTONS, CUR_ELECTRONS, CUR_PHOTONS, CUR_EXCITED, CUR_HIGGS, CUR_STARLIGHT, CUR_BLUE, CUR_GREEN, "
             "CUR_RED, CUR_WHITE, CUR_DECAY, CUR_COUNT };\n")
    H.append("enum { EK_ADD, EK_MUL, EK_SUM };\n")
    H.append("enum { DY_NONE, DY_PER_ACHIEVEMENTS, DY_PER_LEVEL, DY_GEN_LEVEL_MASTERY, DY_CLICK_MASTERY, DY_LEVEL_MASTERY, "
             "DY_PROTONISES_RUN, DY_PROTONISE_MASTER, DY_COMMUNITY, DY_PRESTIGE_BONUS, DY_QUANTUM, DY_ACCELERATOR, DY_SYNERGY, "
             "DY_COLLIDER, DY_PHOTON_LEVELS, DY_STAB_SHARE, DY_OVERDRIVE };\n")
    H.append("enum { %s, FT_COUNT };\n" % ", ".join("FT_" + f.upper() for f in sorted(FEATURES)))
    H.append("enum { UC_NONE, UC_NEVER, UC_GEN_BOOST, UC_GEN_COUNT100, UC_GEN_UNLOCKED, UC_FEATURE, UC_SOUP, UC_HIGGS_EARNED, "
             "UC_OWNS, UC_SKILL, UC_STAR5, UC_DEEP_RETENTION, UC_IONIZES };\n")
    H.append("enum { PC_NONE, %s };\n" % ", ".join(sorted(set(PH_COND.values()))))
    H.append("enum { AC_GEN_COUNT, AC_TOTAL_GENS, AC_GEN_LEVELS, AC_APS, AC_CLICKS, AC_LEVEL, AC_PROTONISES, AC_ELECTRONIZES, "
             "AC_IONIZES, AC_EARNED, AC_FIRST_BOOST, AC_MAX_BOOST, AC_PHOTON_LEVELS, AC_RAD_MASS, AC_RAD_POWER, AC_RAD_CPM, "
             "AC_RAD_UPGRADES, AC_FLAG, AC_SKILL_MASTER, AC_PLAYTIME, AC_SINCE_START, AC_MINIMALIST, AC_SPECTRUM, AC_DISCOVERIES, "
             "AC_INSTRUMENT, AC_STUDIES, AC_SKY_CLICKS, AC_GUEST_STARS, AC_NEUTRINOS };\n")
    H.append("enum { %s, IC_COUNT };\n" % ", ".join("IC_" + i.upper() for i in ICONS))
    H.append("typedef struct { uint8_t kind, stat, target, dyn; double amount; } Eff;\n")
    H.append("typedef struct { const char *name, *desc; double cost, rate; } GenDef;\n")
    H.append("typedef struct { const char *id, *name, *desc; double cost; short family, tier; uint8_t cat, cur, cond, condGen, icon, neff; int condArg; Eff eff[3]; } UpgDef;\n")
    H.append("typedef struct { const char *name; short first, count; uint8_t cat; } FamDef;\n")
    H.append("typedef struct { const char *id, *name, *desc, *requirement; double cost; float x, y; uint8_t cur, feature, branch, icon, neff, nreq; short req[2]; Eff eff[3]; } SkillDef;\n")
    H.append("typedef struct { const char *id, *name; const char *const *desc; double baseCost, costMul; uint8_t maxLevel, excited, cond; short effFirst; uint8_t effPerLevel; } PhotonDef;\n")
    H.append("typedef struct { const char *id, *name; const char *const *desc; double baseCost, costMul; uint8_t maxLevel, ionizes; } RadDef;\n")
    H.append("typedef struct { const char *id, *name, *desc; uint8_t kind, arg, cat; double n; } AchDef;\n")
    H.append("typedef struct { const char *id, *name, *desc; int cost; uint8_t neff; Eff eff[2]; } QuarkDef;\n")
    H.append("typedef struct { const char *name; double duration, multiplier; } PowerUpDef;\n")
    rows = ach_rows()
    H.append("#define NUPG %d\n#define NFAM %d\n#define NSKILL %d\n#define NPHOTON %d\n#define NRAD %d\n#define NACH %d\n#define NQUARK %d\n#define NPOWERUP %d\n" % (
        len(ups), len(fams), len(skills), len(D["photonUpgrades"]), len(D["radiationUpgrades"]), len(rows), len(QUARK_DE), len(D["powerUps"])))
    H.append("enum { %s };\n" % ", ".join("SK_" + s for s in sids))
    H.append("enum { %s };\n" % ", ".join("PH_" + p["id"].upper() for p in D["photonUpgrades"]))
    H.append("enum { %s };\n" % ", ".join("RU_" + r["id"].upper() for r in D["radiationUpgrades"]))
    H.append("enum { %s };\n" % ", ".join("QK_" + q.upper() for q in QUARK_DE))
    H.append("enum { %s };\n" % ", ".join("ACH_" + re.sub(r"[^A-Z0-9]", "_", r[0].upper()) for r in rows))
    H.append("enum { %s };\n" % ", ".join("U_" + i.upper() for i in ids))
    H.append("extern const GenDef GENS[NGEN];\nextern const UpgDef UPGS[NUPG];\nextern const FamDef FAMS[NFAM];\n"
             "extern const SkillDef SKILLS[NSKILL];\nextern const PhotonDef PHOTONS[NPHOTON];\nextern const Eff PHOTON_EFFS[];\n"
             "extern const RadDef RADS[NRAD];\nextern const AchDef ACHS[NACH];\nextern const QuarkDef QUARKS[NQUARK];\n"
             "#define NACHCAT 7\nextern const char *const ACH_CAT_NAMES[NACHCAT];\nextern const PowerUpDef POWERUPS[NPOWERUP];\nextern const char *const CAT_NAMES[7];\n")

    C = ['// generated by tools/gen_tables.py from data/gamedata.json - do not edit\n#include "gamedata.h"\n#include <stddef.h>\n']
    C.append("const char *const CAT_NAMES[7] = { %s };\n" % ", ".join(cstr(c) for c in CAT_DE))
    C.append("const GenDef GENS[NGEN] = {\n")
    for g in D["generators"]:
        C.append("  { %s, %s, %r, %r },\n" % (cstr(GEN_DE[g["id"]]), cstr(GEN_DESC_DE[g["id"]]), float(g["cost"]["amount"]), float(g["rate"])))
    C.append("};\n")
    C.append("const UpgDef UPGS[NUPG] = {\n")
    for u in ups:
        cond, cg, arg = upg_cond(u, ids)
        fi = fams.index(u["family"])
        tier = [x["id"] for x in ups if x["family"] == u["family"]].index(u["id"]) + 1
        effs = ", ".join(eff_c(e, u["id"]) for e in u["effects"]) or "{ 0 }"
        icon = "IC_" + (u["icon"] or "none").upper()
        if isinstance(arg, str):
            argc = arg
        else:
            argc = str(arg)
        C.append("  { %s, %s, %s, %r, %d, %d, %d, %s, %s, %d, %s, %d, %s, { %s } },\n" % (
            cstr(u["id"]), cstr(upg_name(u)), cstr(upg_desc(u)), float(u["cost"]), fi, tier, CATS.index(u["category"]),
            CUR[u["currency"]], cond, cg, icon, len(u["effects"]), argc, effs))
    C.append("};\n")
    C.append("const FamDef FAMS[NFAM] = {\n")
    for f in fams:
        members = [k for k, u in enumerate(ups) if u["family"] == f]
        assert members == list(range(members[0], members[0] + len(members))), f
        u0 = ups[members[0]]
        nm = upg_name(u0) if len(members) == 1 else FAM_DE.get(u0["familyName"], upg_name(u0))
        C.append("  { %s, %d, %d, %d },\n" % (cstr(nm), members[0], len(members), CATS.index(u0["category"])))
    C.append("};\n")
    C.append("const SkillDef SKILLS[NSKILL] = {\n")
    for s in skills:
        nm, ds = SKILL_DE[s["id"]]
        req = [sids.index(r) for r in s["requires"]] + [-1, -1]
        effs = ", ".join(eff_c(e, s["id"]) for e in s["effects"]) or "{ 0 }"
        ft = "FT_" + s["feature"].upper() if s["feature"] else "FT_COUNT"
        reqtxt = cstr("Benötigt 1 Photonen-Upgrade") if s["requirement"] else "NULL"
        C.append("  { %s, %s, %s, %s, %r, %rf, %rf, %s, %s, %d, IC_%s, %d, %d, { %d, %d }, { %s } },\n" % (
            cstr(s["id"]), cstr(nm), cstr(ds), reqtxt, float(s["cost"]), s["x"] / 550.0, s["y"] / 264.0, CUR[s["currency"]], ft,
            BRANCH[s["branch"]], s["icon"].upper(), len(s["effects"]), len(s["requires"]), req[0], req[1], effs))
    C.append("};\n")
    pe = []
    for p in D["photonUpgrades"]:
        nm, fn = PH_DE[p["id"]]
        C.append("static const char *const PHD_%s[] = { %s };\n" % (p["id"], ", ".join(cstr(fn(l + 1)) for l in range(p["maxLevel"]))))
    C.append("const Eff PHOTON_EFFS[] = {\n")
    eff_first = {}
    for p in D["photonUpgrades"]:
        per = max(len(x) for x in p["effects"])
        eff_first[p["id"]] = (len(pe), per)
        for l, es in enumerate(p["effects"]):
            for k in range(per):
                if k < len(es):
                    share = [0.2, 0.5, 1][l] if p["id"].endswith("photon_stability") else 0
                    pe.append(eff_c(es[k], p["id"], share))
                else:
                    pe.append("{ 0, 0, 0, 0, 0.0 }")
    C.append("  " + ",\n  ".join(pe or ["{ 0 }"]) + "\n};\n")
    C.append("const PhotonDef PHOTONS[NPHOTON] = {\n")
    for p in D["photonUpgrades"]:
        nm, _ = PH_DE[p["id"]]
        f, per = eff_first[p["id"]]
        C.append("  { %s, %s, PHD_%s, %r, %r, %d, %d, %s, %d, %d },\n" % (
            cstr(p["id"]), cstr(nm), p["id"], float(p["baseCost"]), float(p["costMultiplier"]), p["maxLevel"], int(p["excited"]),
            PH_COND.get(p["id"], "PC_NONE"), f, per))
    C.append("};\n")
    for r in D["radiationUpgrades"]:
        nm, fn = RAD_DE[r["id"]]
        C.append("static const char *const RD_%s[] = { %s };\n" % (r["id"], ", ".join(cstr(fn(l + 1)) for l in range(r["maxLevel"]))))
    C.append("const RadDef RADS[NRAD] = {\n")
    for r in D["radiationUpgrades"]:
        nm, _ = RAD_DE[r["id"]]
        C.append("  { %s, %s, RD_%s, %r, %r, %d, %d },\n" % (cstr(r["id"]), cstr(nm), r["id"], float(r["baseCost"]),
                                                          float(r["costMultiplier"]), r["maxLevel"], r["ionizes"]))
    C.append("};\n")
    C.append("const AchDef ACHS[NACH] = {\n")
    for (i, nm, ds, code, arg, n, _) in rows:
        C.append("  { %s, %s, %s, %s, %s, %d, %r },\n" % (cstr(i), cstr(nm), cstr(ds), code, arg, ach_cat(ACH_GROUP[i][0]), float(n)))
    C.append("};\n")
    C.append("const char *const ACH_CAT_NAMES[NACHCAT] = { %s };\n" % ", ".join(cstr(c) for c in ACH_CATS))
    C.append("const QuarkDef QUARKS[NQUARK] = {\n")
    qs = {q["id"]: q for q in D["quarkShop"]}
    for qid, (nm, ds) in QUARK_DE.items():
        q = qs[qid]
        effs = ", ".join(eff_c(e, qid) for e in q["effects"]) or "{ 0 }"
        C.append("  { %s, %s, %s, %d, %d, { %s } },\n" % (cstr(qid), cstr(nm), cstr(ds), q["cost"], len(q["effects"]), effs))
    C.append("};\n")
    PU_DE = {"Weak Boost": "Schwacher Schub", "Double Flux": "Doppelfluss", "Surge": "Woge", "Overload": "Überlast",
             "Critical Mass": "Kritische Masse"}
    C.append("const PowerUpDef POWERUPS[NPOWERUP] = {\n")
    for p in D["powerUps"]:
        C.append("  { %s, %r, %r },\n" % (cstr(PU_DE[p["name"]]), p["duration"] / 1000.0, float(p["multiplier"])))
    C.append("};\n")
    open(out_h, "w").write("".join(H))
    open(out_c, "w").write("".join(C))
    print("tables: %d upgrades in %d families, %d skills, %d photon, %d reactor, %d achievements" % (
        len(ups), len(fams), len(skills), len(D["photonUpgrades"]), len(D["radiationUpgrades"]), len(rows)))


main()
