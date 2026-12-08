#!/bin/sh

# Usage: apply_branch_split.sh
#
# Split the commits of the current branch (not yet on origin/dev) into two
# linear branches, one for each pull request into dev:
#   <branch>-master  commits without changes to paths in dev_whitelist.txt,
#                    cherry-picked onto origin/master (pipeline "merge-code")
#   <branch>         commits only changing paths in dev_whitelist.txt,
#                    cherry-picked onto origin/dev (pipeline "merge-ci")
# Commits changing both are rejected. The original branch is kept as backup.

set -eu

DEV_PATHS=
NON_DEV_PATHS=
for FILEPATH in $(cat "$(dirname "$0")/dev_whitelist.txt"); do
  DEV_PATHS="$DEV_PATHS :/$FILEPATH"
  NON_DEV_PATHS="$NON_DEV_PATHS :(top,exclude)$FILEPATH"
done

fail() {
  echo "Error: $*">&2
  exit 1
}

BRANCH="$(git symbolic-ref -q --short HEAD)" || fail "detached HEAD"
readonly BRANCH
readonly MASTER_BRANCH="$BRANCH-master"
BACKUP_BRANCH="pre-split/$BRANCH-$(date +%s)"
ORIG="$(git rev-parse HEAD)"
readonly BACKUP_BRANCH ORIG
if git status -s | grep -v "^??" --quiet; then
  fail "workspace is not clean"
fi

# Sort commits (before modifying anything)
DEV_COMMITS=
MASTER_COMMITS=
for REV in $(git rev-list --reverse HEAD ^origin/dev); do
  if [ "$(git log -n1 --format=%P "$REV" | wc -w)" -gt 1 ]; then
    fail "unsupported merge commit $(git log -n1 --format=oneline "$REV")"
  elif [ -z "$(git show "$REV" --format= --name-only -- $NON_DEV_PATHS)" ]; then
    DEV_COMMITS="$DEV_COMMITS $REV"
  elif [ -z "$(git show "$REV" --format= --name-only -- $DEV_PATHS)" ]; then
    MASTER_COMMITS="$MASTER_COMMITS $REV"
  else
    fail "commit contains changes for master and dev:" \
         "$(git log -n1 --format=oneline "$REV")"
  fi
done

# Cherry-pick commits onto new branch: pick BRANCH BASE COMMITS
pick() {
  git checkout -q -B "$1" "$2"
  for REV in $3; do
    if ! git cherry-pick "$REV" >/dev/null; then
      git cherry-pick --abort
      git checkout -q -B "$BRANCH" "$ORIG"
      fail "cherry-picking $REV onto $2 failed, branch '$BRANCH' restored"
    fi
  done
}

git branch "$BACKUP_BRANCH" "$ORIG"
echo "Backup of original branch: '$BACKUP_BRANCH'"
if [ -n "$MASTER_COMMITS" ]; then
  pick "$MASTER_BRANCH" origin/master "$MASTER_COMMITS"
  echo "'$MASTER_BRANCH': pull request into dev (merge commit)"
fi
pick "$BRANCH" origin/dev "$DEV_COMMITS"
if [ -z "$DEV_COMMITS" ]; then
  echo "'$BRANCH': no dev commits, reset to origin/dev"
elif [ -n "$MASTER_COMMITS" ]; then
  echo "'$BRANCH': pull request into dev (rebase); if it depends on" \
       "'$MASTER_BRANCH', merge that first and run this script again"
else
  echo "'$BRANCH': pull request into dev (rebase)"
fi
