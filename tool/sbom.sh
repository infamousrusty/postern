#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Write a CycloneDX 1.6 software bill of materials for the boot image to
# standard output. The inventory is derived from the pinned inputs: Genode
# itself (pins.env) and every third-party port named there, with version,
# source, licence and checksum read from the port description of the pinned
# Genode checkout or, for the project's own ports, of repos/endpoint. Needs the Genode checkout of 'make setup' (the ports
# themselves are not needed), git and jq.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
# shellcheck source=pins.env
. "$root/pins.env"
work="${WORK_DIR:-$root/work}"
genode="$work/genode"

if [ ! -d "$genode/repos" ]; then
	echo "Error: Genode checkout missing at $genode, run 'make setup'" >&2
	exit 1
fi

# port_field <port file> <key>: value of 'KEY := value' or 'KEY(x) := value',
# with $(VERSION) expanded
port_field() {
	local version value
	version="$(sed -nE 's/^VERSION[[:space:]]*:?=[[:space:]]*//p' "$1" | head -n 1)"
	value="$(sed -nE "s/^$2(\\([a-z0-9_]+\\))?[[:space:]]*:?=[[:space:]]*//p" "$1" | head -n 1)"
	printf '%s' "${value//\$(VERSION)/$version}"
}

# SPDX identifier for the licence names used in Genode port files
spdx_licence() {
	case "$1" in
	GPLv2) echo GPL-2.0-only ;;
	GPLv3) echo GPL-3.0-or-later ;;
	BSD) echo BSD-3-Clause ;;
	Apache-2.0) echo Apache-2.0 ;;
	LGPL-2.1) echo LGPL-2.1-or-later ;;
	*) echo "" ;;
	esac
}

components="$(jq -n --arg tag "$GENODE_TAG" --arg commit "$GENODE_COMMIT" \
	--arg url "$GENODE_URL" '[{
		type: "framework", name: "genode", version: $tag,
		"bom-ref": ("genode@" + $tag),
		licenses: [{license: {id: "AGPL-3.0-only"}}],
		externalReferences: [{type: "vcs", url: $url}],
		properties: [{name: "pin:commit", value: $commit}]
	}]')"

# every PORT_* pin: "<name>-<content hash>"
while IFS='=' read -r _ pin; do
	name="${pin%-*}"
	hash="${pin##*-}"
	file="$(find "$genode/repos" "$root/repos" -path "*/ports/$name.port" | head -n 1)"
	if [ -z "$file" ] || [ "$(cat "${file%.port}.hash")" != "$hash" ]; then
		echo "Error: port $name does not match pin $pin" >&2
		exit 1
	fi
	version="$(port_field "$file" VERSION)"
	rev="$(port_field "$file" REV)"
	if [ "$version" = git ]; then
		version="$rev"
		rev=""
	fi
	cpe="$(awk -v port="$name" '$1 == port { print $2 }' "$root/tool/ci/cpe.map")"
	components="$(jq --arg name "$name" --arg version "$version" \
		--arg licence "$(spdx_licence "$(port_field "$file" LICENSE)")" \
		--arg url "$(port_field "$file" URL)" \
		--arg sha "$(port_field "$file" SHA)" \
		--arg hash "$hash" --arg cpe "$cpe" --arg rev "$rev" '. + [{
			type: "library", name: $name, version: $version,
			"bom-ref": ($name + "@" + $version),
			properties: ([{name: "pin:genode-port-hash", value: $hash}]
				+ (if $rev != "" then [{name: "pin:commit", value: $rev}] else [] end))
		}
		+ (if $licence != "" then {licenses: [{license: {id: $licence}}]} else {} end)
		+ (if $url != "" then {externalReferences: [{type: "distribution", url: $url}]} else {} end)
		+ (if $sha != "" then {hashes: [{alg: "SHA-256", content: $sha}]} else {} end)
		+ (if $cpe != "" then {cpe: ("cpe:2.3:" + $cpe + ":" + $version + ":*:*:*:*:*:*:*")} else {} end)
		]' <<<"$components")"
done < <(grep -E '^PORT_[A-Z0-9_]+=' "$root/pins.env")

commit="$(git -C "$root" rev-parse HEAD)"
jq -n --argjson components "$components" --arg commit "$commit" \
	--arg kernel "$KERNEL" --arg board "$BOARD" \
	--arg time "$(git -C "$root" show -s --format=%cI HEAD)" '{
		bomFormat: "CycloneDX", specVersion: "1.6", version: 1,
		metadata: {
			timestamp: $time,
			component: {
				type: "firmware", name: "endpoint-boot-image", version: $commit,
				"bom-ref": ("endpoint-boot-image@" + $commit),
				licenses: [{license: {id: "AGPL-3.0-only"}}],
				properties: [
					{name: "target:kernel", value: $kernel},
					{name: "target:board", value: $board}
				]
			}
		},
		components: $components,
		dependencies: [{
			ref: ("endpoint-boot-image@" + $commit),
			dependsOn: [$components[]."bom-ref"]
		}]
	}'
