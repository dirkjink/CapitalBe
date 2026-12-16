#!/usr/bin/env bash
# Packs the Linux program of a build of the preset "app" into
# capitalbe-<version>-linux-x86_64.tar.gz: the executable (its debug
# information stripped; the build is the one the CI tests and checks for
# reproducibility), what it loads
# from beside itself (translations, help, Haiku's icons), the README and
# changelog, and the license texts of everything in it - CapitalBe, NewGUI
# with its fonts and icons, and the vcpkg libraries linked statically.
#
# Reproducible: entries sorted, the time of the commit (SOURCE_DATE_EPOCH,
# the commit time if unset), owner root, permissions normalized, gzip
# without name and time. The same build gives the same bytes.
#
# Usage: .github/scripts/package-linux.sh <build-dir> <version> <output-dir>
#
# <build-dir> is the preset's build directory (build/app); the program and
# its data are in the package's directory below it (capitalbe/). A tag from
# before the migration to the P1204R0 layout (v3.0.0-rc, v3.0.0) has them in the
# build directory itself, which a backfill (release.yml) still finds.

set -euo pipefail

build=$1
version=$2
out=$3
name="capitalbe-$version-linux-x86_64"
epoch=${SOURCE_DATE_EPOCH:-$(git log -1 --format=%ct)}

staging=$(mktemp -d)
trap 'rm -rf "$staging"' EXIT
root="$staging/$name"
mkdir -p "$root/licenses/vcpkg"

program=$build/capitalbe
if [ ! -x "$program/CapitalBe" ] && [ -x "$build/CapitalBe" ]; then
	program=$build
fi
cp "$program/CapitalBe" "$root/"
strip --strip-debug "$root/CapitalBe"
cp -r "$program/locale" "$program/documentation" "$program/icons" "$root/"
cp README.md CHANGELOG "$root/"

cp LICENSE "$root/licenses/CapitalBe.txt"
cp external/NewGUI/LICENSE "$root/licenses/NewGUI.txt"
cp external/NewGUI/libngui/data/fonts/OFL.txt "$root/licenses/fonts-Noto-OFL.txt"
cp external/NewGUI/libngui/data/fonts/LICENSE-Liberation.txt "$root/licenses/fonts-Liberation.txt"
cp external/NewGUI/libngui/data/fonts/README.md "$root/licenses/fonts-README.md"
cp external/NewGUI/libngui/data/icons/haiku/README.md "$root/licenses/icons-Haiku-README.md"
# The vcpkg ports, without the helpers that only build (as vcpkg-sbom.py)
for copyright in "$build"/vcpkg_installed/x64-linux/share/*/copyright; do
	port=$(basename "$(dirname "$copyright")")
	case "$port" in
		vcpkg-* | pkgconf) continue ;;
	esac
	cp "$copyright" "$root/licenses/vcpkg/$port.txt"
done

mkdir -p "$out"
tar --sort=name --mtime="@$epoch" --owner=0 --group=0 --numeric-owner \
	--mode='u+rwX,go+rX,go-w' --format=gnu -C "$staging" -cf - "$name" \
	| gzip -9n > "$out/$name.tar.gz"
echo "wrote $out/$name.tar.gz"
