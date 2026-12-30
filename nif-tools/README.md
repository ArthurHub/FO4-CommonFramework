# nif-tools

Python utilities for working with Fallout 4 VR NIF meshes.

## Inspect a NIF mesh with `nif_to_json.py`

Run these commands from `nif-tools/`. By default the tool writes JSON beside the input mesh.

```
python nif_to_json.py path/to/mesh.nif            # -> mesh.nif.json
python nif_to_json.py path/to/mesh.nif --stdout --geometry   # include vert/tri/uv arrays
python nif_to_json.py path/to/dir -r              # batch a directory
```

The first run downloads the GPL-3.0 [PyNifly runtime](https://github.com/BadDogSkyrim/PyNifly) into the
Git-ignored `.pynifly/` folder. Use `--refresh-runtime` to update the local copy.
