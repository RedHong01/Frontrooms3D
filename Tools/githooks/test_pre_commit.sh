#!/usr/bin/env bash
# Scenario tests for Tools/githooks/pre-commit. Each scenario starts from the
# same small commit in a throwaway repository, stages a change and commits it
# through Git, so the hook runs with this machine's /bin/sh, awk and Git
# (bash 3.2 and BSD awk on macOS, dash and mawk on Ubuntu, Git Bash on
# Windows). CI runs it on all three.
#
#   bash Tools/githooks/test_pre_commit.sh
#
# Optional environment:
#   GIT         the Git to commit with, for example GitHub Desktop's own Git
#   HOOK_PATH   PATH while the hook runs
#   HOOK_SHELL  run the hook with this shell (for example dash) instead of
#               through git commit
#   KEEP=1      keep the scratch repository and print its path
set -u
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
GIT=${GIT:-git}
HOOK_PATH=${HOOK_PATH:-$PATH}
HOOK_SHELL=${HOOK_SHELL:-}
work=$(mktemp -d 2>/dev/null || mktemp -d -t pre-commit-test)
if [ "${KEEP:-}" = 1 ]; then
	echo "scratch repository: $work/repo"
else
	trap 'rm -rf "$work"' EXIT
fi
mkdir "$work/repo" && cd "$work/repo" || exit 2
out="$work/out.txt"
setup="$work/setup.txt"

G() { "$GIT" "$@"; }
meta() { printf 'fileFormatVersion: 2\nguid: %s\nMonoImporter:\n  serializedVersion: 2\n' "$2" > "$1"; }
foldermeta() { printf 'fileFormatVersion: 2\nguid: %s\nfolderAsset: yes\nDefaultImporter:\n  externalObjects: {}\n' "$2" > "$1"; }
blob() { printf '%s\n' "$1" | G hash-object -w --stdin; }
# Stages a path without a file on disk, for names this file system refuses.
stage_virtual() { G update-index --add --cacheinfo "100644,$(blob "$2"),$1"; }
fmod_settings() {
	printf '%%YAML 1.1\n--- !u!114 &11400000\nMonoBehaviour:\n  m_Name: FMODStudioSettings\n  sourceBankPath: FMOD/FrontRooms/Build\n  MasterBanks:%b\n  Banks:%b\n  BanksToLoad: []\n' "$1" "$2" \
		> Assets/Plugins/FMOD/Resources/FMODStudioSettings.asset
}
version_file() { printf 'm_EditorVersion: %s\nm_EditorVersionWithRevision: %s (0123456789ab)\n' "$1" "$1" > ProjectSettings/ProjectVersion.txt; }

cp "$root/.gitattributes" "$root/.gitignore" .
mkdir -p Tools/githooks Tools/__pycache__ Assets/Dir Assets/Plugins/x.bundle/Contents \
	Assets/Plugins/FMOD/Resources Assets/StreamingAssets/FMOD Docs ProjectSettings
cp "$root/Tools/githooks/pre-commit" Tools/githooks/
G init -q
G config core.autocrlf false
G config user.name test
G config user.email test@example.invalid
G config commit.gpgsign false
G config core.hooksPath Tools/githooks
# Git for Windows refuses names that NTFS cannot store; a Mac commits them.
G config core.protectNTFS false
printf 'class Foo {}\n' > Assets/Foo.cs; meta Assets/Foo.cs.meta 11111111111111111111111111111111
foldermeta Assets/Dir.meta 22222222222222222222222222222222
printf 'png' > Assets/Dir/a.png; meta Assets/Dir/a.png.meta 33333333333333333333333333333333
foldermeta Assets/Empty.meta 44444444444444444444444444444444
printf 'x\n' > 'Assets/My File.cs'; meta 'Assets/My File.cs.meta' 17171717171717171717171717171717
foldermeta Assets/Plugins.meta 15151515151515151515151515151515
printf 'plist\n' > Assets/Plugins/x.bundle/Contents/Info.plist; meta Assets/Plugins/x.bundle.meta 16161616161616161616161616161616
foldermeta Assets/Plugins/FMOD.meta 20202020202020202020202020202020
foldermeta Assets/Plugins/FMOD/Resources.meta 21212121212121212121212121212121
fmod_settings '\n  - Master' '\n  - Music\n  - SFX'; meta Assets/Plugins/FMOD/Resources/FMODStudioSettings.asset.meta 23232323232323232323232323232323
foldermeta Assets/StreamingAssets.meta 24242424242424242424242424242424
foldermeta Assets/StreamingAssets/FMOD.meta 25252525252525252525252525252525
for bank in Master Master.strings Music SFX; do
	printf 'bank' > "Assets/StreamingAssets/FMOD/$bank.bank"
done
meta Assets/StreamingAssets/FMOD/Master.bank.meta 26262626262626262626262626262626
meta Assets/StreamingAssets/FMOD/Master.strings.bank.meta 27272727272727272727272727272727
meta Assets/StreamingAssets/FMOD/Music.bank.meta 42424242424242424242424242424242
meta Assets/StreamingAssets/FMOD/SFX.bank.meta 28282828282828282828282828282828
version_file 6000.6.3f1
printf 'print(1)\n' > Tools/script.py
printf 'cache' > Tools/__pycache__/cached.pyc
printf 'doc\n' > Docs/readme.md
printf 'notes\n' > Docs/notes
G add -A
G add -f Tools/__pycache__/cached.pyc
G add --chmod=+x Tools/githooks/pre-commit
G commit -q --no-verify -m base
G tag base

COMMIT_ENV=''
# Runs the hook alone, the way Git runs it, or with HOOK_SHELL.
hook_now() {
	if [ -n "$HOOK_SHELL" ]; then
		env $COMMIT_ENV PATH="$HOOK_PATH" "$HOOK_SHELL" Tools/githooks/pre-commit
	else
		env $COMMIT_ENV PATH="$HOOK_PATH" "$GIT" hook run pre-commit
	fi
}
commit_now() {
	if [ -n "$HOOK_SHELL" ]; then
		hook_now && G commit -q --no-verify -m "$1"
	else
		env $COMMIT_ENV PATH="$HOOK_PATH" "$GIT" commit -q -m "$1"
	fi
}
reset_repo() {
	G reset -q --hard base >/dev/null 2>&1
	G clean -qfdx >/dev/null 2>&1
	rm -f .git/MERGE_HEAD .git/index.lock
	COMMIT_ENV=''
}

pass=0
fail=0
report() {
	if [ "$2" = "$3" ]; then
		pass=$((pass + 1))
		printf 'ok    %-30s %s\n' "$1" "$3"
	else
		fail=$((fail + 1))
		printf 'WRONG %-30s expected %s, got %s\n' "$1" "$2" "$3"
		sed 's/^/      | /' "$out"
		if [ -s "$setup" ]; then sed 's/^/      setup: /' "$setup"; fi
	fi
}
# run <name> <PASS|FAIL> <scenario> [text the hook output must contain]
run() {
	reset_repo
	"$3" > "$setup" 2>&1
	commit_now "$1" > "$out" 2>&1
	rc=$?
	got=PASS
	if [ $rc -ne 0 ]; then
		got=FAIL
		grep -q '^pre-commit: this commit' "$out" || got=FAIL_NOT_BY_HOOK
	fi
	if [ "$got" = "$2" ] && [ $# -ge 4 ] && ! grep -qF -- "$4" "$out"; then
		got="$got without the text: $4"
	fi
	report "$1" "$2" "$got"
}
check() {
	: > "$setup"
	[ "$2" = "$3" ] || printf 'got: %s\n' "$3" > "$out"
	report "$1" "$2" "$3"
}

s_missing_meta() { printf 'x\n' > Assets/Bar.cs; G add Assets/Bar.cs; }
s_with_meta() { printf 'x\n' > Assets/Bar.cs; meta Assets/Bar.cs.meta 55555555555555555555555555555555; G add Assets; }
s_new_folder_no_meta() { mkdir Assets/New; printf 'x\n' > Assets/New/x.cs; meta Assets/New/x.cs.meta 66666666666666666666666666666666; G add Assets; }
s_new_folder_meta() { s_new_folder_no_meta; foldermeta Assets/New.meta 77777777777777777777777777777777; G add Assets; }
s_orphan_file_meta() { meta Assets/Ghost.cs.meta 88888888888888888888888888888888; G add Assets; }
s_orphan_folder_meta() { foldermeta Assets/GhostDir.meta 99999999999999999999999999999999; G add Assets; }
s_del_asset_keep_meta() { G rm -q Assets/Foo.cs; }
s_del_meta_keep_asset() { G rm -q Assets/Foo.cs.meta; }
s_del_both() { G rm -q Assets/Foo.cs Assets/Foo.cs.meta; }
s_del_folder_meta_keep() { G rm -q Assets/Dir.meta; }
s_hidden() { mkdir -p Assets/.hidden Assets/CVS; printf 'x\n' > Assets/.hidden/f.txt; printf 'x\n' > Assets/CVS/a.txt; G add Assets; }
s_hidden_only_folder() { mkdir Assets/Keep; printf '' > Assets/Keep/.gitkeep; G add Assets; }
s_hidden_only_folder_meta() { s_hidden_only_folder; foldermeta Assets/Keep.meta 29292929292929292929292929292929; G add Assets; }
s_streaming_dotfile() { printf 'x\n' > Assets/StreamingAssets/.config; G add Assets; }
s_bundle() { mkdir -p Assets/Plugins/y.bundle/Contents; printf 'plist\n' > Assets/Plugins/y.bundle/Contents/Info.plist; meta Assets/Plugins/y.bundle.meta 30303030303030303030303030303030; G add Assets; }
s_bundle_deleted_keep_meta() { G rm -q -r Assets/Plugins/x.bundle; }
s_bundle_deleted_with_meta() { G rm -q -r Assets/Plugins/x.bundle Assets/Plugins/x.bundle.meta; }
s_bundle_inner_change() { printf 'plist 2\n' > Assets/Plugins/x.bundle/Contents/Info.plist; G add Assets; }
s_guid_change() { meta Assets/Foo.cs.meta abcdabcdabcdabcdabcdabcdabcdabcd; G add Assets; }
s_meta_other_change() { printf '  executionOrder: 5\n' >> Assets/Foo.cs.meta; G add Assets; }
s_guid_change_space() { meta 'Assets/My File.cs.meta' abcdabcdabcdabcdabcdabcdabcdabcd; G add Assets; }
s_dup_guid() { cp -r Assets/Dir 'Assets/Dir Copy'; cp Assets/Dir.meta 'Assets/Dir Copy.meta'; G add Assets; }
s_dup_guid_fix() { s_dup_guid; G commit -q --no-verify -m duplicate; meta 'Assets/Dir Copy/a.png.meta' 31313131313131313131313131313131; foldermeta 'Assets/Dir Copy.meta' 32323232323232323232323232323232; G add Assets; }
s_replace_at_path() { G mv Assets/Foo.cs Assets/FooOld.cs; G mv Assets/Foo.cs.meta Assets/FooOld.cs.meta; printf 'class Foo2 {}\n' > Assets/Foo.cs; meta Assets/Foo.cs.meta 34343434343434343434343434343434; G add Assets; }
s_moved_without_meta() { G mv Assets/Foo.cs Assets/Dir/Foo.cs; G rm -q Assets/Foo.cs.meta; meta Assets/Dir/Foo.cs.meta 35353535353535353535353535353535; G add Assets; }
s_rename_with_meta() { G mv Assets/Foo.cs Assets/Baz.cs; G mv Assets/Foo.cs.meta Assets/Baz.cs.meta; }
s_rename_without_meta() { G mv Assets/Foo.cs Assets/Baz.cs; }
s_colon() { stage_virtual 'Docs/a:b.txt' x; }
s_reserved() { stage_virtual 'Docs/CON.txt' x; }
s_reserved_dir() { stage_virtual 'Docs/aux/x.txt' x; }
s_reserved_space() { stage_virtual 'Docs/CON .txt' x; }
s_reserved_conin() { stage_virtual 'Docs/CONIN$' x; }
s_not_reserved() { stage_virtual 'Docs/COM0.txt' x; stage_virtual 'Docs/CONSOLE.txt' x; stage_virtual 'Docs/nullable.md' x; }
s_trailing_dot() { stage_virtual 'Docs/name./x.txt' x; }
s_trailing_space() { stage_virtual 'Docs/x.txt ' x; }
s_backslash() { stage_virtual 'Docs/a\b.txt' x; }
s_long() { stage_virtual "Docs/$(printf 'a%.0s' $(seq 1 192)).txt" x; }
s_long_cjk_ok() {
	name=''
	i=0
	while [ $i -lt 25 ]; do name="$name游戏节奏"; i=$((i + 1)); done
	stage_virtual "Docs/$name.md" x
}
s_case_file() { stage_virtual 'Assets/foo.cs' x; stage_virtual 'Assets/foo.cs.meta' 'guid: 12121212121212121212121212121212'; }
s_case_dir() { stage_virtual 'assets/x.txt' x; }
s_case_subdir() { stage_virtual 'Assets/dir/b.png' x; stage_virtual 'Assets/dir/b.png.meta' 'guid: 13131313131313131313131313131313'; }
s_case_folder_vs_file() { stage_virtual 'Docs/NOTES/x.txt' x; }
s_space_path() { printf 'x\n' > 'Assets/Other File.cs'; meta 'Assets/Other File.cs.meta' 36363636363636363636363636363636; G add Assets; }
s_unicode_ok() { printf 'x\n' > 'Assets/中文.cs'; meta 'Assets/中文.cs.meta' 18181818181818181818181818181818; G add Assets; }
s_unicode_missing() { printf 'x\n' > 'Assets/中文.cs'; G add Assets; }
s_icloud_copy() { printf 'print(2)\n' > 'Tools/script 2.py'; G add Tools; }
s_icloud_dir_copy() { mkdir -p 'Tools 2'; printf 'x\n' > 'Tools 2/script.py'; G add 'Tools 2'; }
s_icloud_copy_assets() { printf 'class Foo {}\n' > 'Assets/Foo 2.cs'; meta 'Assets/Foo 2.cs.meta' 37373737373737373737373737373737; G add Assets; }
s_not_a_copy() { printf 'print(2)\n' > 'Tools/Level 2.py'; G add Tools; }
s_unity_numbered() {
	printf 'mat\n' > Assets/Dir/Mat.mat; meta Assets/Dir/Mat.mat.meta 38383838383838383838383838383838
	printf 'mat\n' > 'Assets/Dir/Mat 1.mat'; meta 'Assets/Dir/Mat 1.mat.meta' 39393939393939393939393939393939
	printf 'mat\n' > 'Assets/Dir/Mat 2.mat'; meta 'Assets/Dir/Mat 2.mat.meta' 40404040404040404040404040404040
	G add Assets
}
s_force_pyc() { printf 'x' > Tools/x.pyc; G add -f Tools/x.pyc; }
s_force_claude() { mkdir -p .claude; printf '{}\n' > .claude/settings.local.json; G add -f .claude/settings.local.json; }
s_env_example() { printf 'A=1\n' > .env.example; G add .env.example; }
s_modified_ignored() { printf 'cache 2' > Tools/__pycache__/cached.pyc; G add -u; }
s_untrack_ignored() { G rm -q --cached Tools/__pycache__/cached.pyc; }
s_utf16() { printf 'h\0i\0\n\0' > Docs/u.txt; G add Docs; }
s_binary_attr() { printf 'a\0b' > Assets/Dir/LightingData.asset; meta Assets/Dir/LightingData.asset.meta 14141414141414141414141414141414; G add Assets; }
s_bom_md() { printf '\357\273\277# notes\n' > Docs/bom.md; G add Docs; }
s_bom_ps1() { printf '\357\273\277Write-Output 1\n' > Tools/run.ps1; G add Tools; }
s_bom_fmod() { printf '\357\273\277class F {}\n' > Assets/Plugins/FMOD/F.cs; meta Assets/Plugins/FMOD/F.cs.meta 41414141414141414141414141414141; G add Assets; }
s_bom_sh() { printf '\357\273\277#!/bin/sh\necho hi\n' > Tools/bom.sh; G add Tools; }
s_big96() { head -c 100663296 /dev/zero > Docs/big.bin; G add Docs; }
s_big60() { head -c 62914560 /dev/zero > Docs/mid.bin; G add Docs; }
s_fmod_lists_empty() { fmod_settings ' []' ' []'; G add Assets; }
s_fmod_bank_deleted() { G rm -q Assets/StreamingAssets/FMOD/SFX.bank Assets/StreamingAssets/FMOD/SFX.bank.meta; }
s_fmod_bank_removed() { s_fmod_bank_deleted; fmod_settings '\n  - Master' '\n  - Music'; G add Assets; }
s_fmod_other_change() { printf '  LoggingLevel: 2\n' >> Assets/Plugins/FMOD/Resources/FMODStudioSettings.asset; G add Assets; }
s_unity_version() { version_file 6000.3.10f1; G add ProjectSettings; }
s_unity_version_allowed() { s_unity_version; COMMIT_ENV=UNITY_VERSION_CHANGE=1; }
s_new_sh() { printf '#!/bin/sh\necho hi\n' > Tools/run.sh; G add Tools/run.sh; }
s_new_hookfile() { printf '#!/bin/sh\nexit 0\n' > Tools/githooks/post-merge; G add Tools/githooks/post-merge; }

run missing_meta FAIL s_missing_meta 'Assets/Bar.cs.meta: missing'
run with_meta PASS s_with_meta
run new_folder_no_meta FAIL s_new_folder_no_meta 'Assets/New.meta: missing'
run new_folder_meta PASS s_new_folder_meta
run orphan_file_meta FAIL s_orphan_file_meta 'has no asset'
run orphan_folder_meta PASS s_orphan_folder_meta
run del_asset_keep_meta FAIL s_del_asset_keep_meta 'still committed'
run del_meta_keep_asset FAIL s_del_meta_keep_asset 'deleted while'
run del_both PASS s_del_both
run del_folder_meta_keep FAIL s_del_folder_meta_keep 'deleted while'
run hidden_names PASS s_hidden
run hidden_only_folder FAIL s_hidden_only_folder 'Assets/Keep.meta: missing'
run hidden_only_folder_meta PASS s_hidden_only_folder_meta
run streaming_dotfile FAIL s_streaming_dotfile 'Assets/StreamingAssets/.config.meta: missing'
run bundle PASS s_bundle
run bundle_deleted_keep_meta FAIL s_bundle_deleted_keep_meta 'x.bundle.meta: still committed'
run bundle_deleted_with_meta PASS s_bundle_deleted_with_meta
run bundle_inner_change PASS s_bundle_inner_change
run guid_change FAIL s_guid_change 'GUID changes'
run meta_other_change PASS s_meta_other_change
run guid_change_space FAIL s_guid_change_space 'git checkout HEAD -- "Assets/My File.cs.meta"'
run dup_guid FAIL s_dup_guid 'has the same GUID'
run dup_guid_fix PASS s_dup_guid_fix
run replace_at_path PASS s_replace_at_path
run moved_without_meta FAIL s_moved_without_meta 'moved from Assets/Foo.cs without its .meta'
run rename_with_meta PASS s_rename_with_meta
run rename_without_meta FAIL s_rename_without_meta 'still committed'
run colon FAIL s_colon 'Windows cannot check out'
run reserved FAIL s_reserved 'reserves'
run reserved_dir FAIL s_reserved_dir 'reserves'
run reserved_space FAIL s_reserved_space 'reserves'
run reserved_conin FAIL s_reserved_conin 'reserves'
run not_reserved PASS s_not_reserved
run trailing_dot FAIL s_trailing_dot 'trailing dot'
run trailing_space FAIL s_trailing_space 'trailing dot'
run backslash FAIL s_backslash 'Windows cannot check out'
run long_path FAIL s_long 'longer than 200'
run long_cjk_ok PASS s_long_cjk_ok
run case_file FAIL s_case_file 'upper/lower case'
run case_dir FAIL s_case_dir 'upper/lower case'
run case_subdir FAIL s_case_subdir 'upper/lower case'
run case_folder_vs_file FAIL s_case_folder_vs_file 'upper/lower case'
run space_path PASS s_space_path
run unicode_ok PASS s_unicode_ok
run unicode_missing FAIL s_unicode_missing 'missing'
run icloud_copy FAIL s_icloud_copy 'conflict copy'
run icloud_dir_copy FAIL s_icloud_dir_copy 'conflict copy'
run icloud_copy_assets FAIL s_icloud_copy_assets 'conflict copy'
run not_a_copy PASS s_not_a_copy
run unity_numbered PASS s_unity_numbered
run force_pyc FAIL s_force_pyc '.gitignore excludes'
run force_claude FAIL s_force_claude '.gitignore excludes'
run env_example PASS s_env_example
run modified_ignored FAIL s_modified_ignored 'Git still tracks it'
run untrack_ignored PASS s_untrack_ignored
run utf16 FAIL s_utf16 'NUL bytes'
run binary_by_attribute PASS s_binary_attr
run bom_md FAIL s_bom_md 'byte order mark'
run bom_ps1 PASS s_bom_ps1
run bom_fmod_vendor PASS s_bom_fmod
run bom_sh FAIL s_bom_sh 'byte order mark'
run big96 FAIL s_big96 'GitHub refuses'
run big60_warns PASS s_big60 'GitHub warns above 50 MiB'
run fmod_lists_empty FAIL s_fmod_lists_empty 'empties MasterBanks'
run fmod_bank_deleted FAIL s_fmod_bank_deleted 'SFX.bank: missing'
run fmod_bank_removed PASS s_fmod_bank_removed
run fmod_other_change PASS s_fmod_other_change
run unity_version FAIL s_unity_version 'from 6000.6.3f1 to 6000.3.10f1'
run unity_version_allowed PASS s_unity_version_allowed
run new_sh_autofix PASS s_new_sh
check new_sh_mode 100755 "$(G ls-tree HEAD Tools/run.sh | cut -c1-6)"
check new_sh_clean_status '' "$(G status --porcelain Tools/run.sh)"
run new_hookfile_autofix PASS s_new_hookfile
check new_hookfile_mode 100755 "$(G ls-tree HEAD Tools/githooks/post-merge | cut -c1-6)"

# The GUID message for a path with a space must not carry the tab Git adds.
reset_repo
s_guid_change_space >/dev/null 2>&1
commit_now guid_tab > "$out" 2>&1
check guid_message_without_tab 0 "$(grep -c "$(printf '\t')" "$out")"

# GitHub Desktop's commit flow: unstage everything, restage the selected
# files from disk, then commit.
reset_repo
printf '#!/bin/sh\necho hi\n' > Tools/flow.sh
printf 'flow\n' >> Docs/readme.md
env PATH="$HOOK_PATH" "$GIT" reset -q -- . >/dev/null 2>&1
printf 'Tools/flow.sh\0Docs/readme.md\0' | env PATH="$HOOK_PATH" "$GIT" update-index --add --remove --replace -z --stdin
if [ -z "$HOOK_SHELL" ]; then
	printf 'desktop flow\n' | env PATH="$HOOK_PATH" "$GIT" commit -q -F - > "$out" 2>&1
	check desktop_flow_new_sh_mode 100755 "$(G ls-tree HEAD Tools/flow.sh | cut -c1-6)"
fi

# A merge commit only records what was committed on the other side.
reset_repo
printf 'x\n' > Assets/Bar.cs
G add Assets/Bar.cs
G rev-parse HEAD > .git/MERGE_HEAD
hook_now > "$out" 2>&1
check merge_in_progress_passes 0 $?
rm -f .git/MERGE_HEAD
hook_now > "$out" 2>&1
check same_change_without_merge_fails 1 $?

# When Git cannot change the index, the hook must refuse instead of letting a
# script through without its executable bit.
reset_repo
printf '#!/bin/sh\n' > Tools/locked.sh
G add Tools/locked.sh
: > .git/index.lock
COMMIT_ENV=GIT_INDEX_FILE=.git/index
hook_now > "$out" 2>&1
rc=$?
COMMIT_ENV=''
rm -f .git/index.lock
check locked_index_refuses 1 "$rc"
grep -q 'could not mark it executable' "$out" || check locked_index_message present missing

# A commit with file names uses a temporary index, so the hook explains
# how to commit a new script instead.
if [ -z "$HOOK_SHELL" ]; then
	reset_repo
	printf '#!/bin/sh\n' > Tools/partial.sh
	G add Tools/partial.sh
	env PATH="$HOOK_PATH" "$GIT" commit -q -m partial -- Tools/partial.sh > "$out" 2>&1
	check partial_commit_refused 1 $?
	grep -q 'without file names' "$out" || check partial_commit_message present missing
fi

echo "== pre-commit tests: $pass ok, $fail wrong"
[ "$fail" -eq 0 ]
