"""Packages sm64coopelago/ into sm64coopelago.apworld."""
import json
import pathlib
import zipfile

root = pathlib.Path(__file__).resolve().parent
world = root / "sm64coopelago"
output = root / "sm64coopelago.apworld"

with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as apworld:
    for path in sorted(world.rglob("*")):
        if path.is_dir() or "__pycache__" in path.parts:
            continue
        name = path.relative_to(root).as_posix()
        if path == world / "archipelago.json":
            # container version fields Archipelago expects in packaged worlds
            manifest = json.loads(path.read_text(encoding="utf-8"))
            manifest.update(version=7, compatible_version=7)
            apworld.writestr(name, json.dumps(manifest))
        else:
            apworld.write(path, name)

print(output)
