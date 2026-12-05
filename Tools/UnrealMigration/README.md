# FrontRooms Unreal migration tools

## Pin the Unity inputs

Run the pilot exporter from a Git checkout that contains the source commit.
Resolve the desired revision once, normally from the fetched `origin/main`.
The exporter reads Git blobs at that commit, so local Unity edits and generated
files cannot enter an acceptance run. Use a new output directory outside the
source checkout.

```bash
python3 Tools/UnrealMigration/export_phone_cradle_pilot.py \
  --revision 9b379c0ccb503577a7a17cff5ae5de97864c8d98 \
  --output ../frontrooms-phone-cradle-input
```

The pilot contains the FBX and JSON, their Unity `.meta` files and
`phone_cradle_manifest.json`. The manifest records the source commit, Unity
Editor version, source hashes, bounds, anchors, collision policy and LOD
distances. Keep the manifest beside the original relative asset paths when
moving the inputs to Windows.

If Unity advances during a test, keep that test's source commit and results
together. Export the newer revision into a new directory. An equal `files` map
and `unityVersion` indicate identical pilot inputs. Run again if they differ,
or if the Unreal importer, project settings or verification tool changed. Use
a clean Windows checkout of the intended Unreal implementation. If applying
an uncommitted integration patch, record the patch hash alongside the checkout
commit.

## Windows geometry acceptance

Use UE 5.8 and its Win64 C++ toolchain. Apply the integration to a dedicated
Windows checkout. Start PowerShell in that checkout and run:

```powershell
powershell.exe -NoProfile -File .\Tools\UnrealMigration\run_phone_cradle_pilot.ps1 `
  -InputBundle 'C:\path\to\PhoneCradle' -RepeatImport
```

To export on Windows, use `-UnityRevision <commit>` instead of
`-InputBundle`. Pass `-SourceRepository <checkout>` when the Unity source is
in a separate clone. Pass `-UnrealEditorCmd <path>` for a custom UE install.

The runner verifies the input hashes, builds the Win64 Editor target, imports
the FBX into an isolated package, applies the JSON, then reopens the saved
mesh in a new Unreal Editor process. Check the report and stage logs under
`Migration/Unreal/Saved/PhoneCradlePilot/`. Acceptance covers mesh bounds,
seven runtime sockets, the seat frame, nonblocking collision and reimport.
Keep the report with the Unity SHA and implementation used for the run.

## Portable checks

```bash
python3 -B -m unittest \
  Tools/UnrealMigration/test_map_hash_reference.py \
  Tools/UnrealMigration/test_sync_unity_unreal.py \
  Tools/UnrealMigration/test_export_phone_cradle_pilot.py
```

`export_contract.py` and `export_kit_manifest.py` still provide whole-project
JSON exports. Their historical saved exports and fixture counts predate the
current Unity tree. The pilot covers one mesh and its explicit sidecar
contract. Expand coverage to phone interactions and audio after the relevant
Unity scripts and FMOD banks are available together at a source commit.
