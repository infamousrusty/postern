#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Dependency audit: build the SBOM of the pinned inputs and match it against
# the Grype vulnerability database (NVD and others). Writes the SBOM, the
# full scan result and a Markdown summary to work/audit.
#
# Gate (docs/ci.md, quality gates): a critical or high finding fails the
# audit unless tool/ci/vuln-exceptions.txt holds an unexpired exception for
# it. Exceptions have the form "<id> <component> <expiry YYYY-MM-DD> <ref>",
# where <ref> names the entry in the exception register of docs/ci.md. An
# expired exception fails the audit, so no exception becomes permanent.
#
# Report only, never gating: components in REPORT_ONLY. Their CPE covers a
# whole operating system of which the image contains a small part, so most
# matches concern code that is not present (residual risk R7).
# Needs the Genode checkout of 'make setup', jq and network access for the
# database download.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
"$root/tool/ci/install-tools.sh"
PATH="${CI_TOOLS_DIR:-$root/work/ci-tools}/bin:$PATH"
out="${WORK_DIR:-$root/work}/audit"
exceptions="$root/tool/ci/vuln-exceptions.txt"
REPORT_ONLY='["linux", "libc"]'
mkdir -p "$out"

"$root/tool/sbom.sh" >"$out/sbom.cdx.json"
grype "sbom:$out/sbom.cdx.json" --output json --file "$out/grype.json" --quiet

today="$(date -u +%Y-%m-%d)"
valid="$(awk -v today="$today" '$3 >= today { print $1 " " $2 }' "$exceptions" | jq -R . | jq -s .)"
expired="$(awk -v today="$today" '$3 < today' "$exceptions")"

# one row per finding: id, severity, component, version, fixed in
jq -r --argjson report_only "$REPORT_ONLY" --argjson valid "$valid" '
	[.matches[] | {
		id: .vulnerability.id,
		severity: .vulnerability.severity,
		name: .artifact.name,
		version: .artifact.version,
		fix: ((.vulnerability.fix.versions // []) | join(", "))
	}] | unique
	| map(. + {
		gate: (if (.name as $n | $report_only | index($n)) then "report only"
		       elif ((.id + " " + .name) as $k | $valid | index($k)) then "excepted"
		       elif (.severity == "Critical" or .severity == "High") then "BLOCKING"
		       else "track" end)
	})' "$out/grype.json" >"$out/findings.json"

{
	echo "## Dependency audit"
	echo
	echo "Components: $(jq '.components | length' "$out/sbom.cdx.json"). Findings by gate:"
	echo
	jq -r 'group_by(.gate)[] | "- \(.[0].gate): \(length)"' "$out/findings.json"
	echo
	echo "| ID | Severity | Component | Version | Fixed in | Gate |"
	echo "| --- | --- | --- | --- | --- | --- |"
	jq -r '.[] | select(.gate != "report only")
		| "| \(.id) | \(.severity) | \(.name) | \(.version) | \(.fix) | \(.gate) |"' "$out/findings.json"
	echo
	echo "Report-only findings are in the scan result artefact."
} >"$out/summary.md"
cat "$out/summary.md"

status=0
if [ -n "$expired" ]; then
	echo "Error: expired exceptions, renew or remove them in a pull request:" >&2
	echo "$expired" >&2
	status=1
fi
if jq -e 'any(.[]; .gate == "BLOCKING")' "$out/findings.json" >/dev/null; then
	echo "Error: critical or high findings without an exception (see above)" >&2
	status=1
fi
exit "$status"
