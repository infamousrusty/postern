#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Fetch the pinned Genode source, toolchain and ports, and create a build
# directory under ./work. Idempotent. Needs: git, curl, tar, sha256sum,
# make, and root rights (sudo) once to unpack the toolchain to /usr/local.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
. "$root/pins.env"
work="${WORK_DIR:-$root/work}"
mkdir -p "$work"

# --- Genode source at the pinned commit ---------------------------------
if [ ! -d "$work/genode/.git" ]; then
	git clone --quiet --depth 1 --branch "$GENODE_TAG" "$GENODE_URL" "$work/genode"
fi
actual="$(git -C "$work/genode" rev-parse HEAD)"
if [ "$actual" != "$GENODE_COMMIT" ]; then
	echo "Error: Genode commit $actual does not match pin $GENODE_COMMIT" >&2
	echo "If pins.env changed, remove $work and run again." >&2
	exit 1
fi

# --- toolchain, verified against the pinned checksum ---------------------
if [ ! -x /usr/local/genode/tool/25.05/bin/genode-x86-gcc ]; then
	curl -fsSL -o "$work/toolchain.tar.xz" "$TOOLCHAIN_URL"
	echo "$TOOLCHAIN_SHA256  $work/toolchain.tar.xz" | sha256sum -c -
	sudo tar xPf "$work/toolchain.tar.xz"
fi

# --- third-party ports, verified against the pinned hashes ---------------
"$work/genode/tool/ports/prepare_port" nova grub2
for port in "$PORT_NOVA" "$PORT_GRUB2"; do
	if [ ! -d "$work/genode/contrib/$port" ]; then
		echo "Error: port $port missing; upstream hash differs from pin" >&2
		exit 1
	fi
done

# --- build directory -------------------------------------------------------
if [ ! -f "$work/build/etc/build.conf" ]; then
	"$work/genode/tool/create_builddir" x86_64 BUILD_DIR="$work/build"
	sed -i 's/^QEMU_OPT += -display sdl/QEMU_OPT += -display none/' \
		"$work/build/etc/build.conf"
	echo "REPOSITORIES += $root/repos/endpoint" >> "$work/build/etc/build.conf"
fi

echo "Setup complete: $work/build"
