#!/bin/sh
# This build's number, into app/build_number.h (app.c takes it if it is there) and on stdout.
# On main: how many changes main has had (a merge is one), so each merge is the next number: 51.
# On a branch: the number it left main at, and its own commit: 50+938B3C8. Needs the whole history (CI: fetch-depth 0).
set -e
cd "$(dirname "$0")/.."
main=origin/main
git rev-parse -q --verify "$main" >/dev/null || main=main
head=$(git rev-parse HEAD)
if [ "$(git rev-parse "$main")" = "$head" ] || [ "$GITHUB_REF" = refs/heads/main ]; then
    n=$(git rev-list --count --first-parent HEAD); text="BUILD $n"
else
    base=$(git merge-base "$main" HEAD 2>/dev/null || echo HEAD)      # (no main of its own here: counted from the start)
    n="$(git rev-list --count --first-parent "$base")+$(git rev-parse --short=7 HEAD | tr a-f A-F)"; text="$n"
fi
printf '#define SW_BUILD "%s"\n' "$text" > app/build_number.h
echo "$n"
