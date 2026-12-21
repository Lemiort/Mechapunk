# REQ-241
# Publishes a release (task AJ7, decision 12): the ritual is pick the
# version, run this script with the version and the notes, and let GitHub
# carry the bundle.
#   release.ps1 <version> <notes> [-Confirm]
# It reconfigures the build tree with the version, builds the bundle,
# hashes the zip into a .sha256 beside it - the hex first in the text,
# sha256sum-style, the format the game's update check reads (the first
# 64-character hex word in app/UpdateFiles.hpp) - and asks before
# `gh release create v<version> ...`, which tags and publishes in one
# step. -Confirm skips the asking. A version that is not three numbers
# and dots, or whose release already stands, is refused before anything
# builds. The version number and the notes stay human.
param(
    [Parameter(Mandatory = $true)] [string] $Version,
    [Parameter(Mandatory = $true)] [string] $Notes,
    [switch] $Confirm
)

$repo = Split-Path -Parent $PSScriptRoot
Set-Location $repo

# The version: the scheme MECHAPUNK_VERSION carries - the release tag and
# the bundle name follow it, and the game's update check compares the tag
# with the compiled-in number (decision 8).
if ($Version -notmatch '^\d+\.\d+\.\d+$') {
    throw "Version '$Version' is not X.Y.Z - the release tag and the bundle name follow it."
}

if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
    throw "gh (the GitHub CLI) is not on PATH - the release is published through it."
}

$tag = "v$Version"
$bundleName = "Mechapunk-$Version"
$dist = Join-Path "build/build/Release" "dist"
$zip = Join-Path $dist "$bundleName.zip"
$hashFile = "$zip.sha256"

# Refuse a version whose release already stands, before anything builds:
# gh release view answers 0 when the release exists.
gh release view $tag 2>$null | Out-Null
if ($LASTEXITCODE -eq 0) {
    throw "Release $tag already exists - pick a newer version."
}

# The build tree carries the version: reconfigure, then build the bundle.
cmake -S . -B build/build/Release "-DMECHAPUNK_VERSION=$Version"
if ($LASTEXITCODE -ne 0) {
    throw "CMake reconfigure with -DMECHAPUNK_VERSION=$Version failed."
}

cmake --build build/build/Release --target bundle
if ($LASTEXITCODE -ne 0) {
    throw "The bundle build failed."
}

# The hash beside the zip: the hex first in the text, sha256sum-style.
if (-not (Test-Path $zip)) {
    throw "The bundle zip is missing: $zip"
}
$hash = (Get-FileHash $zip -Algorithm SHA256).Hash.ToLowerInvariant()
Set-Content -Path $hashFile -Value "$hash  $bundleName.zip" -Encoding Ascii
if (-not (Test-Path $hashFile)) {
    throw "The hash file is missing: $hashFile"
}

# The asking, unless -Confirm carries it: publishing is the step players
# see, so it is never taken by accident.
if (-not $Confirm) {
    $answer = Read-Host "Publish Mechapunk $Version ($tag) with $bundleName.zip? [y/N]"
    if ($answer -notmatch '^(y|yes)$') {
        Write-Host "Not published. The bundle and its hash stand in build/build/Release/dist."
        exit 0
    }
}

gh release create $tag $zip $hashFile --title "Mechapunk $Version" --notes $Notes
if ($LASTEXITCODE -ne 0) {
    throw "gh release create failed - the release stands unpublished."
}

Write-Host "Published ${tag}: https://github.com/Lemiort/Mechapunk/releases/tag/$tag"
