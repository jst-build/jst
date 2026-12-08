#!/bin/sh

# Usage: check_branches.sh dev|master BASE HEAD
#
# Check that BASE..HEAD is a linear chain of commits on top of BASE, where each
# commit
#   dev:    only changes paths listed in dev_whitelist.txt
#   master: never changes paths listed in dev_whitelist.txt

set -eu

if [ $# -ne 3 ]; then
  echo "Usage: $0 dev|master BASE HEAD">&2
  exit 1
fi
readonly KIND="$1"
BASE="$(git rev-parse --verify "$2^{commit}")"
HEAD="$(git rev-parse --verify "$3^{commit}")"
readonly BASE HEAD

DEV_PATHS=
NON_DEV_PATHS=
for FILEPATH in $(cat "$(dirname "$0")/dev_whitelist.txt"); do
  DEV_PATHS="$DEV_PATHS :/$FILEPATH"
  NON_DEV_PATHS="$NON_DEV_PATHS :(top,exclude)$FILEPATH"
done

if ! git merge-base --is-ancestor "$BASE" "$HEAD"; then
  echo "ERROR: $HEAD is not based on $2 ($BASE).">&2
  exit 1
fi

for REV in $(git rev-list --reverse "$BASE..$HEAD"); do
  if [ "$(git log -n1 --format=%P "$REV" | wc -w)" -gt 1 ]; then
    echo "ERROR: $REV is a merge commit, branch must be linear.">&2
    exit 1
  fi
  case "$KIND" in
    dev)
      if [ -n "$(git show "$REV" --format= --name-only -- $NON_DEV_PATHS)" ]; then
        echo "ERROR: commit $REV contains changes expected on master.">&2
        exit 1
      fi
      ;;
    master)
      if [ -n "$(git show "$REV" --format= --name-only -- $DEV_PATHS)" ]; then
        echo "ERROR: commit $REV contains changes expected on dev.">&2
        exit 1
      fi
      ;;
    *)
      echo "ERROR: unsupported kind '$KIND'.">&2
      exit 1
      ;;
  esac
done
echo "$(git rev-list --count "$BASE..$HEAD") commit(s) on top of $2 are" \
     "valid $KIND commits."
