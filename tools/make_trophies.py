"""Pack de trophées de la Vita (build/trophies/TROPHY.TRP), pour le plugin NoTrpDrm.

Usage : python tools/make_trophies.py   (demande Pillow ; télécharge le guide et ses 51 icônes la première fois)

Noms, textes et icônes viennent du guide de RetroAchievements pour le jeu (10155). Ils appartiennent à leurs auteurs et ne
sont pas dans Git, voir les crédits du README. trophies/fr.json, à écrire soi-même, donne
{"70533": [titre, description], ...} en français ; sans lui, tout reste en anglais.
Le trophée n est le succès 70533 + n, comme dans recomp/achievements.hpp, qui porte les conditions.
Méthode et format du conteneur : portage de Reigns pour Vita, du même auteur.
"""
import hashlib
import io
import json
import re
import struct
import urllib.request
from pathlib import Path
from xml.sax.saxutils import escape

from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "build/trophies"
COMM_ID = "SNAP00002_00"
GUIDE = "https://raw.githubusercontent.com/wiki/RetroAchievements/guides/Pokemon-Snap-(Nintendo-64).md"
BADGE = "https://media.retroachievements.org/Badge/{}.png"
FIRST, COUNT = 70533, 51
# Le guide ne donne pas les points : grades choisis ici. Argent : belles photos et défis. Or : Mew et son parcours.
SILVER = {*range(70565, 70575), *range(70577, 70583)}
GOLD = {70575, 70583}
# Le guide met deux fois le numéro 70541.
NUMBER_BY_NAME = {"Over the Volcano": 70542}


def fetch(url, path):
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        request = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
        path.write_bytes(urllib.request.urlopen(request, timeout=30).read())
    return path


def load():
    """Par numéro croissant : (numéro, nom, texte anglais, icône)."""
    guide = fetch(GUIDE, OUT / "src/guide.md").read_text(encoding="utf-8").split("## 4) Achievements")[1]
    found = {}
    for badge, name, number, text in re.findall(r"/Badge/(\d+)\.png\) (.*?)\]\(\S+?/(\d+)\)\s+_(.*?)_\s*\n", guide):
        found[NUMBER_BY_NAME.get(name, int(number))] = (name, text, badge)
    assert sorted(found) == list(range(FIRST, FIRST + COUNT)), "le guide a changé"
    return [(n, *found[n]) for n in sorted(found)]


def sfm(trophies, texts):
    """TROPCONF.SFM (texts None : réglages seuls) ou TROP(_nn).SFM (avec les textes)."""
    out = [f"<!--Sce-Np-Trophy-Signature: {'x' * 320}-->",
           '<trophyconf version="1.1" platform="psp2" policy="large">',
           f" <npcommid>{COMM_ID}</npcommid>",
           " <trophyset-version>01.01</trophyset-version>",  # à augmenter pour que la console reprenne les textes
           ' <parental-level license-area="default">0</parental-level>']
    if texts is not None:
        out += [" <title-name>Pokémon Snap</title-name>", " <title-detail>Pokémon Snap</title-detail>"]
    for i, (number, name, text, _) in enumerate(trophies):
        grade = "G" if number in GOLD else "S" if number in SILVER else "B"
        attributes = f'id="{i:03d}" hidden="no" ttype="{grade}" pid="-1"'
        if texts is None:
            out.append(f" <trophy {attributes}/>")
            continue
        name, text = texts.get(str(number), (name, text))
        out += [f" <trophy {attributes}>", f"  <name>{escape(name)}</name>",
                f"  <detail>{escape(text)}</detail>", " </trophy>"]
    return "\n".join(out + ["</trophyconf>\n"]).encode("utf-8")


def png8(img):
    """PNG 8 bits à palette, comme les packs que la console accepte."""
    buffer = io.BytesIO()
    img.convert("RGBA").quantize(256, method=Image.Quantize.FASTOCTREE).save(buffer, format="PNG", optimize=True)
    return buffer.getvalue()


def build_trp(files):
    table_end = 0x40 + 0x40 * len(files)
    table, data = bytearray(), bytearray()
    for name, blob in files:
        table += struct.pack(">32sQQ16x", name.encode("ascii"), table_end + len(data), len(blob))
        data += blob + b"\0" * (-len(blob) % 16)
    out = bytearray(struct.pack(">4sIQII40x", b"\xdc\xa2\x4d\x00", 2, table_end + len(data), len(files), 0x40) + table + data)
    out[0x1C:0x30] = hashlib.sha1(out).digest()  # vérifié par la console, même avec NoTrpDrm
    return bytes(out)


def check(trp):
    """Relit le pack comme la console : somme, table, images."""
    magic, version, size, count, _ = struct.unpack_from(">4sIQII", trp)
    blank = bytearray(trp)
    blank[0x1C:0x30] = bytes(20)
    assert (magic, version, size) == (b"\xdc\xa2\x4d\x00", 2, len(trp)) and hashlib.sha1(blank).digest() == trp[0x1C:0x30]
    names = set()
    for i in range(count):
        name, at, length = struct.unpack_from(">32sQQ", trp, 0x40 + 0x40 * i)
        name = name.rstrip(b"\0").decode()
        names.add(name)
        blob = trp[at:at + length]
        if name.endswith(".PNG"):
            assert Image.open(io.BytesIO(blob)).size == ((320, 176) if name == "ICON0.PNG" else (240, 240)), name
        else:
            assert blob.count(b"<trophy ") == COUNT, name
    assert {f"TROP{i:03d}.PNG" for i in range(COUNT)} | {"TROPCONF.SFM", "TROP.SFM", "ICON0.PNG"} <= names


def main():
    trophies = load()
    french = ROOT / "trophies/fr.json"
    french = json.loads(french.read_text(encoding="utf-8")) if french.exists() else {}
    # TROP_nn : nn est la langue de la console (SceSystemParamLang).
    files = [("TROPCONF.SFM", sfm(trophies, None)), ("TROP.SFM", sfm(trophies, {})), ("TROP_01.SFM", sfm(trophies, {})),
             ("TROP_02.SFM", sfm(trophies, french)), ("TROP_18.SFM", sfm(trophies, {}))]
    picture = ROOT / "build/art/livearea/contents/bg.png"  # votre fond, s'il y en a un
    banner = Image.open(picture).convert("RGB") if picture.exists() else Image.new("RGB", (320, 176), (200, 30, 30))
    files.append(("ICON0.PNG", png8(ImageOps.fit(banner, (320, 176), Image.LANCZOS))))
    sheet = Image.new("RGB", (9 * 122, 6 * 122), (40, 40, 40))
    for i, (_, _, _, badge) in enumerate(trophies):
        icon = Image.open(fetch(BADGE.format(badge), OUT / f"src/{badge}.png")).convert("RGB").resize((240, 240), Image.LANCZOS)
        files.append((f"TROP{i:03d}.PNG", png8(icon)))
        sheet.paste(icon.resize((118, 118), Image.LANCZOS), (i % 9 * 122 + 2, i // 9 * 122 + 2))
    trp = build_trp(files)
    check(trp)
    (OUT / "TROPHY.TRP").write_bytes(trp)
    sheet.save(OUT / "sheet.png")
    print(f"{OUT / 'TROPHY.TRP'} : {len(trophies)} trophées, {len(files)} fichiers, {len(trp)} octets")


if __name__ == "__main__":
    main()
