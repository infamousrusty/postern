#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Check the Genode pin against upstream without fetching any source.
# Exit 1: the pinned tag no longer points at the pinned commit upstream,
#         which means the tag was moved and must be investigated.
# Exit 0 otherwise. Prints "newer=<tag>" when a newer release tag exists.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
# shellcheck source=pins.env
. "$root/pins.env"

refs="$(git ls-remote --tags "$GENODE_URL")"

# an annotated tag lists its commit on the peeled "^{}" line
commit="$(awk -v tag="refs/tags/$GENODE_TAG" '
	$2 == tag "^{}" { peeled = $1 }
	$2 == tag { plain = $1 }
	END { print (peeled != "" ? peeled : plain) }' <<<"$refs")"
if [ "$commit" != "$GENODE_COMMIT" ]; then
	echo "Error: upstream tag $GENODE_TAG points at '${commit:-nothing}', pin is $GENODE_COMMIT" >&2
	exit 1
fi
echo "Pin intact: $GENODE_TAG is $GENODE_COMMIT"

# release tags have the form YY.MM
latest="$(sed -nE 's|^.*refs/tags/([0-9]{2}\.[0-9]{2})$|\1|p' <<<"$refs" | LC_ALL=C sort -V | tail -n 1)"
if [ -n "$latest" ] && [ "$latest" != "$GENODE_TAG" ] \
	&& [ "$(printf '%s\n%s\n' "$GENODE_TAG" "$latest" | LC_ALL=C sort -V | tail -n 1)" = "$latest" ]; then
	echo "newer=$latest"
fi
