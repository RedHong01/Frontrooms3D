#!/usr/bin/env python3
"""Validate repository invariants that differ between macOS and Windows.

The check uses only Git and the Python standard library (Python 3.8 or
newer), so it runs before Unity is installed and on every supported desktop
OS.  It checks tracked paths, text encoding and line endings, JSON and Python
syntax, case-sensitive path references, Unity .meta pairing and GUIDs, the
FMOD bank lists, script executable bits, and file sizes against GitHub's
limits.  Errors fail the check; warnings are printed and do not.
``--fix-line-endings`` rewrites CR and CRLF line endings in tracked text files
to LF and changes nothing else in them, so uncommitted edits survive it.
"""

from __future__ import annotations

import argparse
import ast
import json
import re
import subprocess
import sys
import unicodedata
import warnings as pywarnings
from pathlib import Path


TEXT_SUFFIXES = {
    ".asmdef", ".asmref", ".asset", ".anim", ".c", ".cginc", ".compute",
    ".cpp", ".cs", ".csv", ".diff", ".fspro", ".h", ".hlsl", ".hpp", ".html",
    ".inputactions", ".js", ".json", ".m", ".mat", ".md", ".meta", ".metal",
    ".mjs", ".mm", ".patch", ".playable", ".po", ".prefab", ".ps1", ".psm1",
    ".py", ".shader", ".sh", ".svg", ".swift", ".ts", ".tsv", ".txt",
    ".unity", ".uss", ".uxml", ".xml", ".yml", ".yaml",
}
TEXT_NAMES = {".editorconfig", ".gitattributes", ".gitignore"}
# Windows PowerShell 5.1 reads a script without a byte order mark as ANSI.
BOM_SUFFIXES = {".ps1", ".psm1"}
UTF8_BOM = b"\xef\xbb\xbf"
MIB = 1024 * 1024
# GitHub rejects a push that contains a file over 100 MiB and warns above 50 MiB.
BLOB_ERROR_BYTES = 95 * MIB
BLOB_WARNING_BYTES = 50 * MIB
# The oldest Python that runs the repository tools: python3 from the macOS
# Command Line Tools.
PYTHON_FLOOR = (3, 9)
REFERENCE_ROOTS = (
    "Assets", "Packages", "ProjectSettings", "Migration", "Tools",
    "Documentation", "Docs", "NativePlugin", "AudioSource", "Verification",
)
# Names Git for Windows refuses to check out, with or without an extension.
WINDOWS_RESERVED = {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"}
WINDOWS_RESERVED.update(f"COM{i}" for i in range(1, 10))
WINDOWS_RESERVED.update(f"LPT{i}" for i in range(1, 10))
# A clone in C:\Users\<name>\Documents\GitHub\ leaves about 210 characters
# below the Windows path limit of 260.
MAX_PATH_CHARS = 200
FMOD_SETTINGS = "Assets/Plugins/FMOD/Resources/FMODStudioSettings.asset"
FMOD_BANK_DIR = "Assets/StreamingAssets/FMOD"
REFERENCE_RE = re.compile(
    r"(?P<quote>[\"'])(?P<path>(?:"
    + "|".join(REFERENCE_ROOTS)
    + r")(?:/[A-Za-z0-9_ .()+@\-]+)+)(?P=quote)"
)
GUID_RE = re.compile(r"^guid:\s*([0-9a-fA-F]{32})\s*$", re.MULTILINE)
FOLDER_ASSET_RE = re.compile(r"^folderAsset:\s*yes\s*$", re.MULTILINE)
# iCloud Drive and Finder name a conflicting copy "Name 2.ext", "Name 3.ext", ...
CONFLICT_COPY_RE = re.compile(r"^(?P<stem>.+) (?:[2-9]|[1-9][0-9]+)(?P<ext>\.[^.]*)?$")
EXAMPLES = 8


def git(root: Path, *args: str, data: bytes | None = None) -> bytes:
    result = subprocess.run(
        ["git", "-C", str(root), *args],
        input=data,
        check=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    return result.stdout


def decode_path(raw: bytes) -> str:
    """Git paths are bytes; a name that is not UTF-8 keeps its bytes as
    surrogates, and check_paths reports it."""
    return raw.decode("utf-8", "surrogateescape")


def encode_path(rel: str) -> bytes:
    return rel.encode("utf-8", "surrogateescape")


def tracked_paths(root: Path) -> list[str]:
    # A path appears once per stage while a merge conflict is open.
    paths = (decode_path(p) for p in git(root, "ls-files", "-z").split(b"\0") if p)
    return list(dict.fromkeys(paths))


def index_entries(root: Path, *pathspec: str) -> dict[str, tuple[str, str]]:
    """Map each stage-0 index path to (mode, blob id)."""
    entries: dict[str, tuple[str, str]] = {}
    args = ["ls-files", "-s", "-z"]
    if pathspec:
        args += ["--", *pathspec]
    for record in git(root, *args).split(b"\0"):
        if not record:
            continue
        info, path = record.split(b"\t", 1)
        mode, blob, stage = info.decode("ascii").split()
        if stage == "0":
            entries[decode_path(path)] = (mode, blob)
    return entries


def read_blobs(root: Path, blobs: list[str]) -> dict[str, bytes]:
    """Read many Git objects with one ``git cat-file --batch`` process."""
    unique = list(dict.fromkeys(blobs))
    if not unique:
        return {}
    out = git(root, "cat-file", "--batch", data="".join(b + "\n" for b in unique).encode("ascii"))
    contents: dict[str, bytes] = {}
    pos = 0
    for blob in unique:
        end = out.index(b"\n", pos)
        header = out[pos:end].split()
        pos = end + 1
        if len(header) != 3:
            continue
        size = int(header[2])
        contents[blob] = out[pos:pos + size]
        pos += size + 1
    return contents


def norm_path(value: str) -> str:
    return unicodedata.normalize("NFC", value.replace("\\", "/")).casefold()


def is_text_path(path: str) -> bool:
    p = Path(path)
    return p.name in TEXT_NAMES or p.suffix.casefold() in TEXT_SUFFIXES


def attribute_binary_paths(root: Path, paths: list[str]) -> set[str]:
    """Paths whose .gitattributes switch text conversion off (binary, -text)."""
    if not paths:
        return set()
    out = git(root, "check-attr", "-z", "--stdin", "text", data=b"".join(encode_path(p) + b"\0" for p in paths))
    fields = out.split(b"\0")
    return {
        decode_path(fields[i])
        for i in range(0, len(fields) - 2, 3)
        if fields[i + 2] == b"unset"
    }


def read_text_bytes(root: Path, rel: str) -> tuple[bytes | None, str | None]:
    data = (root / rel).read_bytes()
    if b"\0" in data:
        return None, None
    try:
        return data, data.decode("utf-8-sig")
    except UnicodeDecodeError as exc:
        return data, f"invalid UTF-8 at byte {exc.start}"


def check_paths(paths: list[str]) -> list[str]:
    issues: list[str] = []
    # Fold every file path and every folder prefix: "Assets/Foo/a.cs" and
    # "Assets/foo/b.cs" land in one folder on Windows and macOS.
    folded: dict[str, set[str]] = {}
    for rel in paths:
        parts = rel.split("/")
        for end in range(1, len(parts) + 1):
            prefix = "/".join(parts[:end])
            folded.setdefault(norm_path(prefix), set()).add(prefix)
        if any("\udc80" <= ch <= "\udcff" for ch in rel):
            issues.append(f"path is not valid UTF-8, so Windows and macOS cannot check it out: {ascii(rel)}")
            continue
        if unicodedata.normalize("NFC", rel) != rel:
            issues.append(f"path is not NFC Unicode (set core.precomposeunicode=true on the Mac and add it again): {rel}")
        for component in rel.split("/"):
            # "CON", "con.txt" and "CON .txt" are all reserved, like Git for Windows checks.
            base = component.split(".", 1)[0].rstrip(" ").upper()
            if any(ord(ch) < 32 for ch in component):
                issues.append(f"control character in path: {rel}")
            if any(ch in '<>:"\\|?*' for ch in component):
                issues.append(f"Windows-illegal character in path: {rel}")
            if component.endswith((" ", ".")):
                issues.append(f"Windows-illegal trailing space/dot in path: {rel}")
            if base in WINDOWS_RESERVED:
                issues.append(f"Windows-reserved filename in path: {rel}")
        if len(rel) > MAX_PATH_CHARS:
            issues.append(
                f"path is over {MAX_PATH_CHARS} characters; Windows tools fail above 260 including the clone folder: {rel}"
            )
    for values in folded.values():
        if len(values) > 1:
            issues.append("case/Unicode collision: " + " | ".join(sorted(values)))
    return issues


def vendor_path(rel: str) -> bool:
    """The FMOD for Unity package keeps its upstream bytes (CRLF, BOM)."""
    return rel == "Assets/Plugins/FMOD.meta" or rel.startswith("Assets/Plugins/FMOD/")


def vendor_line_ending_path(rel: str) -> bool:
    return vendor_path(rel) or (
        rel.startswith("Assets/Fonts/Period1990/") and Path(rel).name in {"OFL.txt", "GUST-FONT-LICENSE.txt"}
    )


def index_line_endings(root: Path, paths: list[str]) -> dict[str, str]:
    """Map paths to the line endings of their committed blob (lf, crlf, mixed)."""
    result: dict[str, str] = {}
    for start in range(0, len(paths), 100):
        chunk = paths[start:start + 100]
        out = git(root, "--literal-pathspecs", "ls-files", "--eol", "-z", "--", *chunk)
        for record in out.split(b"\0"):
            if not record:
                continue
            info, path = record.split(b"\t", 1)
            result[decode_path(path)] = info.split()[0].decode("ascii")[2:]
    return result


def check_text(
    root: Path,
    paths: list[str],
    binary: set[str],
    fix_line_endings: bool,
    preserve_vendor_line_endings: bool = False,
) -> list[str]:
    issues: list[str] = []
    crlf: list[str] = []
    for rel in paths:
        if not is_text_path(rel) or rel in binary:
            continue
        full = root / rel
        try:
            data = full.read_bytes()
        except OSError as exc:
            issues.append(f"cannot read {rel}: {exc}")
            continue
        if b"\0" in data:
            issues.append(f"{rel}: contains NUL bytes, so it is UTF-16 or binary; save it as UTF-8 without BOM")
            continue
        if data.startswith(UTF8_BOM) and Path(rel).suffix.casefold() not in BOM_SUFFIXES and not vendor_path(rel):
            issues.append(f"{rel}: starts with a UTF-8 byte order mark; save it as UTF-8 without BOM")
        try:
            data.decode("utf-8")
        except UnicodeDecodeError as exc:
            issues.append(f"{rel}: invalid UTF-8 at byte {exc.start}")
            continue
        if b"\r" in data:
            if preserve_vendor_line_endings and vendor_line_ending_path(rel):
                continue
            if fix_line_endings:
                full.write_bytes(data.replace(b"\r\n", b"\n").replace(b"\r", b"\n"))
            else:
                crlf.append(rel)
    committed = index_line_endings(root, crlf) if crlf else {}
    fix = "run this check again with --preserve-vendor-line-endings --fix-line-endings, which keeps your edits"
    for rel in crlf:
        if committed.get(rel) == "lf":
            issues.append(f"{rel}: CRLF/CR line endings in this working copy only (Git has LF); {fix}")
        else:
            issues.append(f"{rel}: committed with CRLF/CR line endings; {fix}, then commit the file")
    return issues


def check_json(root: Path, paths: list[str]) -> list[str]:
    issues: list[str] = []
    for rel in paths:
        if Path(rel).suffix.casefold() not in {".json", ".asmdef", ".inputactions"}:
            continue
        try:
            json.loads((root / rel).read_text(encoding="utf-8-sig"))
        except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
            issues.append(f"{rel}: invalid JSON ({exc})")
    return issues


def has_future_annotations(tree: ast.Module) -> bool:
    return any(
        isinstance(node, ast.ImportFrom)
        and node.module == "__future__"
        and any(alias.name == "annotations" for alias in node.names)
        for node in tree.body
    )


def evaluated_annotations(tree: ast.Module) -> list[ast.expr]:
    """Annotations Python evaluates at run time: function signatures, and
    variable annotations in module and class bodies (not inside functions).
    It walks with a stack, so deeply nested code cannot exhaust recursion."""
    found: list[ast.expr] = []
    stack: list[tuple[ast.AST, bool]] = [(tree, False)]
    while stack:
        node, in_function = stack.pop()
        for child in ast.iter_child_nodes(node):
            if isinstance(child, (ast.FunctionDef, ast.AsyncFunctionDef)):
                args = child.args
                for arg in [*getattr(args, "posonlyargs", []), *args.args, *args.kwonlyargs, args.vararg, args.kwarg]:
                    if arg is not None and arg.annotation is not None:
                        found.append(arg.annotation)
                if child.returns is not None:
                    found.append(child.returns)
                stack.append((child, True))
            elif isinstance(child, ast.ClassDef):
                stack.append((child, False))
            elif isinstance(child, ast.AnnAssign):
                if not in_function:
                    found.append(child.annotation)
            else:
                stack.append((child, in_function))
    return sorted(found, key=lambda node: (node.lineno, node.col_offset))


def parse_python(source: str, rel: str, feature_version=None) -> ast.Module:
    with pywarnings.catch_warnings():
        # Invalid escape sequences and similar warnings are not portability issues.
        pywarnings.simplefilter("ignore")
        if feature_version is None:
            return ast.parse(source, filename=rel)
        return ast.parse(source, filename=rel, feature_version=feature_version)


def check_python(root: Path, paths: list[str]) -> list[str]:
    issues: list[str] = []
    floor = min(PYTHON_FLOOR, tuple(sys.version_info[:2]))
    floor_name = f"{PYTHON_FLOOR[0]}.{PYTHON_FLOOR[1]}"
    for rel in paths:
        if Path(rel).suffix.casefold() != ".py":
            continue
        try:
            source = (root / rel).read_text(encoding="utf-8-sig")
            parse_python(source, rel)
        except (OSError, UnicodeDecodeError, SyntaxError, ValueError) as exc:
            issues.append(f"{rel}: Python syntax error ({exc})")
            continue
        except (RecursionError, MemoryError):
            issues.append(f"{rel}: too deeply nested for this check to parse")
            continue
        try:
            tree = parse_python(source, rel, floor)
        except SyntaxError as exc:
            issues.append(f"{rel}: needs Python newer than {floor_name}, the macOS python3 ({exc})")
            continue
        except (RecursionError, MemoryError):
            issues.append(f"{rel}: too deeply nested for this check to parse")
            continue
        if has_future_annotations(tree):
            continue
        for annotation in evaluated_annotations(tree):
            if any(isinstance(n, ast.BinOp) and isinstance(n.op, ast.BitOr) for n in ast.walk(annotation)):
                issues.append(
                    f"{rel}:{annotation.lineno}: 'X | Y' annotation fails on Python {floor_name}; add 'from __future__ import annotations'"
                )
                break
    return issues


def check_references(root: Path, paths: list[str], binary: set[str]) -> list[str]:
    folded = {norm_path(path): path for path in paths}
    issues: list[str] = []
    for rel in paths:
        if not is_text_path(rel) or rel in binary:
            continue
        try:
            data, decoded_or_error = read_text_bytes(root, rel)
        except OSError:
            continue
        if data is None or decoded_or_error is None or decoded_or_error.startswith("invalid UTF-8"):
            continue
        for match in REFERENCE_RE.finditer(decoded_or_error):
            reference = match.group("path").rstrip(".,;:!?)]}")
            actual = folded.get(norm_path(reference))
            if actual is not None and actual != reference:
                issues.append(f"{rel}: path case mismatch '{reference}' (tracked as '{actual}')")
    return issues


def check_unity_guids(root: Path, paths: list[str]) -> list[str]:
    """Catch duplicate Unity asset GUIDs before they become cross-machine drift."""
    owners: dict[str, str] = {}
    issues: list[str] = []
    for rel in paths:
        if not rel.startswith("Assets/") or not rel.endswith(".meta"):
            continue
        try:
            text = (root / rel).read_text(encoding="utf-8")
        except (OSError, UnicodeDecodeError):
            continue
        match = GUID_RE.search(text)
        if not match:
            continue
        guid = match.group(1).lower()
        previous = owners.get(guid)
        if previous is not None and previous != rel:
            issues.append(f"duplicate Unity GUID {guid}: {previous} | {rel}")
        else:
            owners[guid] = rel
    return issues


def unity_hidden(name: str, in_streaming_assets: bool = False) -> bool:
    """Names the Unity importer skips, so they never get a .meta file.  Unity
    6 does import names that start with a dot under StreamingAssets."""
    folded = name.casefold()
    return (
        (name.startswith(".") and not in_streaming_assets)
        or name.endswith("~")
        or folded == "cvs"
        or folded.endswith(".tmp")
    )


def unity_asset_parts(rel: str) -> tuple[list[str], bool] | None:
    """Path components of the Unity asset that owns a tracked file, and
    whether Unity imports the file at all.

    Returns None outside Assets.  For a file under a name Unity skips, the
    components are the visible folders above that name: Unity still imports
    those folders.  Unity imports a macOS ``.bundle`` folder as one plug-in
    and never looks inside it.
    """
    parts = rel.split("/")
    if parts[0] != "Assets" or len(parts) < 2:
        return None
    streaming = len(parts) > 2 and parts[1] == "StreamingAssets"
    for i in range(1, len(parts)):
        if unity_hidden(parts[i], streaming):
            return parts[:i], False
        if i < len(parts) - 1 and parts[i].casefold().endswith(".bundle"):
            return parts[: i + 1], True
    return parts, True


def check_meta_pairing(root: Path, paths: list[str], entries: dict[str, tuple[str, str]]) -> list[str]:
    """Every Unity asset and folder needs its .meta committed, and no .meta may
    outlive its asset; otherwise each machine's Unity makes its own GUID."""
    tracked = set(paths)
    folders = {rel.rsplit("/", 1)[0] for rel in paths if "/" in rel}
    for folder in list(folders):
        while "/" in folder:
            folder = folder.rsplit("/", 1)[0]
            folders.add(folder)
    needed: dict[str, str] = {}
    orphans: list[str] = []
    issues: list[str] = []
    for rel in paths:
        found = unity_asset_parts(rel)
        if found is None:
            continue
        parts, imported = found
        own_meta = imported and len(parts) == len(rel.split("/")) and rel.endswith(".meta")
        last = len(parts) - 1 if own_meta else len(parts)
        for i in range(2, last + 1):
            needed.setdefault("/".join(parts[:i]) + ".meta", rel)
        if own_meta:
            asset = rel[: -len(".meta")]
            if asset not in tracked and asset not in folders:
                orphans.append(rel)
    # Read orphan candidates from the index, not the working copy: Unity
    # deletes an empty folder's .meta locally although the commit keeps it.
    blobs = read_blobs(root, [entries[rel][1] for rel in orphans if rel in entries])
    for rel in orphans:
        data = blobs.get(entries[rel][1], b"") if rel in entries else b""
        if not data:
            try:
                data = (root / rel).read_bytes()
            except OSError:
                data = b""
        # Unity recreates an empty folder from a folder .meta.
        if FOLDER_ASSET_RE.search(data.decode("utf-8", "replace")):
            continue
        issues.append(f"{rel}: .meta without its asset; Unity deletes it on a fresh clone. Commit the asset or delete the .meta")
    for meta, owner in sorted(needed.items()):
        if meta in tracked:
            continue
        asset = meta[: -len(".meta")]
        if owner == asset:
            issues.append(
                f"{meta}: missing; Unity gives {asset} a new GUID on every machine. Commit the .meta from the machine that created the asset"
            )
        else:
            issues.append(
                f"{meta}: missing; Unity gives the folder {asset} a new GUID on every machine (it holds {owner}). "
                "Commit the folder .meta from the machine that created the folder"
            )
    return issues


def meta_guid(data: bytes) -> str | None:
    match = GUID_RE.search(data.decode("utf-8", "replace"))
    return match.group(1).lower() if match else None


def check_guid_changes(root: Path, base: str) -> tuple[list[str], list[str]]:
    """Fail when a Unity asset that exists in ``base`` has another GUID now:
    every scene, prefab and material that references the old GUID breaks.
    That happens when its .meta gets a new guid: line, and when the asset is
    moved without its .meta and Unity writes a new one."""
    if not base or re.fullmatch(r"0+", base):
        return [], []
    try:
        git(root, "cat-file", "-e", base + "^{commit}")
    except subprocess.CalledProcessError:
        return [], [f"GUID check skipped: base commit {base} is not in this clone"]
    before: dict[str, str] = {}
    for record in git(root, "ls-tree", "-r", "-z", base, "--", "Assets").split(b"\0"):
        if not record:
            continue
        info, path = record.split(b"\t", 1)
        rel = decode_path(path)
        if rel.endswith(".meta"):
            before[rel] = info.split()[2].decode("ascii")
    after = {rel: blob for rel, (_, blob) in index_entries(root, "Assets").items() if rel.endswith(".meta")}
    # (meta now, meta in base) pairs whose GUIDs must match.
    pairs = [(rel, rel) for rel, blob in before.items() if rel in after and after[rel] != blob]
    fields = git(root, "diff", "--cached", "-M", "-z", "--name-status", "--diff-filter=R", base, "--", "Assets").split(b"\0")
    i = 0
    while i + 2 < len(fields):
        old_path, new_path = decode_path(fields[i + 1]), decode_path(fields[i + 2])
        i += 3
        if old_path.endswith(".meta") or new_path.endswith(".meta"):
            continue
        old_meta, new_meta = old_path + ".meta", new_path + ".meta"
        if old_meta in before and old_meta not in after and new_meta in after and new_meta not in before:
            pairs.append((new_meta, old_meta))
    if not pairs:
        return [], []
    blobs = read_blobs(root, [after[now] for now, _ in pairs] + [before[then] for _, then in pairs])
    changes = []
    for now, then in pairs:
        old = meta_guid(blobs.get(before[then], b""))
        new = meta_guid(blobs.get(after[now], b""))
        if old and new and old != new:
            changes.append((now, then, old, new))
    if not changes:
        return [], []
    # An old GUID that another .meta holds now moved with a renamed asset (a
    # new asset then took the old name), so no reference breaks.
    current = read_blobs(root, list(after.values()))
    in_use = {meta_guid(data) for data in current.values()}
    issues: list[str] = []
    for now, then, old, new in changes:
        if old in in_use:
            continue
        if now == then:
            issues.append(
                f"{now}: GUID changed from {old} to {new} since {base[:12]}, which breaks every reference to the asset; "
                f"restore it with git checkout {base[:12]} -- \"{now}\""
            )
        else:
            asset, old_asset = now[: -len(".meta")], then[: -len(".meta")]
            issues.append(
                f"{asset}: moved from {old_asset} without its .meta, so its GUID changed from {old} to {new} since {base[:12]} "
                f"and every reference to it breaks; quit Unity, run git checkout {base[:12]} -- \"{then}\" "
                f"and then git mv -f \"{then}\" \"{now}\""
            )
    return issues, []


def check_blob_sizes(root: Path, entries: dict[str, tuple[str, str]]) -> tuple[list[str], list[str]]:
    by_blob: dict[str, list[str]] = {}
    for rel, (mode, blob) in entries.items():
        if mode != "160000":
            by_blob.setdefault(blob, []).append(rel)
    if not by_blob:
        return [], []
    out = git(root, "cat-file", "--batch-check=%(objectname) %(objectsize)", data="".join(b + "\n" for b in by_blob).encode("ascii"))
    errors: list[str] = []
    warnings: list[str] = []
    for line in out.decode("ascii").splitlines():
        blob, size = line.split()[:2]
        if not size.isdigit():
            continue
        mib = int(size) / MIB
        for rel in by_blob.get(blob, []):
            if int(size) >= BLOB_ERROR_BYTES:
                errors.append(f"{rel}: {mib:.1f} MiB; GitHub rejects files over 100 MiB. Keep it out of Git")
            elif int(size) >= BLOB_WARNING_BYTES:
                warnings.append(f"{rel}: {mib:.1f} MiB; GitHub warns above 50 MiB")
    return errors, warnings


def check_executable_scripts(entries: dict[str, tuple[str, str]]) -> list[str]:
    """Windows checkouts cannot set the executable bit, so record it in Git."""
    return [
        f"{rel}: script is not executable on macOS; run git update-index --chmod=+x \"{rel}\" and commit from a terminal"
        " (GitHub Desktop on Windows drops mode-only changes)"
        for rel, (mode, _) in sorted(entries.items())
        if mode == "100644" and (rel.endswith(".sh") or rel.startswith("Tools/githooks/"))
    ]


def check_conflict_copies(paths: list[str]) -> list[str]:
    tracked = set(paths)
    folders = {rel.rsplit("/", 1)[0] for rel in paths if "/" in rel}
    for folder in list(folders):
        while "/" in folder:
            folder = folder.rsplit("/", 1)[0]
            folders.add(folder)
    issues: list[str] = []
    for rel in paths:
        parts = rel.split("/")
        for i, component in enumerate(parts):
            match = CONFLICT_COPY_RE.match(component)
            if not match:
                continue
            stem, ext = match.group("stem"), match.group("ext") or ""
            twin = "/".join(parts[:i] + [stem + ext])
            first = "/".join(parts[:i] + [stem + " 1" + ext])
            existing = tracked if i == len(parts) - 1 else folders
            # Unity numbers its duplicates from 1 ("Name 1", "Name 2"); Finder and iCloud start at 2.
            if twin in existing and not (parts[0] == "Assets" and first in existing):
                issues.append(f"{rel}: looks like an iCloud/Finder conflict copy of {twin}; remove it with git rm if it is one")
                break
    return issues


def check_fmod_banks(root: Path, paths: list[str]) -> list[str]:
    """The FMOD settings must list the banks, and each listed bank must be
    committed.  Unity on a machine without FMOD/FrontRooms/Build empties the
    lists and moves the committed bank copies to the trash."""
    if FMOD_SETTINGS not in paths:
        return []
    try:
        text = (root / FMOD_SETTINGS).read_text(encoding="utf-8-sig")
    except (OSError, UnicodeDecodeError):
        return []
    lists: dict[str, list[str]] = {}
    current = None
    for line in text.splitlines():
        match = re.match(r"^  (MasterBanks|Banks):", line)
        if match:
            current = match.group(1)
            lists[current] = []
        elif current is not None and line.startswith("  - "):
            lists[current].append(line[4:].strip())
        else:
            current = None
    tracked = set(paths)
    issues: list[str] = []
    for key, names in lists.items():
        if not names:
            issues.append(
                f"{FMOD_SETTINGS}: {key} is empty, so FMOD loads no banks; restore the committed file "
                "(Unity empties it on a machine without FMOD/FrontRooms/Build; see Documentation/AUDIO_CONTRACT.md)"
            )
    wanted = [f"{name}.bank" for name in lists.get("MasterBanks", []) + lists.get("Banks", [])]
    wanted += [f"{name}.strings.bank" for name in lists.get("MasterBanks", [])]
    for name in wanted:
        bank = f"{FMOD_BANK_DIR}/{name}"
        if bank not in tracked:
            issues.append(f"{bank}: missing, but {FMOD_SETTINGS} loads it; restore the bank from Git")
    return issues


def check_tracked_ignored(root: Path) -> list[str]:
    out = git(root, "ls-files", "-z", "-c", "-i", "--exclude-standard")
    paths = [decode_path(p) for p in out.split(b"\0") if p]
    if not paths:
        return []
    groups: dict[str, int] = {}
    for rel in paths:
        key = "/".join(rel.split("/")[:2]) if "/" in rel else rel
        groups[key] = groups.get(key, 0) + 1
    biggest = sorted(groups.items(), key=lambda item: (-item[1], item[0]))[:EXAMPLES]
    listing = ", ".join(f"{key} ({count})" for key, count in biggest)
    return [
        f"{len(paths)} tracked files match .gitignore, so changes to them still get committed; untrack them with git rm --cached: {listing}"
        + (", ..." if len(groups) > EXAMPLES else "")
    ]


def main() -> int:
    # A pipe on Windows uses the ANSI code page; never crash on a non-ASCII path.
    for stream in (sys.stdout, sys.stderr):
        try:
            stream.reconfigure(errors="backslashreplace")
        except (AttributeError, ValueError):
            pass
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=None, help="repository root (default: discover from this file)")
    parser.add_argument("--fix-line-endings", action="store_true", help="rewrite tracked text files to UTF-8 LF")
    parser.add_argument("--preserve-vendor-line-endings", action="store_true", help="preserve upstream FMOD package and third-party font license newline bytes; all other checks remain enabled")
    parser.add_argument("--guid-base", metavar="COMMIT", default="", help="fail when a Unity .meta that exists in COMMIT has another GUID now (CI passes the previous commit; empty or all zeros skips this)")
    args = parser.parse_args()
    root = (args.root or Path(__file__).resolve().parents[1]).resolve()
    try:
        paths = tracked_paths(root)
        entries = index_entries(root)
        missing = [rel for rel in paths if not (root / rel).is_file()]
        present = [rel for rel in paths if (root / rel).is_file()] if missing else paths
        binary = attribute_binary_paths(root, [rel for rel in present if is_text_path(rel)])
        errors: list[str] = []
        warnings: list[str] = []
        if missing:
            warnings.append(
                f"{len(missing)} tracked files are missing from the working copy and were not read: "
                + ", ".join(missing[:EXAMPLES])
                + (", ..." if len(missing) > EXAMPLES else "")
            )
        errors.extend(check_paths(paths))
        errors.extend(check_text(root, present, binary, args.fix_line_endings, args.preserve_vendor_line_endings))
        errors.extend(check_json(root, present))
        errors.extend(check_python(root, present))
        errors.extend(check_references(root, present, binary))
        errors.extend(check_unity_guids(root, present))
        errors.extend(check_meta_pairing(root, paths, entries))
        errors.extend(check_fmod_banks(root, present))
        guid_errors, guid_notes = check_guid_changes(root, args.guid_base)
        errors.extend(guid_errors)
        warnings.extend(guid_notes)
        size_errors, size_warnings = check_blob_sizes(root, entries)
        errors.extend(size_errors)
        warnings.extend(size_warnings)
        errors.extend(check_executable_scripts(entries))
        warnings.extend(check_conflict_copies(paths))
        warnings.extend(check_tracked_ignored(root))
    except (OSError, subprocess.CalledProcessError) as exc:
        print(f"cross-platform check cannot inspect Git repository: {exc}", file=sys.stderr)
        return 2

    if args.preserve_vendor_line_endings:
        print("Vendor newline policy: preserve upstream FMOD package and font license bytes; every other check remains enabled.")
    if warnings:
        print(f"cross-platform warnings ({len(warnings)}, not failing):")
        for warning in warnings:
            print(f"- {warning}")
    if errors:
        print(f"cross-platform check failed ({len(errors)} errors):")
        for issue in errors:
            print(f"- {issue}")
        return 1
    print(f"cross-platform check passed ({len(paths)} tracked paths)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
