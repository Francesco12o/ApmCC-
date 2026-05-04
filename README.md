# APM â AUR Package Manager  |  ApmCC+

**ApmCC+ Letsmake Version-0120.0.09.1-SDK-18+**

> A smart, minimal AUR package manager coded in C and Ruby for Arch Linux.
> Made by [Francesco12o](https://github.com/Francesco12o).

---

## What is APM?

APM is a command-line AUR helper built in **C** (core logic + HTTP + parsing)
and **Ruby** (search helper, dependency resolver). It wraps `makepkg` and
`pacman` to give you a clean, fast interface for installing and updating
packages from the Arch User Repository.

---

## Requirements

| Dependency      | Purpose                          |
|-----------------|----------------------------------|
| `gcc` / `make`  | Compile the C source             |
| `libcurl`       | HTTP requests to AUR RPC API     |
| `git`           | Clone AUR package repositories   |
| `ruby`          | Search helper and dep resolver   |
| `base-devel`    | Required by `makepkg`            |
| `sudo`          | Privileged package installation  |

Install all at once:

```bash
sudo pacman -S --needed base-devel git curl ruby libcurl-gnutls
```

---

## Build & Install

```bash
# Build using the included build script (recommended)
chmod +x build.sh
./build.sh

# Or build manually
make
sudo make install
```

---

## Usage

```
apm                     Show info banner
apm install <pkg>       Search AUR and install a package
apm update              Update all packages (native + AUR)
apm remove  <pkg>       Remove an installed package
apm search  <query>     Search AUR for packages
apm info    <pkg>       Show detailed package info
apm list                List AUR packages installed by APM
apm clean               Clean build cache
apm -V                  Print version string
apm -H                  Show help page
```

### Options

```
--noconfirm     Skip all confirmation prompts
--verbose       Print extra diagnostic output
--quiet         Suppress non-essential output
--dry-run       Show what would happen, do nothing
--aur-only      Only touch AUR packages (skip pacman)
--force         Reinstall even if already up to date
--skippgpcheck  Pass --skippgpcheck to makepkg
--nocolor       Disable ANSI colour output
```

---

## Examples

```bash
apm install yay
apm install google-chrome --noconfirm
apm update
apm search visual-studio-code
apm info spotify
apm remove spotify
apm list
apm clean
```

---

## Project Structure

```
ApmCC+/
âââ src/
â   âââ apm.h         Main header â types, constants, prototypes
â   âââ main.c        Entry point, argument parsing, dispatch
â   âââ utils.c       Terminal output, prompts, string helpers
â   âââ aur.c         AUR RPC API, HTTP, JSON parsing, URL encode
â   âââ install.c     Package install, AUR clone, makepkg, deps
â   âââ update.c      Update native + AUR packages, version compare
âââ scripts/
â   âââ aur_search.rb Ruby AUR search helper (standalone / called by C)
â   âââ deps.rb       Recursive dependency resolver in Ruby
âââ obj/              Compiled object files (.o)
âââ Makefile          Build system
âââ PKGBUILD          Arch makepkg package descriptor
âââ README.md         This file
âââ LICENSE.md        MIT License
âââ requirementsinst.sh  Dependency installer
âââ build.sh          All-in-one build script
```

---

## How it works

1. **`apm install <pkg>`** calls the AUR RPC v5 API via `libcurl`
2. Results are parsed from JSON using a minimal hand-written parser (no deps)
3. You pick from the numbered list and confirm
4. APM clones the PKGBUILD from `https://aur.archlinux.org/<pkg>.git`
5. `makepkg -si` builds and installs the package
6. APM records the installed package in `/var/lib/apm/installed.db`

---

## License

MIT â see `LICENSE.md`

---

> !!!: if you're not using Arch Linux this may not work
> !: made by Francesco12o on Github
