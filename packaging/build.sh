#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j "${JOBS:-4}"
ctest --test-dir build --output-on-failure

mkdir -p dist
dir=build/Rationgeist.AppDir
rm -rf "$dir"
mkdir -p "$dir/usr/"{lib,bin,plugins/platforms,share/licenses}
cp packaging/rationgeist.desktop packaging/AppRun assets/rationgeist.png "$dir"
ln -s rationgeist.png "$dir/.DirIcon"
install -m755 -s build/rationgeist "$dir/usr/bin"
printf '[Paths]\nPrefix=..\nPlugins=plugins\n' > "$dir/usr/bin/qt.conf"
plugins=/usr/lib/x86_64-linux-gnu/qt6/plugins/platforms
cp "$plugins"/libq{xcb,offscreen}.so "$dir/usr/plugins/platforms/"
# Bundle Qt, its XCB helpers, and libraries whose ABI varies across distributions.
# Leave the host graphics drivers, session bus and system C libraries alone.
ldd build/rationgeist "$dir"/usr/plugins/platforms/*.so | awk '/=> \// {print $3}' | sort -u |
while read -r lib; do
    case "${lib##*/}" in
      libQt6*|libicu*|libpcre*|libdouble-conversion*|libmd4c*|libxcb-*|libX11-xcb*|libxkbcommon*|libb2*|libgomp*) ;;
      *) continue ;;
    esac
    cp -L "$lib" "$dir/usr/lib/"
    pkg=$(dpkg-query -S "$(realpath "$lib")" 2>/dev/null | head -1 | cut -d: -f1 || :)
    if [[ -z "$pkg" ]]; then
        pkg=$(dpkg-query -S "$lib" | head -1 | cut -d: -f1)
    fi
    cp -L "/usr/share/doc/$pkg/copyright" "$dir/usr/share/licenses/$pkg.txt"
done
cp /usr/share/common-licenses/{LGPL-*,GPL-*} LICENSE "$dir/usr/share/licenses/"
runtime=build/runtime-x86_64
if [[ ! -s "$runtime" ]]; then
    curl -fLSs --retry 3 -H 'Accept: application/octet-stream' \
        https://api.github.com/repos/AppImage/type2-runtime/releases/assets/657374641 -o "$runtime" ||
        curl -fLSs --retry 3 https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64 -o "$runtime"
fi
echo "617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46  $runtime" | sha256sum -c -
artifact=Rationgeist-x86_64.AppImage
mksquashfs "$dir" build/filesystem.squashfs \
    -noappend -all-root -no-progress -comp gzip -b 256K -processors "${JOBS:-4}"
cat "$runtime" build/filesystem.squashfs > "dist/$artifact"
chmod +x "dist/$artifact"
(cd dist && sha256sum "$artifact" > "$artifact.sha256")
du -h "dist/$artifact"

# AppImageLauncher 2.x intercepts static runtimes via binfmt_misc. The
# dynamically linked runtime can read its redirected file on these machines.
compat=build/compat-runtime-x86_64
if [[ ! -s "$compat" ]]; then
    curl -fLSs --retry 3 https://github.com/AppImage/AppImageKit/releases/download/13/obsolete-runtime-x86_64 -o "$compat"
fi
echo "328e0d745c5c6817048c27bc3e8314871703f8f47ffa81a37cb06cd95a94b323  $compat" | sha256sum -c -
# Identify the runtime independently of any user-chosen AppImage filename.
touch "$dir/usr/bin/.compat"
mksquashfs "$dir" build/compat.squashfs \
    -noappend -all-root -no-progress -comp gzip -b 256K -processors "${JOBS:-4}"
rm "$dir/usr/bin/.compat"
artifact=Rationgeist-x86_64-compat.AppImage
cat "$compat" build/compat.squashfs > "dist/$artifact"
chmod +x "dist/$artifact"
(cd dist && sha256sum "$artifact" > "$artifact.sha256")
