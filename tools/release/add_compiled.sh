#!/usr/bin/env bash
# add_compiled.sh <BozoEngine-<version>.tar.gz> <compiled .tar.gz>...: the release's archive with the compiled libraries
# of each platform in it (compiled.sh), and its .sha256 again.
set -euo pipefail
[ $# -ge 2 ] || { echo "usage: $0 <source archive> <compiled archive>..." >&2; exit 2; }
archive=$(realpath "$1"); shift
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
tar -xzf "$archive" -C "$work"
name=$(ls "$work")
for part in "$@"; do tar -xzf "$part" -C "$work/$name"; done
tar -czf "$archive" --owner=0 --group=0 --sort=name -C "$work" "$name"
(cd "$(dirname "$archive")" && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256" && cat "$name.tar.gz.sha256")
