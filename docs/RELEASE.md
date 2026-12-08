# Releases

A release is the whole workspace at a tag `vX.Y.Z` on `newgui`. The workflow
`.github/workflows/release.yml` attaches four assets to the GitHub release:
the source archive, the program for Linux, the SBOM and a signed SLSA
provenance of the three.

## Making a release

1. **Version commit** (by pull request): set the version in the top-level
   `CMakeLists.txt`, `project(capitalbe-workspace VERSION X.Y.Z ...)`, in
   `vcpkg.json` (`version-semver`) and in the package,
   `capitalbe/CMakeLists.txt` (`project(capitalbe VERSION X.Y.Z ...)`,
   which the program shows as its version). The release workflow stops if
   the first two do not match the tag; a pre-release tag `vX.Y.Z-rc.N`
   releases the version `X.Y.Z`.
2. **Release** on GitHub with the tag `vX.Y.Z` on the merged commit in
   `newgui`. The workflow builds from the tag:
   - `capitalbe-X.Y.Z.tar.gz`, the source archive: `git archive` of the
     workspace plus the contents of NewGUI (`external/NewGUI`), which
     GitHub's own *Source code* archives leave empty
     (`.github/scripts/source-archive.sh`,
     [THIRD_PARTY.md](THIRD_PARTY.md#recipes));
   - `capitalbe-X.Y.Z-linux-x86_64.tar.gz`: the program for Linux, the
     build of the preset `app` that the CI tests and checks for
     reproducibility, its debug information stripped, with the
     translations, the help and Haiku's icons beside it, the README, the
     changelog and, under `licenses/`, the license texts of CapitalBe,
     NewGUI with its fonts and icons and the vcpkg libraries linked into it
     (`.github/scripts/package-linux.sh`). Built on Ubuntu 24.04, it needs
     glibc 2.38 and the libstdc++ of GCC 13 or newer (Ubuntu 24.04,
     Debian 13, Fedora 39 or later), libEGL and libGLESv2 (libglvnd) and an
     X11 or Wayland session;
   - `capitalbe-X.Y.Z.spdx.json`, the SBOM of the shipped dependencies and
     NewGUI ([VCPKG.md](VCPKG.md#sbom-and-vulnerability-scan));
   - `capitalbe-X.Y.Z.intoto.jsonl`, the SLSA provenance of the three,
     signed via Sigstore by the SLSA generator.

   The names carry the full version of the tag without `v`, for a
   pre-release e.g. `capitalbe-3.0.0-rc.tar.gz`; so does the prefix inside
   the archive.

## Reproducibility

All timestamps come from the tagged commit (`SOURCE_DATE_EPOCH`), and the
workflow builds the source archive and the program's archive twice and
compares the bytes. Every copy of the source archive can be rebuilt and
checked against the release asset:

```sh
git switch --detach vX.Y.Z && git submodule update --init --recursive
.github/scripts/source-archive.sh capitalbe-X.Y.Z check.tar.gz && sha256sum check.tar.gz
gh release download vX.Y.Z --pattern 'capitalbe-X.Y.Z.tar.gz' --output - | sha256sum
```

For the tags from before the migration to this layout (v3.0.0-rc, v3.0.0), the
script gives the same bytes as the commands that release used.

The program built from the sources is reproducible as well: the same
sources and compiler give the same bytes, wherever the sources lie
(`-ffile-prefix-map` and `-Wdate-time` of the preset `app`,
[CONVENTION.md](https://github.com/dirkjink/CapitalBe/blob/newgui/CONVENTION.md#2-language-standards-compilers-warnings)).
The job "Reproducible" of the Build workflow builds it twice at different
paths and compares.

## Verifying the provenance

With [slsa-verifier](https://github.com/slsa-framework/slsa-verifier):

```sh
slsa-verifier verify-artifact capitalbe-X.Y.Z.tar.gz \
  --provenance-path capitalbe-X.Y.Z.intoto.jsonl \
  --source-uri github.com/dirkjink/CapitalBe --source-tag vX.Y.Z
```

The SLSA generator is referenced by its tag, not by a commit SHA like every
other action: its trusted builder supports only tag references. Scorecard's
Pinned-Dependencies check flags this one reference on purpose.

## Backfilling a release

An asset added to the workflow after a release was made can be added to that
release by starting the Release workflow by hand on `newgui` with the
release's tag:

```sh
gh workflow run release.yml --ref newgui -f tag=v3.0.0
```

It builds from the tag with the scripts of `newgui` (packaging and source
archive) and replaces the assets with `--clobber`; the source archive and
the SBOM come out byte-identical, so their published provenance stays
valid. The run's own provenance names the branch `newgui` as its source, not
the tag. The workflow therefore does not attach it, and it does not replace
the published one: it is the run's artifact
`capitalbe-<version>-backfill.intoto.jsonl`. Attach it under the name of
the new asset and verify with `--source-branch newgui`:

```sh
gh run download <run-id> -n capitalbe-3.0.0-backfill.intoto.jsonl
mv capitalbe-3.0.0-backfill.intoto.jsonl capitalbe-3.0.0-linux-x86_64.intoto.jsonl
slsa-verifier verify-artifact capitalbe-3.0.0-linux-x86_64.tar.gz \
  --provenance-path capitalbe-3.0.0-linux-x86_64.intoto.jsonl \
  --source-uri github.com/dirkjink/CapitalBe --source-branch newgui
gh release upload v3.0.0 capitalbe-3.0.0-linux-x86_64.intoto.jsonl
```

v3.0.0 got its Linux program this way (run 46727325366); its release notes
say so.
