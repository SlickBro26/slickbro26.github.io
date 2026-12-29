#!/usr/bin/env bash
# Publish an existing successful firmware build, without recompilation.
set -euo pipefail
repo="${GITHUB_REPOSITORY:?Missing GitHub repository}"
run_id="${BUILD_RUN_ID:?Enter the successful firmware build run ID}"
tag="${RELEASE_TAG:?Enter the release tag}"
[[ "$run_id" =~ ^[0-9]+$ ]] || { echo "Invalid build run ID" >&2; exit 1; }

run_json=$(gh api "repos/$repo/actions/runs/$run_id")
jq -e --arg repo "$repo" '
    .status == "completed" and .conclusion == "success" and
    .path == ".github/workflows/build-firmware.yml" and
    .head_repository.full_name == $repo
' <<<"$run_json" >/dev/null || { echo "Select a successful firmware workflow run from this repository." >&2; exit 1; }
sha=$(jq -er '.head_sha | select(test("^[a-f0-9]{40}$"))' <<<"$run_json")
version=$(gh api "repos/$repo/contents/firmware/version.txt?ref=$sha" --jq '.content' | base64 -d | tr -d '\r\n')
[[ "$version" =~ ^[0-9]+\.[0-9]+(\.[0-9]+)?$ ]] || { echo "Invalid firmware version." >&2; exit 1; }

# A tag must identify the exact embedded version; test candidates are distinct.
release_args=()
if [[ "$tag" == "v$version" ]]; then
    release_args+=(--latest)
else
    prefix="v$version-rc."
    rc="${tag#"$prefix"}"
    [[ "$tag" == "$prefix"* && "$rc" =~ ^[1-9][0-9]*$ ]] || { echo "Release tag must match v$version or v$version-rc.N." >&2; exit 1; }
    release_args+=(--prerelease --latest=false)
fi

# Never overwrite an existing tag or release.
if gh api "repos/$repo/git/ref/tags/$tag" >/dev/null 2>&1; then
    echo "Tag $tag already exists. Release assets will not be overwritten." >&2
    exit 1
fi
if gh release view "$tag" --repo "$repo" >/dev/null 2>&1; then
    echo "Release $tag already exists." >&2
    exit 1
fi

artifact_name="megasquirt-amoled-dash-v$version"
artifact_json=$(gh api "repos/$repo/actions/runs/$run_id/artifacts?per_page=100")
jq -e --arg name "$artifact_name" '
    [.artifacts[] | select(.name == $name and .expired == false)] | length == 1
' <<<"$artifact_json" >/dev/null || { echo "Expected exactly one non-expired firmware artifact." >&2; exit 1; }

dist=$(mktemp -d)
trap 'rm -rf "$dist"' EXIT
gh run download "$run_id" --repo "$repo" --name "$artifact_name" --dir "$dist"
name="megasquirt_amoled_dash_v$version.bin"
bin="$dist/$name"
[[ -s "$bin" && -f "$dist/SHA256SUMS.txt" && -f "$dist/build-info.txt" ]] || { echo "Artifact is missing required files." >&2; exit 1; }

# Verify the exact expected filename, checksum, embedded build metadata and size.
actual=$(sha256sum "$bin" | cut -d ' ' -f 1)
expected_line="$actual  $name"
[[ "$(cat "$dist/SHA256SUMS.txt")" == "$expected_line" ]] || { echo "Artifact SHA-256 mismatch." >&2; exit 1; }
size=$(stat -c%s "$bin")
[[ "$size" -le 6291456 && "$(od -An -tx1 -N1 "$bin" | tr -d '[:space:]')" == e9 ]] || { echo "Invalid OTA application image." >&2; exit 1; }
grep -Fx "Firmware version: $version" "$dist/build-info.txt"
grep -Fx "Target: esp32s3" "$dist/build-info.txt"
grep -Fx "SDK: ESP-IDF v6.1" "$dist/build-info.txt"
grep -Fx "Commit: $sha" "$dist/build-info.txt"
grep -Fx "Binary size: $size bytes" "$dist/build-info.txt"

notes="$dist/release-notes.md"
{
    if [[ -n "${RELEASE_NOTES:-}" ]]; then
        printf '%s\n\n' "$RELEASE_NOTES"
    fi
    printf '## Installation\nDownload **%s** directly and use the application binary for Wi-Fi OTA on an existing compatible dash. Do not upload a source-code archive or bootloader image.\n\n' "$name"
    printf '## Build provenance\n- Firmware version: %s\n- Target: ESP32-S3\n- SDK: ESP-IDF v6.1\n- Successful build: https://github.com/%s/actions/runs/%s\n- Exact source commit: %s\n- Application size: %s bytes\n- SHA-256: `%s`\n\n' "$version" "$repo" "$run_id" "$sha" "$size" "$actual"
    printf 'Compilation, host regression tests and OTA image verification passed. This release workflow does not run a hardware test; confirm functionality on the physical dash before relying on it.\n'
} > "$notes"

assets=("$bin" "$dist/SHA256SUMS.txt" "$dist/build-info.txt")
if [[ -f "$dist/dependencies.lock" ]]; then assets+=("$dist/dependencies.lock"); fi
gh release create "$tag" "${assets[@]}" --repo "$repo" --target "$sha" \
    --title "MicroSquirt AMOLED Dash $tag" --notes-file "$notes" "${release_args[@]}"
# Confirm the tag and attached binary are on the published release.
tagged_sha=$(gh api "repos/$repo/git/ref/tags/$tag" --jq '.object.sha')
[[ "$tagged_sha" == "$sha" ]] || { echo "Unexpected release tag target." >&2; exit 1; }
gh release view "$tag" --repo "$repo" --json tagName,url,assets,isDraft,isPrerelease
