# Releasing

A release is a git tag `vX.Y.Z` on `main` with three assets per supported screen on its GitHub
release, plus the web installer on GitHub Pages. Panels in the field update from the **latest** (non-pre-release)
GitHub release, so publishing one ships it to everyone: test it on a panel first.

```bash
tools/release.sh v0.2.0 "What changed, for users"            # all the way
tools/release.sh --draft v0.2.0 "What changed, for users"    # stop at the draft, test an image
tools/release.sh --publish v0.2.0 "What changed, for users"  # then publish that draft
```

The firmware is built by CI, not on the Mac. The script refuses a dirty tree, a branch other than
`main`, an unpushed `main` or an existing tag. It then:

1. tags `main` and pushes the tag. `.github/workflows/release.yml` builds each board with
   `tools/build-release.sh`, checks that the built version is exactly the tag, and makes a
   **draft** release with the nine assets. A draft is invisible to the panels: they install the
   latest *published* release;
2. waits for that run and downloads its files into `dist/<tag>/`, per board, with `<base>` = the
   board's `BOARD_ASSET`: `tft-panel` for
   the CrowPanel (the first board kept the plain name, which its panels already look for),
   `tft-panel-waveshare-p4-7b` for the Waveshare, `tft-panel-p4-s070-wba` for the VIEWE:
   - `<base>-<tag>.bin` — app image, what the panels install over the air;
   - `<base>-<tag>.sha256` — `<hex>  <file>`; the panel compares it before committing the image;
   - `<base>-<tag>-factory.bin` — bootloader + partition table + app (PlatformIO's
     `firmware.factory.bin`), for a manual flash at the bootloader offset (0x0 on the S3, 0x2000 on the P4);
3. publishes the draft with the notes (`--draft` stops before this: upload
   `dist/<tag>/<base>-<tag>.bin` to a panel through its upload page first, below);
4. publishes the website with `tools/site.sh` (landing page, user guide rendered from
   `docs/USER_GUIDE.md`, installer page): an orphan `gh-pages` commit with the HTML,
   one `manifest-<env>.json` **per board** and, per board, its bootloader, partition table,
   `boot_app0` and app — latest version only,
   so binaries never pile up in git. Four parts rather than the merged factory image: the merged
   image fills the NVS area (0x9000) with 0xFF and would wipe a reinstalled panel's Wi-Fi and
   settings (the installer's own "erase" choice still wipes everything for a fresh start).

GitHub Pages serves `gh-pages` at <https://r45635.github.io/tft-panel/>. To publish doc changes
without a release, run `tools/site.sh` alone: it keeps the firmware already on the site. ESP Web Tools needs the
image on the same origin (release assets have no CORS headers), hence the copy there. It flashes
at 115200 baud, which the CrowPanel's CH340 handles (921600 fails on that board); version 10.4 is
the first that knows the ESP32-P4.

Building both environments one after the other makes pioarduino redo the CrowPanel's framework
rebuild (its `custom_sdkconfig`), and that first pass can fail on a missing `.sconsign` file:
`tools/build-release.sh` retries once, and copies each board's files right after its build.

If the CI build fails, the tag is already pushed: fix `main`, delete the tag
(`git push origin :refs/tags/vX.Y.Z && git tag -d vX.Y.Z`) and any draft, and run it again.
Without CI, `tools/build-release.sh vX.Y.Z` builds the same files on the Mac (after `git tag`);
`gh release create` and `tools/site.sh dist/vX.Y.Z/site-fw` finish by hand.
Run by hand from the Actions tab, `release.yml` is a dry run: the release files of a branch as an
artifact, nothing published.

## What a panel does with it

- 30 s after boot and every 24 h it reads `releases/latest`. A tag greater than its own
  `FW_VERSION` (a dev build `vX.Y.Z-n-gsha` counts as `vX.Y.Z`) with both assets shows the badge.
- Install: SHA-256 of the stream must match the `.sha256` asset, else nothing is committed.
- First boot of the new image: confirmed once Wi-Fi is up and the companion answers; if not
  within 3 minutes, the bootloader rolls back to the previous image.

## Testing an update without publishing

The local upload page exercises the same install and rollback path as a GitHub update:

1. `GET http://tft-panel-xxxx.local/update` (or the panel's IP) — the panel shows a 6-digit code.
2. `curl -F firmware=@.pio/build/<env>/firmware.bin "http://<panel>/update?code=<code>"`
   (~30 s for 1.8 MB). The log shows `first boot of …: rollback in 3 min…`, then `confirmed working`.
3. Rollback: put `#define OTA_TEST_NEVER_HEALTHY 1` at the top of `src/net/ota.cpp` (temporarily —
   `PLATFORMIO_SRC_BUILD_FLAGS` did not reach it), build, upload: after 3 min the log shows
   `never got healthy` and the panel boots the previous image, without the "first boot" line.
   Verified 2026-11-07.

The GitHub download path (TLS stream + SHA-256) needs a real release: build with an older
version, `TFT_FW_VERSION=v0.1.0-test pio run -e <env> -t upload`, then console `ota check` and
`ota install`. Verified 2026-11-07 with v0.1.1 (the first real release, v0.1.0, had a broken
check: always test a release this way before announcing it).

## Waveshare P4 specifics

- The P4 image embeds the ESP32-C6 coprocessor firmware (`assets/hosted/esp32c6.bin`, not in git):
  `tools/hosted_fw.py` downloads it at build time and checks its pinned SHA-256.
- The P4 receives the whole update into PSRAM before writing it (flash writes stall its Wi-Fi link).
  v0.1.11 did not, so a P4 on v0.1.11 cannot update itself: it needs the web installer once.

## Rules

- The partition tables (`partitions.csv`, `partitions_p4.csv`) are final: an OTA cannot change them.
- No credentials, companion address or lyrics in a release (settings live in NVS only).
- Releases are built by CI with the same pinned platform and PlatformIO 6.2.0 (not 6.2.0.post1,
  which makes pioarduino uninstall itself: `CLAUDE.md`). The Mac builds for testing only.
