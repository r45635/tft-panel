#!/usr/bin/env bash
# Builds a release's files into dist/<tag>/, on the Mac or in CI (.github/workflows/release.yml),
# and checks that every board's built version is exactly <tag>. Publishes nothing.
#
#   tools/build-release.sh v0.1.0          (PIO=/path/to/pio if `pio` is not the one to use)
#
# Per board, <base> being the board's BOARD_ASSET: tft-panel (CrowPanel, the first board kept the
# plain name), tft-panel-waveshare-p4-7b, tft-panel-p4-s070-wba:
#   <base>-<tag>.bin          app image, installed over the air
#   <base>-<tag>.sha256       its SHA-256 ("<hex>  <file>"), checked before the image is committed
#   <base>-<tag>-factory.bin  bootloader + partitions + app, for a manual flash at the bootloader offset
# and dist/<tag>/site-fw/, the web installer's parts for tools/site.sh. See docs/RELEASING.md.
set -euo pipefail

tag="${1:-}"
[[ -n "$tag" ]] || { echo "usage: $0 <tag>" >&2; exit 2; }
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
pio="${PIO:-pio}"

# Every board gets a manifest of its own, named after its environment, and the install page asks
# which screen is connected: ESP Web Tools picks a build by chip family alone, and two of the three
# boards are ESP32-P4, so the chip cannot decide. Asking also stops a look-alike board with the
# same chip being handed firmware that leaves its screen dark.
# The VIEWE is built last: it shares the P4 framework with the Waveshare, so there is only one
# switch to the CrowPanel's custom_sdkconfig rebuild.
# env  asset-base  chip-family  bootloader-offset  label (underscores become spaces)
boards=(
    "crowpanel7 tft-panel ESP32-S3 0 Elecrow_CrowPanel_7.0in_(DIS08070H_V3.0)"
    "waveshare-p4-7b tft-panel-waveshare-p4-7b ESP32-P4 8192 Waveshare_ESP32-P4-WIFI6-Touch-LCD-7B"
    "p4-s070-wba tft-panel-p4-s070-wba ESP32-P4 8192 VIEWE_ESP32-P4_7in_(UEP4S070H1024V600C-WB-C)"
)
out="dist/$tag"
fw="$out/site-fw"
rm -rf "$out" && mkdir -p "$fw"
# Each board's files are copied right after its build: a pioarduino framework rebuild for the
# other environment can wipe .pio/build. Alternating environments makes it redo the CrowPanel's
# (custom_sdkconfig), whose first pass can fail on a missing .sconsign file: one retry.
for b in "${boards[@]}"; do
    read -r env base chip boot label <<<"$b"
    label="${label//_/ }"
    "$pio" run -e "$env" || "$pio" run -e "$env"
    version=$(grep -o '"v[^"]*"' src/generated/version.cpp | tr -d '"')
    [[ "$version" == "$tag" ]] || { echo "built version $version is not $tag" >&2; exit 1; }
    cp ".pio/build/$env/firmware.bin" "$out/$base-$tag.bin"
    cp ".pio/build/$env/firmware.factory.bin" "$out/$base-$tag-factory.bin"
    (cd "$out" && shasum -a 256 "$base-$tag.bin" > "$base-$tag.sha256")
    # Web installer: four parts, not the merged factory image, which fills the gap over NVS
    # (0x9000) with 0xFF and would wipe the Wi-Fi and settings of a panel being reinstalled.
    cp ".pio/build/$env/bootloader.bin" "$fw/$env-bootloader.bin"
    cp ".pio/build/$env/partitions.bin" "$fw/$env-partitions.bin"
    cp "$HOME/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin" "$fw/$env-boot_app0.bin"
    cp "$out/$base-$tag.bin" "$fw/"
    cat > "$fw/manifest-$env.json" <<MANIFEST
{
  "name": "TFT Panel ($label)",
  "version": "$tag",
  "new_install_prompt_erase": true,
  "builds": [
    { "chipFamily": "$chip", "parts": [
      { "path": "$env-bootloader.bin", "offset": $boot },
      { "path": "$env-partitions.bin", "offset": 32768 },
      { "path": "$env-boot_app0.bin", "offset": 57344 },
      { "path": "$base-$tag.bin", "offset": 65536 }
    ] }
  ]
}
MANIFEST
    python3 -c "import json,sys; json.load(open(sys.argv[1]))" "$fw/manifest-$env.json"
done
echo "built $out:"; ls -l "$out"
