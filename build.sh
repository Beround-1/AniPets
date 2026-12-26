#!/bin/zsh
set -eu
cd "${0:A:h}"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
app="$stage/AniPets.app"
icons="$stage/AppIcon.iconset"
mkdir -p "$app/Contents/"{MacOS,Resources} "$icons" dist
for size in 16 32 128 256 512; do
    sips -z $size $size Assets/AppIcon.png --out "$icons/icon_${size}x${size}.png" >/dev/null
    sips -z $((size*2)) $((size*2)) Assets/AppIcon.png --out "$icons/icon_${size}x${size}@2x.png" >/dev/null
done
iconutil -c icns "$icons" -o "$app/Contents/Resources/AppIcon.icns"
cp Resources/{index.html,cat.js,yarn.js,desktop.js} LICENSE "$app/Contents/Resources/"
cp Info.plist "$app/Contents/"
arch=$(uname -m)
xcrun swiftc -O -target "$arch-apple-macosx14.0" main.swift -o "$app/Contents/MacOS/AniPets"
strip -x "$app/Contents/MacOS/AniPets"
xattr -cr "$app"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
ditto -c -k --norsrc --noextattr --keepParent "$app" "$stage/AniPets.zip"
mv "$stage/AniPets.zip" "dist/AniPets-macOS-$arch.zip"
ditto --norsrc --noextattr "$app" "dist/AniPets.app"
codesign --verify "dist/AniPets.app"
