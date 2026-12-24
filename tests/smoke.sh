#!/bin/bash
# End-to-end test of a built add-on: a real Veyon Server runs as "LAB1-PC01" on its own network
# address (a network namespace), and "veyon-cli networkscan scan" has to find it and name it.
#
# Only for a throw-away machine such as a CI runner: it installs the .deb and changes the Veyon
# keys and authentication method. Needs the veyon package, xvfb and xauth.
# Usage: sudo CI=true tests/smoke.sh veyon-network-scan_*.deb
set -euo pipefail

if [[ ${CI:-} != true ]]; then
	echo "This test changes the Veyon set-up of this computer. Run it only on a throw-away machine, with CI=true." >&2
	exit 1
fi
if [[ $EUID != 0 ]]; then
	echo "Run this test as root." >&2
	exit 1
fi
deb=$(realpath "${1:?usage: tests/smoke.sh <add-on .deb>}")

ns=veyon-smoke
teacher=192.168.213.1
pc=192.168.213.2
work=$(mktemp -d)

cleanup() {
	ip netns pids $ns 2>/dev/null | xargs -r kill -9 2>/dev/null || true
	ip netns del $ns 2>/dev/null || true
	ip link del vsmoke 2>/dev/null || true
	rm -rf "$work"
}
trap cleanup EXIT

fail() {
	echo "FAILED: $1" >&2
	echo "--- server log" >&2
	tail -n 40 "$work/server.log" >&2 || true
	exit 1
}

echo "== Creating a key and switching to key file authentication"
veyon-cli authkeys create smoke
veyon-cli config set Authentication/Method 1

echo "== Starting a Veyon Server called LAB1-PC01 on $pc"
ip netns add $ns
ip link add vsmoke type veth peer name eth0 netns $ns
ip addr add $teacher/24 dev vsmoke
ip link set vsmoke up
ip -n $ns addr add $pc/24 dev eth0
ip -n $ns link set eth0 up
ip -n $ns link set lo up
# started before the add-on is installed: the lab PCs do not have it either
ip netns exec $ns unshare --uts bash -c "
	hostname LAB1-PC01
	mkdir -m 700 '$work/runtime'
	export HOME='$work' XDG_RUNTIME_DIR='$work/runtime'
	exec xvfb-run -a veyon-server
" >"$work/server.log" 2>&1 &
disown	# no "Killed" message when the clean-up stops it

for attempt in $(seq 60); do
	timeout 1 bash -c "</dev/tcp/$pc/11100" 2>/dev/null && break
	((attempt < 60)) || fail "the Veyon Server did not open its port"
	sleep 1
done

echo "== Installing $(basename "$deb")"
apt-get install -y "$deb"

echo "== Scanning"
output=$(veyon-cli networkscan scan $pc 2>&1) || { echo "$output"; fail "the scan command failed"; }
echo "$output"
grep -qE "\| *LAB1 *\| *LAB1-PC01 *\| *${pc//./\\.} *\|.*\| *found *\|" <<<"$output" ||
	fail "LAB1-PC01 is not listed in room LAB1"

echo "PASSED"
