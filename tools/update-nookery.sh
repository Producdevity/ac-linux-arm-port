#!/bin/bash
# Moves the Nookery pin and refreshes patches/nookery.
#
#   tools/update-nookery.sh [REVISION]   pin REVISION (default: origin/master), then rebuild the
#                                        series in build/nookery-refresh, one commit per patch
#   tools/update-nookery.sh --export     write those commits back to patches/nookery
#
# When a patch does not apply, resolve the conflict in build/nookery-refresh, commit (git add -A,
# git commit -m PATCH-NAME) and run it with --continue. Each patch keeps its Reason header.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
nookery="$root/third_party/nookery"
work="$root/build/nookery-refresh"
series="$root/patches/nookery/series"

patches() { grep -v '^\s*#' "$series" | grep -v '^\s*$'; }

apply_from() {
    local skip=$1 index=0 name
    while read -r name; do
        index=$((index + 1))
        [ "$index" -gt "$skip" ] || continue
        if ! git -C "$work" apply --3way --whitespace=nowarn "$root/patches/nookery/$name"; then
            echo "$name needs a manual merge in $work; then: git -C $work add -A && git -C $work commit -m $name && $0 --continue" >&2
            exit 1
        fi
        git -C "$work" add -A
        git -C "$work" commit -q -m "$name"
    done < <(patches)
    echo "All patches apply. Review $work, then run $0 --export"
}

case "${1:-}" in
    --export)
        [ -d "$work/.git" ] || {
            echo "no $work; run $0 first" >&2
            exit 1
        }
        count=$(patches | wc -l | tr -d ' ')
        index=0
        while read -r name; do
            index=$((index + 1))
            commit=$(git -C "$work" rev-parse "HEAD~$((count - index))")
            file="$root/patches/nookery/$name"
            header=$(sed '/^diff --git /,$d' "$file")
            {
                printf '%s\n' "$header"
                git -C "$work" diff --no-ext-diff --no-color "$commit~1" "$commit"
            } > "$file.new"
            mv "$file.new" "$file"
        done < <(patches)
        echo "patches/nookery refreshed; build, test and commit them with the new pin"
        ;;
    --continue)
        [ -d "$work/.git" ] || {
            echo "no $work; run $0 first" >&2
            exit 1
        }
        applied=$(($(git -C "$work" rev-list --count HEAD) - 2))
        apply_from "$applied"
        ;;
    *)
        revision=${1:-origin/master}
        git -C "$nookery" fetch --quiet --tags origin
        git -C "$nookery" checkout --quiet --detach "$revision"
        git -C "$nookery" submodule update --init --recursive --quiet
        python3 - "$root/third_party/nookery.lock.json" "$nookery" << 'PY'
import json, subprocess, sys
lock_path, source = sys.argv[1], sys.argv[2]
head = lambda d: subprocess.check_output(["git", "-C", d, "rev-parse", "HEAD"], text=True).strip()
lock = json.load(open(lock_path))
lock.update(revision=head(source), aurora=head(source + "/extern/aurora"),
            borealis=head(source + "/extern/borealis"))
open(lock_path, "w").write(json.dumps(lock, indent=2) + "\n")
PY
        echo "Nookery pinned at $(git -C "$nookery" describe --tags --always)"
        if [ -e "$work" ]; then
            case "$work" in "$root"/build/*) rm -rf "${work:?}" ;; *)
                echo "refusing to remove $work" >&2
                exit 1
                ;;
            esac
        fi
        mkdir -p "$work"
        git -C "$nookery" ls-files -z --recurse-submodules | tar -C "$nookery" --null -T - -cf - | tar -xf - -C "$work"
        git -C "$work" init --quiet
        git -C "$work" add -A
        git -C "$work" -c user.name=refresh -c user.email=refresh@localhost commit -q -m upstream
        while read -r name; do
            case "$name" in
                starlet/*) patch="$root/third_party/starlet/integrations/aurora/${name#starlet/}" ;;
                *) patch="$root/patches/aurora/$name" ;;
            esac
            git -C "$work" apply --whitespace=nowarn --directory=extern/aurora "$patch" || {
                echo "$name does not apply to the new Aurora pin: update Starlet's integration or add a patch in patches/aurora" >&2
                exit 1
            }
        done < <(grep -v '^\s*#' "$root/patches/aurora/series" | grep -v '^\s*$')
        git -C "$work" add -A
        git -C "$work" -c user.name=refresh -c user.email=refresh@localhost commit -q -m aurora
        git -C "$work" config user.name refresh
        git -C "$work" config user.email refresh@localhost
        apply_from 0
        ;;
esac
