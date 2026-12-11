#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tag=${1:?Pass a vMAJOR.MINOR.PATCH tag}
[[ $tag =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]]
mkdir -p dist
install -m755 hyprbar-extended.so dist/
hash=$(sha256sum dist/hyprbar-extended.so | cut -d' ' -f1)
sed -e "s/@TAG@/$tag/g" -e "s/@BINARY@/$hash/g" packaging/install.sh.in >dist/install.sh
chmod 755 dist/install.sh
install -m755 packaging/uninstall.sh dist/
cd dist
bash -n install.sh
sha256sum hyprbar-extended.so install.sh uninstall.sh > SHA256SUMS
sha256sum -c SHA256SUMS
