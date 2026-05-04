# Maintainer: Francesco12o <https://github.com/Francesco12o>
pkgname=apm
pkgver=0120.0.09.1
pkgrel=1
epoch=0
pkgdesc="APM â AUR Package Manager coded in C and Ruby (ApmCC+ project)"
arch=('x86_64' 'aarch64')
url="https://github.com/Francesco12o/ApmCC"
license=('MIT')
depends=('curl' 'git' 'ruby')
makedepends=('gcc' 'make' 'libcurl-gnutls')
optdepends=('sudo: needed for system-wide package installation')
provides=('aur-package-manager')
conflicts=()
backup=()
options=('!strip')
install=

source=("$pkgname-$pkgver.tar.gz")
sha256sums=('SKIP')

# For local development without a real tarball, copy sources directly
prepare() {
    # If building via build.sh in the same directory, the src/ is already there
    true
}

build() {
    # build.sh already placed sources in the current directory
    cd "$startdir"
    make release
}

package() {
    cd "$startdir"
    make install DESTDIR="$pkgdir" PREFIX=/usr
    # Install license
    install -Dm644 LICENSE.md "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
    # Install README
    install -Dm644 README.md  "$pkgdir/usr/share/doc/$pkgname/README.md"
}
