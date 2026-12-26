#!/usr/bin/env bash
# Builds Super Mario Strikers Ultra (G4QEJ8) from the USA disc. See README.md.
# Usage: ./strikers.sh setup                     fetch the tools and third-party art
#        ./strikers.sh build|run|publish|rvz     build/Super Mario Strikers Ultra [G4QEJ8].iso, and play or copy it
#        ./strikers.sh sd                        the SD card ZIP in build/: boot.dol, meta.xml and icon.png
#        ./strikers.sh reference|decomp          fetch the decompilation; decomp also builds it to check the match
#        ./strikers.sh same [commit] [--diff <function> ...]   check the DOL is unchanged
#        ./strikers.sh same --disc [--keep]      check the ISO is the same as the one kept with --keep
#        GECKOKIT_DEBUG=1 ./strikers.sh build    a debug build, with ULTRA_ASSERT and ULTRA_EVENT
#        ./strikers.sh test [scenario ...]       tests/dolphin_test.py on a debug build
#        ./strikers.sh dol [scenario ...] [--sd] [--wii]   the same scenarios on boot.dol with the retail disc, or an
#                                                image of it on an SD card; in GameCube or Wii mode
#        ./strikers.sh stress [run ...]          tests/stress.py
set -euo pipefail

source "$(dirname "$0")/geckokit/env.sh"

strikers_iso="$iso/Super Mario Strikers (USA).iso"     # your own Redump dump
strikers_md5=8788cfdf60258c975fcb8632eb295f58
strikers_ultra_iso="$build/Super Mario Strikers Ultra [G4QEJ8].iso"
out="$build/ultra"
art="$out/art"
layer="$out/disc"
version="$(cat "$root/ultra/version.txt")"
sd_file="$build/Super Mario Strikers Ultra SD Card v$version.zip"
app=apps/strikersu                      # boot.dol's folder on a card, where Swiss and the Homebrew Channel look

usage() {
  echo "usage: ./strikers.sh setup|build|run|publish|rvz|sd|reference|decomp"
  echo "       ./strikers.sh test|dol [scenario ...]"
  echo "       ./strikers.sh stress [run ...]"
  echo "       ./strikers.sh same [commit] [--diff <function> ...]"
  echo "       ./strikers.sh same --disc [--keep]"
  exit 1
}
case "${1:-}" in
  setup|build|run|publish|rvz|sd|reference|decomp) [ $# -eq 1 ] || usage ;;
  same|test|dol|stress) ;;
  *) usage ;;
esac

# Converts our images to C headers in $art. The title screen's CMPR encode is slow, so it is cached.
strikers_art() {
  local dmn="$art/MainUI.Dmn"
  mkdir -p "$art"
  py -m geckokit.disc read "$strikers_iso" files/art/fe/MainUI.Dmn "$dmn"
  py "$root/ultra/title_screen.py" "$dmn" "$art"
  py "$root/ultra/title_art.py" "$dmn" "$art"
  py "$root/ultra/buttons.py" "$dmn" "$art"
  py "$root/ultra/crash_art.py" "$art"
  py "$root/ultra/pack.py" names "$strikers_iso" "$art"
  py "$root/ultra/lost_stadium.py" "$strikers_iso" "$art"
}

# Builds boot.dol (ultra/loader/ plus our code), which starts the retail disc; --gamecube for Dolphin's GameCube mode
boot_dol() {
  py "$root/ultra/boot_dol.py" "$out/ultra.bin" "$strikers_iso" "$1" "$root/mods/fatfs" "$app" "${@:2}"
}

# Each step writes the files it changes to $layer, on top of the retail disc. $out/built holds GECKOKIT_DEBUG and has
# the start time of the last build, so the build is skipped until a source or the compiler changes or the other kind of
# build is asked for.
build_strikers() {
  check_iso "$strikers_iso" "$strikers_md5"
  py -m geckokit.fetch "$root/third-party.json"
  local built="$out/built" started="$out/started"
  if [ -f "$strikers_ultra_iso" ] && [ -f "$out/symbols.json" ] && [ -f "$out/boot.dol" ] && [ -f "$built" ] &&
    [ "$(cat "$built")" = "${GECKOKIT_DEBUG:-}" ] &&
    ! stale "$built" "$root/ultra" "$root/strikers.sh" "$geckokit" "$tools/devkitPPC/version" "$root/third-party.json" \
      "$strikers_iso"
  then
    echo "ok: $strikers_ultra_iso, nothing changed"
    return
  fi
  mkdir -p "$out"
  touch "$started"
  rm -f "$built"
  rm -rf "$layer"
  mkdir -p "$layer/sys"
  strikers_art
  py -m geckokit.disc read "$strikers_iso" sys/main.dol "$out/retail.dol"
  py "$root/ultra/dol_patch.py" "$out/retail.dol" "$art" "$layer/sys/main.dol" "$out/symbols.json" "$out/ultra.bin"
  boot_dol "$out/boot.dol"
  # boot.dol's Homebrew Channel entry and icon; ahb_access keeps the drive, the SD card and the pads usable in Wii mode
  sed "s/\$version/$version/" "$root/ultra/meta.xml" > "$out/meta.xml"
  py "$root/ultra/banner.py" --icon "$out/icon.png"
  py "$root/ultra/banner.py" "$strikers_iso" "$layer"
  py "$root/ultra/sort_samples.py" "$strikers_iso" "$layer"
  py "$root/ultra/pack.py" files "$strikers_iso" "$layer"
  py "$root/ultra/disc_order.py" "$out/disc_order.txt"
  py "$root/ultra/iso.py" "$strikers_iso" "$(native_path "$strikers_ultra_iso")" "$layer" \
    "$(native_path "$out/disc_order.txt")"
  echo "${GECKOKIT_DEBUG:-}" > "$built"
  touch -r "$started" "$built"
  echo "ok: $strikers_ultra_iso"
}

case "$1" in
  setup)
    "$geckokit/setup.sh" devkit dolphin dolphin-scripting
    py -m geckokit.fetch "$root/third-party.json" ;;
  reference)
    fetch_reference yannicksuter/smstrikers-decomp:smstrikers-decomp ;;
  decomp)
    decomp="$reference/smstrikers-decomp"
    if [ ! -d "$decomp" ]; then
      fetch_reference yannicksuter/smstrikers-decomp:smstrikers-decomp
    fi
    if ! command -v ninja > /dev/null; then
      echo "no ninja: brew install ninja, or winget install Ninja-build.Ninja" >&2
      exit 1
    fi
    check_iso "$strikers_iso" "$strikers_md5"
    # The decomp reads the disc from orig/G4QE01; a hard link saves 650 MB
    mkdir -p "$decomp/orig/G4QE01"
    if [ ! -e "$decomp/orig/G4QE01/strikers.iso" ]; then
      ln "$strikers_iso" "$decomp/orig/G4QE01/strikers.iso" 2> /dev/null \
        || cp "$strikers_iso" "$decomp/orig/G4QE01/strikers.iso"
    fi
    cd "$decomp"
    py configure.py --version G4QE01
    ninja ;;
  build)
    build_strikers ;;
  run)
    # Your regular Dolphin with your own settings
    build_strikers
    dolphin_settings "$root/dolphin/G4QEJ8.ini" "$dolphin_user"
    "$dolphin" -b -e "$(native_path "$strikers_ultra_iso")" & ;;
  publish)
    no_debug_build
    build_strikers
    publish_iso "$strikers_ultra_iso" "$version" "$out" ;;
  sd)
    build_strikers
    py "$root/ultra/sd_card.py" "$out" "$app" "$sd_file" ;;
  rvz)
    build_strikers
    dolphin_settings "$root/dolphin/G4QEJ8.ini" "$dolphin_user"
    test_rvz "$strikers_ultra_iso" "$version" "$out" ;;
  same)
    if [ "${2:-}" = --disc ]; then
      build_strikers
      py -m geckokit.disc.same "$(native_path "$strikers_ultra_iso")" "$(native_path "$out/baseline.txt")" "${@:3}"
    else
      check_iso "$strikers_iso" "$strikers_md5"
      strikers_art
      py -m geckokit.code.same "$root/ultra" ultra.c.s "$strikers_iso" "${@:2}" -- "$art"
    fi ;;
  test|dol|stress)
    # Debug builds go to their own folder and leave the regular build alone
    export GECKOKIT_DEBUG=1
    out="$out/test"
    art="$out/art"
    layer="$out/disc"
    strikers_ultra_iso="$out/test.iso"
    mkdir -p "$out"
    build_strikers
    if [ "$1" = dol ]; then
      # Dolphin starts a DOL in GameCube mode only if it has no Wii code
      dol="$out/boot-gamecube.dol"
      if [[ " ${*:2} " = *" --wii "* ]]; then
        dol="$out/boot.dol"
        boot_dol "$dol"
      else
        boot_dol "$dol" --gamecube
      fi
      py "$root/tests/dolphin_test.py" "$(native_path "$strikers_iso")" "$out/symbols.json" "$out/runs" "${@:2}" \
        --dol "$(native_path "$dol")"
    else
      script=dolphin_test
      [ "$1" = test ] || script=stress
      py "$root/tests/$script.py" "$(native_path "$strikers_ultra_iso")" "$out/symbols.json" "$out/runs" "${@:2}"
    fi ;;
esac
