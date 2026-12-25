#!/bin/bash
# Builds the Network scan add-on for the Veyon installed on this computer and packs it as a .deb.
# On Windows, use build.ps1.
# Needed after a Veyon upgrade: the add-on only fits the Veyon version it was built for.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)

installed=$(dpkg-query -W -f='${db:Status-Abbrev}${Version}' veyon 2>/dev/null || true)
if [[ $installed != ii* ]]; then
	echo "The 'veyon' package (the .deb from veyon.io) is not installed on this computer." >&2
	exit 1
fi
version=$(grep -oE '[0-9]+\.[0-9]+\.[0-9]+' <<<"$installed" | head -n1)
next=$(awk -F. '{ print $1 "." $2 "." $3 + 1 }' <<<"$version")
addon=$(sed -n 's/^project(veyon-network-scan VERSION \([0-9.]*\).*/\1/p' "$here/CMakeLists.txt")
# the same Veyon version needs another build on another system, such as ubuntu24.04
# shellcheck source=/dev/null
system=$(. /etc/os-release && echo "$ID$VERSION_ID")
echo "Installed Veyon: $version on $system"

missing=()
for package in g++ cmake ninja-build git qt6-base-dev libqca-qt6-dev; do
	[[ $(dpkg-query -W -f='${db:Status-Abbrev}' "$package" 2>/dev/null) == ii* ]] || missing+=("$package")
done
if ((${#missing[@]})); then
	echo "Installing what is needed to build: ${missing[*]}"
	sudo apt-get update
	sudo apt-get install -y "${missing[@]}"
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
echo "Downloading the Veyon $version sources (for their headers)..."
git -c advice.detachedHead=false clone --quiet --depth 1 --branch "v$version" \
	https://github.com/veyon/veyon.git "$work/veyon"

cmake -S "$here" -B "$work/build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
	-DVEYON_SOURCE_DIR="$work/veyon" -DVEYON_VERSION="$version" >/dev/null
cmake --build "$work/build"

pkg="$work/pkg"
library="$pkg/usr/lib/x86_64-linux-gnu/veyon/networkscan.so"
install -Dm644 "$work/build/networkscan.so" "$library"
strip --strip-unneeded "$library"
install -Dm644 "$here/README.md" "$pkg/usr/share/doc/veyon-network-scan/README.md"
mkdir -p "$pkg/DEBIAN"
cat >"$pkg/DEBIAN/control" <<EOF
Package: veyon-network-scan
Version: $addon+veyon$version+$system
Architecture: amd64
Maintainer: khammami <khammami@users.noreply.github.com>
Homepage: https://github.com/khammami/veyon-network-scan
Depends: veyon (>= $version), veyon (<< $next)
Section: education
Priority: optional
Description: Veyon add-on that finds the lab PCs on the network
 Veyon Master lists the computers running Veyon in the given address ranges,
 named and sorted into rooms by their Windows computer names.
EOF
chmod -R u=rwX,go=rX "$pkg"

deb="$here/veyon-network-scan_${addon}_veyon${version}_${system}_amd64.deb"
dpkg-deb --root-owner-group --build "$pkg" "$deb" >/dev/null
echo
echo "Built $deb"
echo "Install it with:  sudo apt install $deb"
