# Working from a Mac and a Windows PC

The owner works on this repository from a Mac and from a Windows PC, and commits and pushes from both with GitHub Desktop. These rules keep the two checkouts identical. Agents follow them too (see `AGENTS.md`).

## Set up each machine once

- Keep the clone out of iCloud Drive, OneDrive and Dropbox. Sync services make "Name 2" conflict copies and can corrupt `.git`. On the Mac, Desktop and Documents are in iCloud Drive when "Desktop & Documents Folders" is on, so clone into another folder, for example `~/Developer`, or give the clone's folder a name that ends in `.nosync`, which iCloud Drive skips. To leave a synced copy, commit and push its work, make a fresh clone (GitHub Desktop: **File > Clone Repository**) and work only in the new clone; do not move or rename the old copy.
- Install exactly the Unity version named in `ProjectSettings/ProjectVersion.txt`. On Windows, also install the module **Mac Build Support (Mono)**: `Assets/Editor/FrontRoomsCloudBuild.cs` uses `UnityEditor.OSXStandalone`, so the editor scripts do not compile without it. Upgrade Unity on both machines together; the machine that upgrades commits `ProjectVersion.txt` and every file Unity reserialized in one commit (see the Unity version rule under Guards).
- In the clone, run these once, in Git Bash on Windows (GitHub Desktop: **Repository > Open in Git Bash**; if the menu names another shell, select Git Bash under **File > Options > Integrations**) and in Terminal on the Mac. They are stored in the clone's `.git/config`, so GitHub Desktop uses them too:

  ```
  git config core.autocrlf false
  git config core.hooksPath Tools/githooks
  ```

  On Windows, also run `git config core.longpaths true`. On the Mac, `core.precomposeunicode` must stay `true`, which is the default.
- The Python tools need Python 3.9 or newer: `python3` on the Mac, and `py -3` on Windows (install Python from python.org). On Windows, turn off the two **App Installer** aliases `python.exe` and `python3.exe` in Settings > Apps > Advanced app settings > App execution aliases; they print "Python was not found" or open the Microsoft Store. Leave the Python install manager's own aliases on.
- On Windows, give FMOD the banks it reads in the editor. FMOD loads banks in Play mode from `FMOD/FrontRooms/Build/Desktop/`, which only the Mac builds and Git does not track. Without that folder there is no sound in Play mode, and Unity empties the bank lists in `FMODStudioSettings.asset`. Copy the committed banks there, in Git Bash in the repository folder:

  ```
  mkdir -p FMOD/FrontRooms/Build/Desktop
  rm -f FMOD/FrontRooms/Build/Desktop/*.bank
  cp -p Assets/StreamingAssets/FMOD/*.bank FMOD/FrontRooms/Build/Desktop/
  ```

  Run these lines again after every pull that changes `Assets/StreamingAssets/FMOD/`, before you open Unity. A build on Windows copies this folder over `Assets/StreamingAssets/FMOD/`, so an old copy would bring back old banks.

## Every working session

1. Quit Unity and FMOD Studio before you pull, switch branches or discard changes. On Windows, a running Unity locks files and the pull stops halfway; on both machines, Unity reimports files while Git is still changing them.
2. In GitHub Desktop, **Fetch** and **Pull** before you open the project. On Windows, if the pull changed `Assets/StreamingAssets/FMOD/`, copy the banks again (see above).
3. Commit in small steps, one topic per commit. Stage every new or moved asset together with its `.meta` file. Move and rename assets only in Unity's Project window, which moves the `.meta` with them; Finder and Explorer leave it behind. Push right away.
4. Before you move to the other machine, commit and push everything you want to have there. Uncommitted work on one machine, plus edits to the same file on the other, is how unmergeable conflicts start.

## Who edits what

- Scenes, prefabs, materials and other Unity YAML (`.unity`, `.prefab`, `.mat`, `.asset`, `ProjectSettings/`) do not merge well. Edit a given file on one machine at a time, and push before the other machine opens it. If both machines changed it, keep one version and redo the other change by hand.
- Only the Mac builds the following. Windows uses what the Mac committed.
  - FMOD: the FMOD Studio project in `FMOD/FrontRooms/`, its banks, and the bank copies in `Assets/StreamingAssets/FMOD/` (see [AUDIO_CONTRACT.md](AUDIO_CONTRACT.md)). On Windows, never run FMOD's setup wizard or build banks. Discard, do not commit, any change Unity on Windows makes to `Assets/StreamingAssets/FMOD/`, `FMODStudioSettings.asset` or `FMODStudioCache.asset`.
  - The Metal plug-in in `Assets/Plugins/macOS/`, built from `NativePlugin/`.
  - macOS and iOS builds, and the subset fonts that `Tools/localization/subset_fonts.py` makes.
- The generators in `Tools/lookdev/` and `Tools/Blender/` that write Unity assets give each new asset a random GUID unless its `.meta` already exists (`git grep -l uuid4 -- Tools` lists them). Run a generator on one machine only, and push its output before the other machine runs it.

## Never commit

- Anything `.gitignore` excludes: `Library/`, `Temp/`, `Logs/`, `UserSettings/`, builds, caches and local profiles. GitHub Desktop does not list new files that `.gitignore` excludes. A file Git already tracks stays listed when it changes, even if `.gitignore` matches it (old caches and backups; the validator warns about them): discard those changes. To remove such a file from Git, run `git rm --cached -- "<file>"` in Git Bash (the file stays on disk) and commit. If GitHub Desktop lists other generated files, add a rule to `.gitignore` instead of committing them.
- iCloud or Finder conflict copies (`Name 2.cs`), Unity crash-recovery scenes (`Assets/_Recovery/`), Python caches, `.claude/settings.local.json`, `.env` files and editor workspace files.
- Files of 50 MiB or more (GitHub refuses files over 100 MiB), credentials, local machine paths, personal names, and third-party media or licensed audio (see `AGENTS.md`).
- An asset without its `.meta`, a `.meta` without its asset, or a changed `guid:` line in an existing `.meta`. Each of these leaves the asset with a GUID the rest of the project does not use (Unity generates a new `.meta` on the other machine, or the commit itself changes it), which breaks every reference to the asset: missing scripts, pink materials, empty slots.

## Guards

- `.gitattributes` stores and checks out text with LF line endings on both machines (CRLF only for `.bat` and `.cmd`), marks binary file types, and keeps signed macOS plug-in bundles byte for byte. `.editorconfig` tells editors to write UTF-8 with LF, and PowerShell scripts (`.ps1`, `.psm1`) with a UTF-8 BOM, which Windows PowerShell 5.1 needs to read non-ASCII text. Unity creates new scripts with LF (`ProjectSettings/EditorSettings.asset`).
- `Tools/githooks/pre-commit` runs on every commit, in GitHub Desktop too, once `core.hooksPath` is set. It checks what the commit changes, against everything else in the commit. It refuses a commit that:
  - adds a file of 95 MiB or more (it warns from 50 MiB);
  - adds a name Windows cannot check out (`<>:"|?*\`, a control character, a trailing dot or space, or a reserved name such as `CON`, `aux.txt` or `COM1`), or a path longer than 200 characters;
  - adds a name that differs from a tracked one only in upper or lower case (the hook compares the letters A to Z; CI compares all letters);
  - adds an iCloud or Finder conflict copy such as `Name 2.cs` (Unity's own numbered copies `Name 1`, `Name 2` in `Assets/` are fine);
  - adds an asset in `Assets/` without its `.meta` or a `.meta` without its asset (a folder `.meta` alone is fine), deletes a `.meta` while its asset stays, or deletes an asset while its `.meta` stays;
  - changes the GUID in a committed `.meta`, gives two `.meta` files the same GUID, or moves an asset without its `.meta`;
  - adds a text file saved as UTF-16, or one that starts with a UTF-8 BOM (except `.ps1`, `.psm1` and the FMOD package in `Assets/Plugins/FMOD/`);
  - adds a file that `.gitignore` excludes (with `git add -f`), or changes a tracked file that `.gitignore` excludes;
  - empties the bank lists in `FMODStudioSettings.asset`, or deletes a bank those lists load;
  - changes the Unity version in `ProjectSettings/ProjectVersion.txt`. For a planned upgrade of both machines, commit in Git Bash or Terminal with `UNITY_VERSION_CHANGE=1 git commit -m "Upgrade Unity to <version>"`; in PowerShell, run `$env:UNITY_VERSION_CHANGE=1`, then `git commit -m "Upgrade Unity to <version>"`, then `Remove-Item Env:UNITY_VERSION_CHANGE`.

  It marks new `.sh` files and hooks executable for the Mac when GitHub Desktop commits them (a terminal `git commit` without file names and without `-a` works the same way). It does not check merge commits. When it refuses, its message lists each file and the fix, and nothing is committed. If GitHub Desktop offers **Ignore and Continue**, choose **Abort** instead, fix the files and commit again.

  To skip it once, use `git commit --no-verify` in a terminal, or check **Bypass Commit hooks** in the commit options of GitHub Desktop's commit box; that box stays checked for the repository until you clear it, so clear it after that commit. To turn the hook off, run `git config --unset core.hooksPath`. After changing the hook, run `bash Tools/githooks/test_pre_commit.sh`.
- CI (`.github/workflows/cross-platform.yml`) runs `Tools/validate_cross_platform.py` and the hook tests on macOS, Windows and Linux for every push and pull request, and runs the validator again with the Mac's own `/usr/bin/python3`. It also fails when a pushed commit changes the GUID of an existing `.meta`. Before a large commit, run the validator locally:

  ```
  python3 Tools/validate_cross_platform.py --preserve-vendor-line-endings
  ```

  On Windows, run `py -3 Tools/validate_cross_platform.py --preserve-vendor-line-endings` in Git Bash, from the repository folder. Errors fail the check. Warnings list known leftovers to clean up.

## Agents

- Agents never commit or push; only the owner does (`AGENTS.md`). Agents leave their changes for the owner to review.
- Agents keep worktrees, backups and scratch files out of the tracked tree: in `.claude/worktrees/`, which is ignored, or outside the repository folder.
- Agents create every new asset together with its `.meta`, and move or rename an asset together with its `.meta`.
- On Windows, agents write repository files as UTF-8 without BOM, with LF (`.ps1` and `.psm1` with BOM, as `.editorconfig` says). In Windows PowerShell 5.1, `>` and `Out-File` write UTF-16, `-Encoding utf8` adds a BOM, and `Set-Content` uses the ANSI code page; all of them end lines with CRLF. Use an editor that follows `.editorconfig`; Python with `open(path, "w", encoding="utf-8", newline="\n")` (a plain `open(path, "w")` writes CRLF on Windows); or `[IO.File]::WriteAllText((Join-Path $PWD "relative/path"), ($text -replace "\r\n", [string][char]10), [Text.UTF8Encoding]::new($false))`. Always pass a full path: .NET resolves a relative path against the folder PowerShell started in, not the current location.

## When something goes wrong

- **The validator reports "CRLF/CR only in this working copy", or GitHub Desktop lists `Info.plist` or `CodeResources` inside a `.bundle` folder as changed on every line.** These working copies still have CRLF line endings from before the LF rules, or a Windows program wrote CRLF, while Git stores LF. Quit Unity, then run in Git Bash, from the repository folder (on the Mac, `python3` instead of `py -3`):

  ```
  py -3 Tools/validate_cross_platform.py --preserve-vendor-line-endings --fix-line-endings
  ```

  It rewrites those files with LF and keeps your edits. It does not touch files inside `.bundle` folders: in GitHub Desktop, right-click those and choose **Discard changes**. Never commit them; CRLF breaks the bundle's code signature on the Mac.
- **A pull on Windows stops with "unable to unlink" or "Permission denied".** Unity, an IDE or Explorer has the file open. Close it. The stopped pull has already written part of the new files, and GitHub Desktop lists them as changes; pulling again now fails with "Your local changes ... would be overwritten". If you had no uncommitted work of your own, choose **Branch > Discard all changes**, then pull again. Otherwise discard only the listed files you did not edit. Do not commit or stash the pull's leftovers.
- **Missing scripts or pink materials after a pull.** Read the Console first: a shader error means that shader does not compile for this machine's graphics API (Direct3D on Windows, Metal on the Mac). Otherwise a `.meta` was not committed, or its GUID changed. Quit Unity and run `git log --oneline -- "<asset>.meta"` in Git Bash. If it lists commits, run `git restore --source=<last good commit> -- "<asset>.meta"` and commit the file. If it lists none, the `.meta` was never committed: commit it on the machine that created the asset, and here discard the `.meta` Unity generated before you pull. Do not let Unity generate a new one.
- **No FMOD sound in Play mode on Windows, or GitHub Desktop lists `FMODStudioSettings.asset` with empty bank lists.** `FMOD/FrontRooms/Build/Desktop/` is missing or old. Discard the change to the settings file, quit Unity, and copy the banks again (see "Set up each machine once").
- **The pre-commit hook refuses a commit.** Fix each listed file as its message says, then commit again.
- **The validator reports a script that is not executable.** In Git Bash, in the repository folder, run `git update-index --chmod=+x -- "<file>"` and then `git commit -m "Make <file> executable"`, and push with GitHub Desktop. GitHub Desktop on Windows restages files from disk before it commits, and Windows cannot store the executable bit on disk, so Desktop drops a change that only sets the bit.
