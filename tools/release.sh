#!/usr/bin/env bash
# Publishes a TFT Panel release. The firmware is built by CI, not on this Mac:
#
#   tools/release.sh v0.1.0 "Short release notes"            tag, CI build, publish, website
#   tools/release.sh --draft v0.1.0 "Short release notes"    stop at the draft, to test its image
#   tools/release.sh --publish v0.1.0 "Short release notes"  publish a draft made with --draft
#
# 1. Tags main and pushes the tag. .github/workflows/release.yml builds the three boards
#    (tools/build-release.sh), checks the version is the tag and makes a DRAFT release with the
#    nine assets: a draft is invisible to the panels, which install the latest published release.
# 2. Waits for that run and downloads its files into dist/<tag>/ (the images, to test one first).
# 3. Publishes the draft with the notes, then the website (tools/site.sh) with the CI-built
#    installer parts. Publishing ships the update to every panel. See docs/RELEASING.md.
set -euo pipefail

mode=full
case "${1:-}" in --draft) mode=draft; shift ;; --publish) mode=publish; shift ;; esac
tag="${1:-}"
notes="${2:-}"
[[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "usage: $0 [--draft|--publish] vX.Y.Z \"notes\"" >&2; exit 2; }
[[ -n "$notes" ]] || { echo "release notes are required" >&2; exit 2; }

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
repo="r45635/tft-panel"

if [[ "$mode" != publish ]]; then
    [[ -z "$(git status --porcelain)" ]] || { echo "working tree not clean" >&2; exit 1; }
    [[ "$(git rev-parse --abbrev-ref HEAD)" == "main" ]] || { echo "release from main only" >&2; exit 1; }
    git fetch -q origin main
    [[ "$(git rev-parse HEAD)" == "$(git rev-parse origin/main)" ]] || { echo "main is not pushed / up to date" >&2; exit 1; }
    if git rev-parse -q --verify "refs/tags/$tag" >/dev/null; then echo "tag $tag already exists" >&2; exit 1; fi
    git tag -a "$tag" -m "TFT Panel $tag"
    git push -q origin "$tag" || { git tag -d "$tag" >/dev/null; echo "push failed: local tag removed" >&2; exit 1; }
    echo "pushed $tag; waiting for the release build"
fi

# The run of release.yml for this tag (headBranch is the tag's name).
run=""
for _ in $(seq 60); do
    run=$(gh run list -R "$repo" -w release.yml -e push -b "$tag" -L 1 --json databaseId -q '.[0].databaseId')
    [[ -n "$run" ]] && break
    sleep 5
done
[[ -n "$run" ]] || { echo "no release.yml run for $tag after 5 minutes" >&2; exit 1; }
if ! gh run watch "$run" -R "$repo" --exit-status --interval 30 >/dev/null; then
    echo "the release build failed: https://github.com/$repo/actions/runs/$run" >&2
    echo "the tag is pushed: fix main, then 'git push origin :refs/tags/$tag && git tag -d $tag'," >&2
    echo "delete the draft release if one was made, and run this again" >&2
    exit 1
fi

rm -rf "dist/$tag"
gh run download "$run" -R "$repo" -n release-files -D dist
n=$(gh release view "$tag" -R "$repo" --json assets -q '.assets | length')
[[ "$n" == 9 ]] || { echo "the draft release has $n assets, not 9" >&2; exit 1; }
echo "draft $tag built by CI, files in dist/$tag/"

if [[ "$mode" == draft ]]; then
    echo "test an image (docs/RELEASING.md, upload page), then: $0 --publish $tag \"$notes\""
    exit 0
fi

gh release edit "$tag" -R "$repo" --notes "$notes" --draft=false --latest >/dev/null
tools/site.sh "dist/$tag/site-fw"
echo "released $tag: https://github.com/$repo/releases/tag/$tag"
