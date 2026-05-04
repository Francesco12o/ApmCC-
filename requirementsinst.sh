#!/usr/bin/env bash
# requirementsinst.sh â ApmCC+ Dependency Installer
# Author: Francesco12o  License: MIT
# Run this if you want to install only the build/runtime dependencies.

set -euo pipefail

BOLD='\033[1m'; NC='\033[0m'; G='\033[1;92m'; Y='\033[1;93m'; R='\033[1;91m'

echo -e "\n${BOLD}ApmCC+ â Dependency Installer${NC}\n"

if [ ! -f /etc/arch-release ]; then
    echo -e "${Y}Warning: This does not appear to be Arch Linux.${NC}"
fi

if ! command -v pacman &>/dev/null; then
    echo -e "${R}Error: pacman not found. Is this Arch Linux?${NC}" >&2
    exit 1
fi

PKGS=(base-devel git curl ruby libcurl-gnutls)
echo -e "Installing: ${PKGS[*]}"
sudo pacman -S --needed --noconfirm "${PKGS[@]}"
echo -e "\n${G}All dependencies installed.${NC}\n"
