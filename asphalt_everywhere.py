"""Build and install the Asphalt Everywhere override for SHADDER v10."""

import argparse
from copy import deepcopy
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

MATERIALS = "data/materials/materials.meta"
TYRES = "data/vehicles/handling/tyredata.meta"
FIELDS = (
    "handlingGroup", "tyreProfile", "friction", "rollingFriction",
    "deepSurfaceViscosityType",
)
FILTERS = {
    "TERRAIN", "DEFORMABLE_TERRAIN", "DYNAMIC_POM_TERRAIN",
    "TRACK", "PATH", "ROAD",
}
EXCEPTIONS = {"ROAD_OIL", "DEFORM_QUICKSAND", "DEFORM_TAR_PIT"}
ARCHIVE = Path("rpf/common.rpf")
LOADER = Path("vicerpf_mods.dll")
DISABLED_LOADER = Path("vicerpf_mods.dll.disabled")
RECEIPT = Path(".asphalt-everywhere.json")


def parse(payload):
    parser = ET.XMLParser(target=ET.TreeBuilder(insert_comments=True))
    return ET.fromstring(payload, parser=parser)


def copy_field(item, name, source):
    node = deepcopy(source)
    node.tag = name
    old = item.find(name)
    if old is None:
        item.append(node)
    else:
        index = list(item).index(old)
        item.remove(old)
        item.insert(index, node)


def patch_materials(payload):
    root = parse(payload)
    items = root.find("materials")
    tarmac = items.find("Item[name='ROAD_TARMAC']")
    changed = set()
    for item in items.findall("Item"):
        name = item.findtext("name")
        if item.findtext("filter") not in FILTERS or name in EXCEPTIONS:
            continue
        if not item.findtext("tyreProfile", "").lower().startswith("offroad"):
            continue
        for field in FIELDS:
            copy_field(item, field, tarmac.find(field))
        flags = item.find("flags")
        if flags is not None:
            tokens = [token for token in (flags.text or "").split()
                      if token != "MTLFLAG_LOOSE"]
            flags.text = " ".join(dict.fromkeys(tokens + ["MTLFLAG_ROAD", "MTLFLAG_HEATS_TYRE"]))
        changed.add(name)
    expected = {"TERRAIN_DIRT_LOOSE", "DEFORM_SAND_DRY", "TRACK_MUD_SOFT"}
    if len(changed) != 127 or not expected <= changed:
        raise ValueError(f"Unexpected material table ({len(changed)} surfaces selected)")
    return root


def patch_tyres(payload):
    root = parse(payload)
    count = 0
    for item in root[0].findall("Item"):
        if not re.fullmatch(r"(?:AllTerrain[123]|Average|Track[123])[A-D]", item.get("key", "")):
            continue
        for suffix in ("Performance", "Penalties"):
            copy_field(item, "offRoad" + suffix, item.find("road" + suffix))
        count += 1
    if count != 28:
        raise ValueError(f"Unexpected tyre table ({count} profiles selected)")
    return root


def build(game, tool, temp):
    source = game / "common.rpf"
    exe = game / "game_scarlett_master.exe"

    def run(*args):
        return subprocess.check_output([tool, "--exe", exe, *args])

    patches = temp / "patches"
    output = temp / "common.rpf"
    for relative, edit in ((MATERIALS, patch_materials), (TYRES, patch_tyres)):
        root = edit(run("cat", f"{source}/{relative}"))
        target = patches / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(ET.tostring(root, encoding="utf-8", xml_declaration=True))
    run("repack", source, patches, "-o", output)
    for relative in (MATERIALS, TYRES):
        if run("cat", f"{output}/{relative}") != (patches / relative).read_bytes():
            raise ValueError(f"Archive read-back failed for {relative}")
    print(run("verify", "--data", output).decode(errors="replace").strip())
    return output


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def install(game, tool, mods):
    loader = tool.with_name(LOADER.name)
    if not loader.is_file() or not tool.is_file():
        raise ValueError("Select vicerpf.exe from the extracted Windows x64 release")
    for relative in (ARCHIVE, LOADER, DISABLED_LOADER, RECEIPT):
        if (mods / relative).exists():
            raise ValueError(f"File already exists: {mods / relative}")
    with tempfile.TemporaryDirectory(prefix="asphalt-", dir=mods) as work:
        temp = Path(work)
        archive = build(game, tool, temp)
        receipt = temp / RECEIPT
        receipt.write_text(json.dumps({ARCHIVE.as_posix(): digest(archive),
                                       LOADER.as_posix(): digest(loader)}, indent=2),
                           encoding="utf-8")
        staged_loader = temp / LOADER
        shutil.copyfile(loader, staged_loader)
        (mods / ARCHIVE.parent).mkdir(exist_ok=True)
        moved = []
        try:
            # On Windows rename fails if the destination appeared during the build.
            for src, relative in ((archive, ARCHIVE), (staged_loader, LOADER), (receipt, RECEIPT)):
                src.rename(mods / relative)
                moved.append((src, relative))
        except OSError:
            for src, relative in reversed(moved):
                (mods / relative).rename(src)
            raise
    print(f"Installed Asphalt Everywhere in {mods}")


def remove(mods):
    receipt = mods / RECEIPT
    other_archives = [path for path in (mods / ARCHIVE.parent).rglob("*")
                      if path.is_file() and path != mods / ARCHIVE]
    if other_archives:
        raise ValueError("Other archive overrides use the ViceRPF loader. Move them out first.")
    hashes = json.loads(receipt.read_text(encoding="utf-8"))
    copies = [name for name in (LOADER, DISABLED_LOADER) if (mods / name).is_file()]
    if len(copies) != 1:
        raise ValueError("Expected one enabled or disabled ViceRPF loader")
    installed_loader = copies[0]
    for relative, original in ((ARCHIVE, ARCHIVE), (installed_loader, LOADER)):
        if digest(mods / relative) != hashes.get(original.as_posix()):
            raise ValueError(f"Installed file changed: {mods / relative}")
    with tempfile.TemporaryDirectory(prefix="asphalt-remove-", dir=mods) as work:
        moved = []
        try:
            for relative in (installed_loader, ARCHIVE, RECEIPT):
                (mods / relative).rename(Path(work) / relative.name)
                moved.append(relative)
        except OSError:
            for relative in reversed(moved):
                (Path(work) / relative.name).rename(mods / relative)
            raise
    print(f"Removed Asphalt Everywhere from {mods}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("install", "remove"))
    parser.add_argument("--shadder", required=True, type=Path, help="SHADDER folder")
    parser.add_argument("--game", type=Path, help="Unpacked game folder")
    parser.add_argument("--vicerpf", type=Path, help="Path to vicerpf.exe")
    args = parser.parse_args()
    if sys.platform != "win32":
        parser.error("This installer runs on Windows")
    mods = args.shadder.resolve() / "engine" / "mods"
    if not mods.parent.joinpath("shadder-v10-engine.exe").is_file() or not mods.is_dir():
        parser.error("Select the SHADDER v10 folder containing the engine folder")
    try:
        if args.action == "remove":
            remove(mods)
        else:
            if args.game is None or args.vicerpf is None:
                parser.error("install requires --game and --vicerpf")
            install(args.game.resolve(), args.vicerpf.resolve(), mods)
    except (OSError, ValueError, AttributeError, KeyError, ET.ParseError,
            subprocess.CalledProcessError) as error:
        parser.exit(1, f"Asphalt Everywhere: {error}\n")


if __name__ == "__main__":
    main()
