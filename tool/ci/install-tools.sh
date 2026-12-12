#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Install the pinned lint and scan tools into ./work/ci-tools (x86-64 Linux).
# Release binaries are verified against the checksums in tool/ci/tools.env,
# Python tools against the hashes in tool/ci/requirements.txt, and the one
# Node tool against tool/ci/package-lock.json. Idempotent.
# Needs: curl, tar, xz, sha256sum, python3 with venv, npm.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
# shellcheck source=tool/ci/tools.env
. "$root/tool/ci/tools.env"
dest="${CI_TOOLS_DIR:-$root/work/ci-tools}"
bin="$dest/bin"
mkdir -p "$bin" "$dest/dl"

# fetch <url> <sha256> <file>: download and verify, fail on mismatch
fetch() {
	curl -fsSL --retry 3 -o "$3" "$1"
	echo "$2  $3" | sha256sum -c - >/dev/null
}

stamp="$dest/.stamp"
want="$(sha256sum "$root/tool/ci/tools.env" "$root/tool/ci/requirements.txt" \
	"$root/tool/ci/package-lock.json" | sha256sum | cut -d' ' -f1)"
if [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$want" ]; then
	exit 0
fi

gh="https://github.com"

fetch "$gh/koalaman/shellcheck/releases/download/v$SHELLCHECK_VERSION/shellcheck-v$SHELLCHECK_VERSION.linux.x86_64.tar.xz" \
	"$SHELLCHECK_SHA256" "$dest/dl/shellcheck.tar.xz"
tar -xJf "$dest/dl/shellcheck.tar.xz" -C "$dest/dl"
install -m 755 "$dest/dl/shellcheck-v$SHELLCHECK_VERSION/shellcheck" "$bin/shellcheck"

fetch "$gh/mvdan/sh/releases/download/v$SHFMT_VERSION/shfmt_v${SHFMT_VERSION}_linux_amd64" \
	"$SHFMT_SHA256" "$dest/dl/shfmt"
install -m 755 "$dest/dl/shfmt" "$bin/shfmt"

fetch "$gh/rhysd/actionlint/releases/download/v$ACTIONLINT_VERSION/actionlint_${ACTIONLINT_VERSION}_linux_amd64.tar.gz" \
	"$ACTIONLINT_SHA256" "$dest/dl/actionlint.tar.gz"
tar -xzf "$dest/dl/actionlint.tar.gz" -C "$bin" actionlint

fetch "$gh/gitleaks/gitleaks/releases/download/v$GITLEAKS_VERSION/gitleaks_${GITLEAKS_VERSION}_linux_x64.tar.gz" \
	"$GITLEAKS_SHA256" "$dest/dl/gitleaks.tar.gz"
tar -xzf "$dest/dl/gitleaks.tar.gz" -C "$bin" gitleaks

fetch "$gh/anchore/grype/releases/download/v$GRYPE_VERSION/grype_${GRYPE_VERSION}_linux_amd64.tar.gz" \
	"$GRYPE_SHA256" "$dest/dl/grype.tar.gz"
tar -xzf "$dest/dl/grype.tar.gz" -C "$bin" grype

python3 -m venv "$dest/venv"
"$dest/venv/bin/pip" install --quiet --disable-pip-version-check \
	--require-hashes --only-binary :all: -r "$root/tool/ci/requirements.txt"
for tool in yamllint lizard zizmor semgrep; do
	ln -sf "$dest/venv/bin/$tool" "$bin/$tool"
done

mkdir -p "$dest/node"
cp "$root/tool/ci/package.json" "$root/tool/ci/package-lock.json" "$dest/node/"
npm ci --prefix "$dest/node" --ignore-scripts --no-audit --no-fund --silent
ln -sf "$dest/node/node_modules/.bin/markdownlint-cli2" "$bin/markdownlint-cli2"

rm -rf "$dest/dl"
echo "$want" >"$stamp"
echo "CI tools installed: $bin"
