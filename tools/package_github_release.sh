#!/bin/zsh
set -eu
repo=${0:A:h:h}
cd "$repo"
if [[ -n $(git status --porcelain --untracked-files=no) ]]; then
  print -u2 'Commit the reviewed release changes before packaging.'
  exit 1
fi
mkdir -p build
revision=$(git rev-parse --short HEAD)
archive="$repo/build/UCP-PEA-source-${revision}.tar.gz"
git archive --format=tar.gz --prefix=UCP-PEA/ -o "$archive" HEAD
shasum -a 256 "$archive" > "$archive.sha256"
print -r -- "$archive"
print -r -- "$archive.sha256"
