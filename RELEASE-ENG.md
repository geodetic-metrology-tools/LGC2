# English Release Guide for LGC2

This guide explains how to produce the English build of LGC2 (`vX.Y.Z-eng`) from a regular
release (`vX.Y.Z`).

## Table of Contents

- [Principle](#principle)
- [Translation Rules](#translation-rules)
- [One-time Setup](#one-time-setup)
- [Porting to a New Release](#porting-to-a-new-release)
- [Checks Before Tagging](#checks-before-tagging)
- [Publishing](#publishing)
- [History](#history)

## Principle

The English version is **one commit** on top of the official release tag. Each English
release has its own branch, created from the previous English tag and rebased onto the new
release tag:

```
v2.11.0 ── E                    eng/v2.11.0   (tag v2.11.0-eng)
   │
   └─ ... ── v2.11.1 ── E'      eng/v2.11.1   (tag v2.11.1-eng)
```

The commit `[SUS-2594] English version X.Y.Z-eng` contains:

- the translated writers, keywords and comments,
- the `rules:` of `windows64_release` in `.gitlab-ci.yml` (installer built on `-eng` tags),
- this guide,
- the version `X.Y.Z-eng` in `source/CMakeLists.txt` and `source/LGC_Core/LGCCore.cmake`.

Rules:

- **Never rewrite a branch or tag that was released.** Always create a new branch; the old tag
  keeps pointing at the old commit.
- **Until the tag exists, the branch may be rewritten**, even if it is already pushed: fold the
  change in with `git commit --amend` and push with `git push --force-with-lease`. Once tagged,
  never again.
- Keep it one commit: every change is folded in with `git commit --amend`, never added on top.
- The English commit changes **text only**: string literals and comments. It does not add,
  remove or reorder code. The known exceptions are listed in
  [Translation Rules](#translation-rules).
- Bug fixes and features that are not about language belong in `appwidevs`, not here.
- Naming: branch `eng/vX.Y.Z`, tag `vX.Y.Z-eng`.

## Translation Rules

Users and scripts read the result files by position, so the English output must have the
**same layout as the French release**: same lines, same blank lines, same column positions.
Only the words change.

- Do not restructure a block or a table while translating it (e.g. PDOR stays on one line).
- Text written in a fixed-width field (`writeString(width, ...)`) must not be longer than the
  French text it replaces. A longer text pushes the rest of the line to the right. If the
  French text overflowed its field, pad the English one to the same length.
- Terms that needed care:

  | French | English | Note |
  |--------|---------|------|
  | `INDETERMINE` | `UNDEFINED` | reliability rows; written with width 11 = length of the French word |
  | `INFINI` | `INF` | reliability rows |
  | `INDTMNE` | `UND` | reliability rows (nabla, DELTY) |

Known code changes in the English commit (everything else is text):

- `TObservationWriter::getObsDescription()` replaces `getObsDescriptionFR()`/`getObsDescriptionEN()`.
- `" s"` is written after the elapsed time in the `.res`, `.coo`, `.err` and simulation titles.
- `width 11` for `UNDEFINED` in `TObservationWriter::writeReliabilityCC/MM()`.
- `writePLRRHeaderynthesis()` renamed to `writePLRHeaderSynthesis()` (typo).
- `TFRAMEWriter`: `endl` instead of `"\n"` before `*** MEASUREMENTS ***` (same output).

## One-time Setup

Make Git remember how you resolved conflicts, so the same conflict is solved automatically in
the next port:

```bash
git config rerere.enabled true
```

## Porting to a New Release

`<OLD>` is the previous release (e.g. `v2.11.1`), `<NEW>` the new one (e.g. `v2.12.0`).
Start from a clean working tree.

```bash
git fetch --tags origin

# 1. New branch from the previous English release, plus a temporary backup
git switch -c eng/<NEW> <OLD>-eng
git branch eng/<NEW>-wip

# 2. Replay the English commit (the one after <OLD>) on top of <NEW>
git rebase --onto <NEW> <OLD> eng/<NEW>
```

`--onto <NEW> <OLD>` means "take the commits after `<OLD>` on this branch and replay them
on `<NEW>`". Here that is only the English commit.

Resolving conflicts:

- **Writers** (`source/LGC_Core/sources/Writers/`, `source/LGC_Core/sources/LGCObjectWriters/`)
  cause most of the conflicts: keep the new code from `<NEW>` and translate its strings again.
- **Do not keep both sides of a hunk.** It leaves duplicated lines, for example a header column
  written twice (this happened with `"ID"` in `THLSRWriter` and the `OBSYV`...`RESYV` columns in
  `TCAMWriter`). The text-only check below finds them.
- **Version files** (`source/CMakeLists.txt`, `source/LGC_Core/LGCCore.cmake`): take the
  `<NEW>` side (`git checkout --ours -- <file>`; during a rebase "ours" is the new base) and
  redo the bump in step 3.
- **Submodules** (`lib/SurveyLib`, `lib/SUSoftCMakeCommon`): always the `<NEW>` commit. Check
  with `git diff <NEW> -- lib` (must be empty).
- Check every resolved file for encoding: files are UTF-8, with LF line endings.
- Continue with `git add <file>` and `git rebase --continue`. Stop with `git rebase --abort` if
  things go wrong; the branch goes back to how it was before.

```bash
# 3. Version bump, folded into the English commit
#    source/CMakeLists.txt           set (EXE_VERSION_PATCH "<patch>-eng")
#    source/LGC_Core/LGCCore.cmake   set (LGC_VERSION_PATCH "<patch>-eng")
git add source/CMakeLists.txt source/LGC_Core/LGCCore.cmake
git commit --amend -s -m "[SUS-2594] English version <NEW without v>-eng"
```

Both files must have the same version. If they differ, the executable and the library report
different versions.

## Checks Before Tagging

Run the snippets in Git Bash from the repository root, with `NEW`, `OLD` set, e.g.
`NEW=v2.12.0; OLD=v2.11.1`.

1. **One commit on top of `<NEW>`:**
   ```bash
   git log --oneline $NEW..eng/$NEW
   ```
2. **Text only.** Mask the strings and comments, then compare the code with `<NEW>`. Only the
   known code changes listed in [Translation Rules](#translation-rules) may show up. Anything
   else is a duplicated line, a lost line or a restructured block.
   ```bash
   mask() { sed -E 's#[\\].##g; s#"[^"]*"#S#g; s#//.*$##; s#getObsDescription(FR|EN)#getObsDescription#g' \
            | tr -d ' \t\r\n' | tr ';{}' '\n\n\n' | grep -v '^$'; }
   for f in $(git diff --name-only $NEW eng/$NEW -- source/LGC_Core); do
     d=$(diff <(git show $NEW:$f | mask) <(git show eng/$NEW:$f | mask))
     [ -n "$d" ] && { echo "== $f"; echo "$d"; }
   done
   ```
3. **Nothing lost in the rebase.** Compare the strings of the translated files with the previous
   English release. Only the version and the strings of new `<NEW>` code may differ:
   ```bash
   lits() { grep -oE '"[^"]*"' | sort -u; }
   for f in $(git diff --name-only $OLD $OLD-eng -- source/LGC_Core); do
     diff <(git show $OLD-eng:$f | lits) <(git show eng/$NEW:$f | lits) | grep '^[<>]' | sed "s#^#$(basename $f): #"
   done
   ```
4. **No French left.** New code from `<NEW>` is not translated by the rebase. Search for it:
   ```bash
   git diff $OLD..$NEW --stat -- source/LGC_Core/sources/Writers source/LGC_Core/sources/LGCObjectWriters
   git grep -n -I -E "MESURE|POINTS FIXES|CALAGE|[éèêàçù]" eng/$NEW -- source/LGC_Core/sources/Writers source/LGC_Core/sources/LGCObjectWriters
   ```
   `TChabaFileWriter.cpp` still has French text on purpose. Translate any new output strings
   and fold them in:
   ```bash
   git add <files>
   git commit --amend --no-edit
   ```
5. **Build and tests:**
   ```bash
   cmake --build build --config Release --target LGC LGC_Tests
   cd build/LGC_Tests/Release && ./LGC_Tests
   ```
   Tests that compare output text may need the English expected files. Do not change numerical
   expectations.
6. **Same results and same layout as French.** Run the same inputs with the French `<NEW>`
   executable and the English one, each in its own folder. Use inputs that cover all
   observation types and options: PDOR, FAUT, PUNC, SIMU, frames, observation IDs (e.g. from
   `lgccomparisontool/Data/1_LGCFiles/LGCInput/CompOK`). For each `.res`, `.err`, `.coo`:
   - same number of lines,
   - in table rows, every number at the same column and with the same value,
   - only label text differs. Single `LABEL : value` lines move with the label length; that is
     fine.

   The `.json` files must have the same keys.

   Compare executables built the same way (both from CI, or both local). A local build can give
   slightly different numbers than the CI build on badly conditioned networks (seen on a
   `*CONSI LIBR` file: 1 iteration vs 14). That is not a translation problem.
7. **Pre-commit passes:** `pre-commit run --from-ref $NEW --to-ref HEAD`. Fold any fixes in
   with `git commit --amend --no-edit`.
8. **CI rule.** Check that `windows64_release` in `.gitlab-ci.yml` still has the `rules:` for
   `-eng` tags. If `<NEW>` already contains it, nothing to keep there.

When all checks pass, delete the backup: `git branch -D eng/<NEW>-wip`.

## Publishing

If the branch was already pushed and you amended it since, push with
`git push --force-with-lease origin eng/<NEW>` (allowed until the tag exists). Then:

```bash
git push -u origin eng/<NEW>
git tag -a <NEW>-eng -m "LGC <NEW without v> English version"
git push origin <NEW>-eng
```

The tag triggers `windows64_release`, which builds the installer. Add the release to
[History](#history) as part of the next port. Do not amend a release that is already tagged.

## History

| English tag | Base tag | Date | Notes |
|-------------|----------|------|-------|
| `v2.11.0-eng` | `v2.11.0` | 2026-07-01 | First English release (8 commits) |
| `v2.11.1-eng` | `v2.11.1` | | Squashed to a single commit. PDOR layout and reliability terms aligned with the French output; duplicated `ID`/`OBSYV`... header columns from a merge conflict removed |
