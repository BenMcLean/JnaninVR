#!/bin/sh
# Merges upstream ScummVM into the current branch and builds the result, but
# leaves the merge uncommitted so that it can be tested first. See VR.md.
set -e

ROOT="$(cd "$(dirname "$0")" && pwd)"
UPSTREAM_URL=https://github.com/scummvm/scummvm.git
cd "$ROOT"

die() {
	echo "$@" >&2
	exit 1
}

if git rev-parse -q --verify MERGE_HEAD >/dev/null; then
	die "A merge is already in progress. Finish it with \"git commit\" or drop it with \"git merge --abort\"."
fi

branch="$(git symbolic-ref -q --short HEAD)" || die "No branch is checked out."

# Untracked files are fine, git refuses to merge over them
changes="$(git status --porcelain --untracked-files=no)"
[ -z "$changes" ] || die "Commit or stash your changes first:
$changes"

# Merging into an outdated branch, e.g. on a second computer, would make it diverge
if git rev-parse -q --verify '@{upstream}' >/dev/null 2>&1; then
	git fetch "$(git config "branch.$branch.remote")"
	[ "$(git rev-list --count 'HEAD..@{upstream}')" -eq 0 ] ||
		die "$branch is behind $(git rev-parse --abbrev-ref '@{upstream}'). Run \"git pull\" first."
fi

if url="$(git config remote.upstream.url)"; then
	path="${url%/}"
	case "${path%.git}" in
	*github.com[:/]scummvm/scummvm) ;;
	*) die "The \"upstream\" remote points to $url, expected $UPSTREAM_URL." ;;
	esac
else
	echo "Adding the \"upstream\" remote: $UPSTREAM_URL"
	git remote add upstream "$UPSTREAM_URL"
fi

# Remember conflict resolutions, unless this has been configured already
git config rerere.enabled >/dev/null || git config rerere.enabled true

git fetch --no-tags upstream master

count="$(git rev-list --count HEAD..upstream/master)"
if [ "$count" -eq 0 ]; then
	echo "$branch already has everything from upstream."
	exit 0
fi

echo "Merging $count upstream commits into $branch..."
if ! git merge --no-ff --no-commit upstream/master; then
	git rev-parse -q --verify MERGE_HEAD >/dev/null || die "The merge did not start."
	cat >&2 <<EOF

The merge has conflicts. Resolve them, "git add" the files, then run
"./vr.sh build", test, and "git commit". To give up: "git merge --abort".
EOF
	exit 1
fi

if ! "$ROOT/vr.sh" build; then
	cat >&2 <<EOF

The merge applied but the build failed. It is not committed. Fix the build and
run "./vr.sh build" again, or give up with "git merge --abort".
EOF
	exit 1
fi

cat <<EOF

The merge built successfully and is not committed yet.
  1. Test it:      ./vr.sh run myst3-win
  2. Keep it:      git commit && git push
     Or drop it:   git merge --abort
EOF
