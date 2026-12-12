#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Host side of the SSH login scenario: throwaway keys, a software stand-in
# for a FIDO2 security key, and the OpenSSH client with fixed options.
#
#   init <dir>            create the keys, known_hosts and the key provider
#   client <dir> <key> <user> [ssh options...] [-- command...]
#                         connect to the endpoint in QEMU as <user> with
#                         the private key <dir>/<key>; standard input goes
#                         to the session
#   stall <dir> <seconds> open a TCP connection, send nothing, hold it
#   port <dir>            print the host port that QEMU forwards
#   stop <dir>            nothing to stop; present for tool/run.sh
#
# Keys made by init:
#
#   host_key        the endpoint's host key (goes into the boot image)
#   operator        authorised Ed25519 key
#   stranger        Ed25519 key the endpoint does not know
#   sk_touch        authorised security key (sk-ssh-ed25519), held by the
#                   software stand-in
#
# Everything made here is test material; never deploy it. Needs the OpenSSH
# client, gcc and the OpenSSL headers.
set -euo pipefail

cmd="${1:-}"
dir="${2:-}"
if [ -z "$cmd" ] || [ -z "$dir" ]; then
	sed -n '3,25p' "$0" >&2
	exit 2
fi
mkdir -p "$dir"
dir="$(cd "$dir" && pwd)"
root="$(cd "$(dirname "$0")/.." && pwd)"

# port on 127.0.0.1 that QEMU forwards to the endpoint's SSH port
PORT="${SSH_LOGIN_PORT:-2222}"
PROVIDER="$dir/sk-test-provider.so"

init() {
	rm -rf "$dir"
	mkdir -p "$dir"
	chmod 700 "$dir"

	gcc -std=c11 -O1 -Wall -Wextra -Werror -fPIC -shared -o "$PROVIDER" \
		"$root/repos/endpoint/test/sk_test_provider.c" -lcrypto

	local name
	for name in host_key operator stranger; do
		ssh-keygen -q -t ed25519 -N '' -C "$name" -f "$dir/$name"
	done
	ssh-keygen -q -t ed25519-sk -w "$PROVIDER" -N '' -C sk_touch -f "$dir/sk_touch"

	# what the endpoint trusts: two keys, the third is a stranger
	{
		echo "# test keys of tool/ssh_login-services.sh"
		cat "$dir/operator.pub" "$dir/sk_touch.pub"
	} >"$dir/authorized_keys"

	# what the client trusts: this host key and no other
	echo "[127.0.0.1]:$PORT $(cut -d' ' -f1,2 "$dir/host_key.pub")" >"$dir/known_hosts"
}

client() {
	local key="$1" user="$2"
	shift 2

	# options before "--", the command to request after it
	local -a options=() command=()
	while [ "$#" -gt 0 ]; do
		if [ "$1" = "--" ]; then
			shift
			command=("$@")
			break
		fi
		options+=("$1")
		shift
	done

	# no configuration file, no agent, no key but the one named, no host
	# key but the pinned one, no interactive method
	exec timeout 60 ssh -F /dev/null -T -p "$PORT" \
		-o IdentitiesOnly=yes -o IdentityAgent=none -i "$dir/$key" \
		-o UserKnownHostsFile="$dir/known_hosts" -o GlobalKnownHostsFile=/dev/null \
		-o StrictHostKeyChecking=yes -o BatchMode=yes \
		-o PreferredAuthentications=publickey \
		-o SecurityKeyProvider="$PROVIDER" \
		-o ConnectTimeout=20 \
		"${options[@]}" "$user@127.0.0.1" "${command[@]}"
}

stall() {
	exec 3<>"/dev/tcp/127.0.0.1/$PORT"
	sleep "$1"
	exec 3>&-
}

case "$cmd" in
init) init ;;
client) client "${@:3}" ;;
stall) stall "${3:?seconds}" ;;
port) echo "$PORT" ;;
stop) ;;
*)
	echo "Unknown command: $cmd" >&2
	exit 2
	;;
esac
