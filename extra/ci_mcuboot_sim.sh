#!/usr/bin/env bash
# Copyright (c) Arduino s.r.l. and/or its affiliated companies
# SPDX-License-Identifier: Apache-2.0
#
# Run the MCUboot simulator (mcuboot/sim) with the core's MCUboot hooks
# (loader/mcuboot_hooks): the upstream core tests with the hooks built in,
# and the hook tests (sim/tests/arduino.rs, arduino-hooks feature of the
# Arduino MCUboot fork). MCUboot is the revision west.yml pins, checked out
# into build/mcuboot-sim.
#
# Usage: ci_mcuboot_sim.sh [[-f] <mode>...]
#   -f  fast: the modes after it skip the power-loss tests that interrupt
#       every flash operation
#   <mode>: an upgrade mode, swap-offset, swap-move, overwrite-only or
#       swap-scratch (default: the first three)
#
# With SKETCH_REPORT set, writes a JSON report as run_sketches.sh does, one
# entry per test and swap mode. Run from the root of the core. Needs git,
# cargo, jq and a C compiler.

set -eu -o pipefail

[[ " $* " =~ \ (swap-|overwrite-only) ]] || set -- "$@" swap-offset swap-move overwrite-only

CORE_DIR=$(pwd)
MCUBOOT_DIR=$CORE_DIR/build/mcuboot-sim

# '<url> <revision>' of the mcuboot project in west.yml
read -r url rev <<< "$(awk '
	/^ *remotes:/ { s = "r" } /^ *projects:/ { s = "p" }
	s == "r" && /- name:/ { r = $3 } s == "r" && /url-base:/ { base[r] = $2 }
	s == "p" && /- name:/ { p = $3 }
	s == "p" && p == "mcuboot" && /remote:/ { remote = $2 }
	s == "p" && p == "mcuboot" && /revision:/ { rev = $2 }
	END { print base[remote] "/mcuboot " rev }' west.yml)"
echo "MCUboot $url @ $rev"

[ -d "$MCUBOOT_DIR/.git" ] || git init -q "$MCUBOOT_DIR"
cd "$MCUBOOT_DIR"
# a fetched tag or branch is not stored locally: check out FETCH_HEAD
if git cat-file -e "$rev^{commit}" 2> /dev/null ; then
	git checkout -q --force "$rev"
else
	git fetch -q --depth 1 "$url" "$rev"
	git checkout -q --force FETCH_HEAD
fi
git clean -q -fdx -e /target # the cargo build tree is a cache
git submodule -q update --init --depth 1 ext/mbedtls-3.6.0

cd sim
export ARDUINO_MCUBOOT_HOOKS=$CORE_DIR/loader/mcuboot_hooks
# MCUboot's own messages (mcuboot_sys) are the failures the tests inject
export RUST_LOG=${RUST_LOG:-error,mcuboot_sys=off}
export MCUBOOT_RUN_SLOW_TESTS=1
LOG=$(mktemp)
ENTRIES=$(mktemp)
trap 'rm -f "$LOG" "$ENTRIES"' EXIT
rc=0
for mode in "$@" ; do
	[ "$mode" != -f ] || { unset MCUBOOT_RUN_SLOW_TESTS; continue; }
	features=sig-ecdsa,bootstrap,validate-primary-slot,arduino-hooks
	[ "$mode" == swap-scratch ] || features="$mode,$features" # scratch is the default
	echo "=== $mode"
	status=0
	# (upstream never tests bootstrap in overwrite-only, where this one fails)
	skip=()
	[ "$mode" != overwrite-only ] || skip=(-- --skip oversized_bootstrap)
	cargo test --release --no-fail-fast --features "$features" --test core --test arduino "${skip[@]}" 2>&1 |
		tee "$LOG" || status=1
	# 'test <name> ... ok|FAILED'; a test binary that did not finish (one
	# 'test result' per binary) fails as '<mode>/run'
	sed -n -E "s#^test ([a-z0-9_]+) \.\.\. (ok|FAILED)\$#mcuboot/$mode/\1 \2#p" "$LOG" > "$LOG.tests"
	[ "$(grep -c '^test result: ' "$LOG")" -eq 2 ] || echo "mcuboot/$mode/run FAILED" >> "$LOG.tests"
	[ "$status" -eq 0 ] || grep -q FAILED "$LOG.tests" || echo "mcuboot/$mode/run FAILED" >> "$LOG.tests"
	while read -r name result ; do
		# a failed test: its '---- <name> stdout ----' section, or the whole log
		awk -v t="${name##*/}" '$0 == "---- " t " stdout ----" { on = 1; next } /^(---- |failures:$)/ { on = 0 } on' \
			"$LOG" > "$LOG.issues"
		[ -s "$LOG.issues" ] || tail -n 100 "$LOG" > "$LOG.issues"
		[ "$result" == FAILED ] || : > "$LOG.issues"
		jq -n -c --arg name "$name" --argjson passed "$([ "$result" == ok ] && echo true || echo false)" \
			--rawfile issues "$LOG.issues" '{ name: $name, compilation_success: true, run_success: $passed,
				issues: ($issues | split("\n") | map(select(length > 0))) }' >> "$ENTRIES"
	done < "$LOG.tests"
	! grep -q FAILED "$LOG.tests" || rc=1
	rm -f "$LOG.tests" "$LOG.issues"
done
if [ -n "${SKETCH_REPORT:-}" ] ; then
	jq -s '{ boards: [ { board: "mcuboot-sim", sketches: . } ] }' "$ENTRIES" > "$SKETCH_REPORT"
fi
exit $rc
