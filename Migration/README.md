# FrontRooms migration workspace

This directory is the migration-side source of truth that can be maintained
before the Unreal Editor is installed.

## Current artifacts

- `exports/frontrooms_contract.json` is generated from the committed Unity
  source by `Tools/UnrealMigration/export_contract.py`.
- `contract.schema.json` describes the stable top-level shape consumed by the
  future Unreal DataAsset importer.
- `UnrealCore/` contains engine-independent C++ contracts that can be checked
  against the Python reference before they are wrapped in UE types.
- `UnrealCore/Goldens/<Unity commit>/` holds what Unity's own code gives for
  the rules of that revision: maps, floors, the Relay's pace, lamps, arrows,
  traces and records.

The C++ checks run without Unity or UE, on Windows and on a Mac:

```bash
python3 Tools/UnrealMigration/run_core_tests.py          # all of them
python3 Tools/UnrealMigration/run_core_tests.py goldens  # the rules against Unity
```

The generated contract keeps repository-relative paths and source hashes. It
records the authored profile/modules, map units, validation seeds, FMOD event
and parameter names, and the current asset inventory. It is deliberately not a
rendered level: FrontRooms creates its world at runtime, so importing a scene
would lose the gameplay contract.
