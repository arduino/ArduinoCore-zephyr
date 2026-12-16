#!/bin/bash

# Copyright (c) Arduino s.r.l. and/or its affiliated companies
# SPDX-License-Identifier: Apache-2.0

# Report which tools in tools/ have changes committed after their latest
# release tag (tools/<name>/X.Y.Z) and therefore need a new tag.
#
# A tool is affected by changes to its own directory, to the directories it
# pulls in through 'replace' lines in its go.mod (e.g. tools/lib/cli), and to
# the inputs shared by all tools: extra/package_tool.sh and the files directly
# under tools/. Only local tags are considered: fetch them first.
#
# Exit status is 1 if any tool needs a tag, 0 otherwise.
#
# With --fingerprints, print instead a JSON object describing each tool's
# inputs, for CI to track which tools need a tag (exit status 0):
#
#   {"tools": {"<tool>": {"fingerprint": "<at ref>",
#                         "tagged-version": "X.Y.Z",
#                         "tagged-fingerprint": "<at that tag>"}}}
#
# The tagged fields are omitted for tools without a tag. A fingerprint is a
# hash of the git objects of the tool's inputs listed above: it changes
# whenever any of them changes, whatever the commit history.

set -e

VERBOSE=0
FINGERPRINTS=0
REF=HEAD
for arg in "$@"; do
	case "$arg" in
		-v) VERBOSE=1 ;;
		--fingerprints) FINGERPRINTS=1 ;;
		-h|--help)
			echo "Usage: $0 [-v | --fingerprints] [ref]"
			echo "  -v              print per-tool commit lists, ready to use in a release message"
			echo "  --fingerprints  print the tools' fingerprints as JSON"
			echo "  ref             revision to check (default: HEAD)"
			exit 0 ;;
		*) REF="$arg" ;;
	esac
done

cd "$(git rev-parse --show-toplevel)"
git rev-parse --verify -q "$REF^{commit}" >/dev/null || { echo "Invalid ref: $REF" >&2; exit 2; }

# commits after $1 on $REF touching the remaining paths; merges are skipped,
# as the commits they bring in are listed on their own (and a tag placed on a
# merged branch would otherwise see the merge as a change after it)
count() { local tag=$1; shift; git rev-list --no-merges --count "$tag..$REF" -- "$@"; }
# (an empty $1 means the whole history up to $REF)
list()  { local tag=$1; shift; git log --no-merges --oneline "${tag:+$tag..}$REF" -- "$@" | sed 's/^/\t/'; }
sep=""

# where to tag: the newest relevant commit after $1 or, if it came in through a
# merged branch, the merge that brought it into $REF (the oldest commit on the
# first-parent line of $REF that contains it)
# (an empty $1 means the whole history up to $REF)
tag_at() {
	local tag=$1; shift
	local c line m
	c=$(git log --no-merges -1 --format=%H "${tag:+$tag..}$REF" -- "$@")
	line=$(git rev-list --first-parent "${tag:+$tag..}$REF")
	if grep -qx "$c" <<<"$line"; then
		m=$c
	else
		m=$(grep -Fxf <(git rev-list --ancestry-path "$c..$REF") <<<"$line" | tail -1)
	fi
	git rev-parse --short "${m:-$c}"
}

# shared inputs at $1: packaging script and files directly under tools/
pkg_paths() {
	echo extra/package_tool.sh
	git ls-tree "$1" tools/ | awk -F'\t' '$1 ~ / blob /{print $2}'
}

# directories pulled in at $1 by tool dir $2 via 'replace ... => ../x' in its
# go.mod (one-line or block form); paths escaping tools/ are ignored
dep_paths() {
	git show "$1:$2/go.mod" | sed -n 's/.*=> *\.\.\/\([^ \t]*\).*/tools\/\1/p' | grep -v 'tools/.*\.\.' || true
}

# hash of the git objects of the inputs of tool dir $2 at $1
fingerprint() {
	local paths
	mapfile -t paths < <(echo "$2"; dep_paths "$1" "$2"; pkg_paths "$1")
	git ls-tree -r "$1" -- "${paths[@]}" | sha256sum | cut -c1-16
}

# latest release tag of tool $1 reachable from $REF (empty if none)
latest_tag() {
	git tag --merged "$REF" --list "tools/$1/*" --sort=-v:refname | grep -E "^tools/$1/[0-9]+\.[0-9]+\.[0-9]+$" | head -1 || true
}

# tool dirs at $REF: dirs under tools/ with a go.mod, except tools/lib
tool_dirs() {
	git ls-tree -d --name-only "$REF" tools/ | while read -r dir; do
		[ "$dir" = tools/lib ] && continue
		git cat-file -e "$REF:$dir/go.mod" 2>/dev/null && echo "$dir"
	done
}

if [ "$FINGERPRINTS" = 1 ]; then
	json='{}'
	while read -r dir; do
		name=${dir#tools/}
		tag=$(latest_tag "$name")
		json=$(jq -c --arg n "$name" --arg fp "$(fingerprint "$REF" "$dir")" \
			--arg tv "${tag##*/}" --arg tfp "${tag:+$(fingerprint "$tag" "$dir")}" \
			'.[$n] = {fingerprint: $fp} + (if $tv == "" then {} else {"tagged-version": $tv, "tagged-fingerprint": $tfp} end)' <<<"$json")
	done < <(tool_dirs)
	jq '{tools: .}' <<<"$json"
	exit 0
fi

mapfile -t PKG_PATHS < <(pkg_paths "$REF")

need=0
while read -r dir; do
	name=${dir#tools/}
	mapfile -t DEP_PATHS < <(dep_paths "$REF" "$dir")
	tag=$(latest_tag "$name")
	if [ -z "$tag" ]; then
		need=1
		if [ "$VERBOSE" = 1 ]; then
			printf '%s%s changes (never tagged):\n' "$sep" "$name"; sep=$'\n'
			list "" "$dir" "${DEP_PATHS[@]}" "${PKG_PATHS[@]}"
			continue
		fi
		last=$(tag_at "" "$dir" "${DEP_PATHS[@]}" "${PKG_PATHS[@]}")
		printf '%-24s %-14s %s\n' "$name" "never tagged" "-> NEEDS TAG at $last"
		continue
	fi

	own=$(count "$tag" "$dir")
	deps=0
	[ ${#DEP_PATHS[@]} -gt 0 ] && deps=$(count "$tag" "${DEP_PATHS[@]}")
	pkg=$(count "$tag" "${PKG_PATHS[@]}")

	verdict=ok
	if [ $((own + deps + pkg)) -gt 0 ]; then
		verdict="-> NEEDS TAG at $(tag_at "$tag" "$dir" "${DEP_PATHS[@]}" "${PKG_PATHS[@]}")"
		need=1
	fi

	if [ "$VERBOSE" = 1 ]; then
		[ "$verdict" = ok ] && continue
		printf '%s%s changes since %s:\n' "$sep" "$name" "${tag##*/}"; sep=$'\n'
		list "$tag" "$dir" "${DEP_PATHS[@]}" "${PKG_PATHS[@]}"
	else
		printf '%-24s %-14s own=%s deps=%s pkg=%s  %s\n' "$name" "${tag##*/}" "$own" "$deps" "$pkg" "$verdict"
	fi
done < <(tool_dirs)

exit $need
