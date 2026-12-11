#!/usr/bin/env bash
# Run only in the disposable Arch build container.
set -euo pipefail
test -e /.dockerenv
echo 'Server = https://stable-mirror.omarchy.org/$repo/os/$arch' >/etc/pacman.d/mirrorlist
pacman -Syu --noconfirm --needed base-devel hyprland curl openssl
# Use Arch packages for dependencies, then put the tested Omarchy headers first.
mkdir -p /tmp/headers
cd /tmp/headers
curl -fsSL --retry 3 https://pkgs.omarchy.org/stable/x86_64/hyprland-0.57.2-12.1-x86_64.pkg.tar.zst -o hypr.pkg
echo '6ec9f3d8acb75b8328aafa38c56b4897e875259e9d954b893c7d983b7231428a  hypr.pkg' | sha256sum -c -
bsdtar -xf hypr.pkg usr/include/hyprland usr/share/pkgconfig/hyprland.pc
sed -i 's|^prefix=.*|prefix=/tmp/headers/usr/include|' usr/share/pkgconfig/hyprland.pc
export PKG_CONFIG_PATH=/tmp/headers/usr/share/pkgconfig
cd /src
make -B
packaging/package.sh "$1"
