#!/usr/bin/env bash
set -euo pipefail
if [[ -x $HOME/.local/bin/hyprbar-extended ]]; then
    "$HOME/.local/bin/hyprbar-extended" uninstall
else
    echo "No managed installation found"
fi
