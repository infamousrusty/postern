#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Documentation maintenance. Deterministic and offline, apart from the one
# command that says otherwise. CI runs exactly this script (docs.yml).
#
#   tool/docs.sh index           regenerate the generated indexes in place
#   tool/docs.sh check           indexes current, decision records well
#                                formed, every local link and anchor resolves
#   tool/docs.sh adr "<title>"   start the next numbered decision record
#   tool/docs.sh impact <base> <head>
#                                fail if the commits change paths listed in
#                                tool/docs-impact.rules without a matching
#                                documentation change. The pull-request label
#                                docs-not-needed (DOCS_IMPACT_LABELS) waives it
#   tool/docs.sh links-external  request every http(s) link (needs network)
#   tool/docs.sh selftest        prove that the checks detect seeded defects
#
# Needs: bash, git, awk, sed, diff; curl for links-external.
set -euo pipefail

self="$(cd "$(dirname "$0")" && pwd)/$(basename "$0")"
root="${DOCS_ROOT:-$(cd "$(dirname "$0")/.." && pwd)}"
cd "$root"

adr_dir=docs/adr
doc_index=docs/README.md
adr_index=$adr_dir/README.md
rules=tool/docs-impact.rules
waiver_label="docs-not-needed"
status=0

fail() {
	echo "$*" >&2
	status=1
}

# Tracked and new Markdown files, never anything ignored such as work/.
md_files() {
	local file
	git ls-files -co --exclude-standard -- '*.md' | LC_ALL=C sort -u | while IFS= read -r file; do
		if [ -f "$file" ]; then echo "$file"; fi
	done
}

adr_files() {
	local file
	for file in "$adr_dir"/[0-9][0-9][0-9][0-9]-*.md; do
		if [ -f "$file" ]; then echo "$file"; fi
	done
}

# First level-one heading of a Markdown file.
title_of() { awk '/^# / { sub(/^# /, ""); print; exit }' "$1"; }

# Value of a "- Name: value" line in the header of a decision record, which
# ends at the first section heading.
adr_field() {
	awk -v key="- $2: " '
		/^## / { exit }
		index($0, key) == 1 { print substr($0, length(key) + 1); exit }
	' "$1"
}

# --- generated indexes -----------------------------------------------------

gen_adr_index() {
	local file base title
	echo
	echo "| ADR | Decision | Status | Date |"
	echo "| --- | --- | --- | --- |"
	adr_files | while IFS= read -r file; do
		base="$(basename "$file")"
		title="$(title_of "$file")"
		echo "| [${base%%-*}]($base) | ${title#ADR-*: } | $(adr_field "$file" Status) | $(adr_field "$file" Date) |"
	done
	echo
}

# Every document except the decision records (indexed above), templates and
# files that configure GitHub rather than document the project.
gen_doc_index() {
	local file
	echo
	echo "| Document | File |"
	echo "| --- | --- |"
	md_files | while IFS= read -r file; do
		case "$file" in
		"$doc_index" | "$adr_dir"/[0-9]* | */template.md | .github/*) continue ;;
		docs/*) echo "| $(title_of "$file") | [\`${file#docs/}\`](${file#docs/}) |" ;;
		*/*) continue ;;
		*) echo "| $(title_of "$file") | [\`$file\`](../$file) |" ;;
		esac
	done
	echo
}

# render <file> <name> <generator>: print <file> with the block between the
# "BEGIN GENERATED: <name>" and "END GENERATED: <name>" comments replaced.
render() {
	local file="$1" begin="<!-- BEGIN GENERATED: $2 -->" end="<!-- END GENERATED: $2 -->"
	if ! grep -qxF "$begin" "$file" || ! grep -qxF "$end" "$file"; then
		echo "$file: markers for generated block '$2' not found" >&2
		return 1
	fi
	"$3" | awk -v begin="$begin" -v end="$end" -v file="$file" '
		{ generated[++n] = $0 }
		END {
			while ((getline line < file) > 0) {
				if (line == end) skip = 0
				if (!skip) print line
				if (line == begin) {
					for (i = 1; i <= n; i++) print generated[i]
					skip = 1
				}
			}
		}'
}

# Each line: file, block name, generator.
indexes() {
	echo "$adr_index decisions gen_adr_index"
	echo "$doc_index documents gen_doc_index"
}

cmd_index() {
	local file name generator tmp
	tmp="$(mktemp)"
	while read -r file name generator; do
		render "$file" "$name" "$generator" >"$tmp"
		if ! cmp -s "$tmp" "$file"; then
			cat "$tmp" >"$file"
			echo "updated $file"
		fi
	done < <(indexes)
	rm -f "$tmp"
}

check_indexes() {
	local file name generator
	while read -r file name generator; do
		if ! render "$file" "$name" "$generator" | diff -u "$file" - >&2; then
			fail "$file: generated index is out of date; run 'make docs' and commit the result"
		fi
	done < <(indexes)
}

# --- decision records ------------------------------------------------------

check_adr() {
	local file="$1" number="$2" base heading field target section
	base="$(basename "$file")"
	if ! [[ $base =~ ^[0-9]{4}(-[a-z0-9]+)+\.md$ ]]; then
		fail "$file: name must be NNNN-lower-case-words.md"
	fi
	if [ "${base%%-*}" != "$number" ]; then
		fail "$file: expected number $number; records are numbered without gaps or duplicates"
	fi
	heading="$(head -n 1 "$file")"
	if ! [[ $heading =~ ^#\ ADR-${base%%-*}:\ .+ ]]; then
		fail "$file: first line must be '# ADR-${base%%-*}: <title>'"
	fi
	field="$(adr_field "$file" Status)"
	case "$field" in
	Proposed | Accepted | Rejected | Deprecated) ;;
	"Superseded by [ADR-"*)
		target="${field#*\](}"
		if [ ! -f "$adr_dir/${target%)}" ]; then
			fail "$file: superseding record '${target%)}' does not exist"
		fi
		;;
	*) fail "$file: Status must be Proposed, Accepted, Rejected, Deprecated or 'Superseded by [ADR-NNNN](file)'" ;;
	esac
	field="$(adr_field "$file" Date)"
	if ! [[ $field =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]]; then
		fail "$file: Date must be YYYY-MM-DD"
	fi
	for section in Context Decision Consequences; do
		if ! grep -qx "## $section" "$file"; then
			fail "$file: section '## $section' is missing"
		fi
	done
}

check_adrs() {
	local file count=0
	while IFS= read -r file; do
		count=$((count + 1))
		check_adr "$file" "$(printf '%04d' "$count")"
	done < <(adr_files)
}

# --- links -------------------------------------------------------------------

# Print "line<TAB>target" for every inline link, image, reference
# definition and <http...> autolink outside code blocks and code spans.
links_of() {
	awk '
		/^[ \t]*(```|~~~)/ { fence = !fence; next }
		fence { next }
		{
			line = $0
			gsub(/`[^`]*`/, "", line)
			if (match(line, /^ *\[[^]^][^]]*\]:[ \t]+[^ \t]+/)) {
				target = substr(line, RSTART, RLENGTH)
				sub(/^ *\[[^]]+\]:[ \t]+/, "", target)
				print FNR "\t" target
			}
			while (match(line, /\]\([^) \t]+[^)]*\)/)) {
				target = substr(line, RSTART + 2, RLENGTH - 3)
				sub(/[ \t].*$/, "", target)
				gsub(/^<|>$/, "", target)
				print FNR "\t" target
				line = substr(line, RSTART + RLENGTH)
			}
			line = $0
			gsub(/`[^`]*`/, "", line)
			while (match(line, /<https?:\/\/[^> \t]+>/)) {
				print FNR "\t" substr(line, RSTART + 1, RLENGTH - 2)
				line = substr(line, RSTART + RLENGTH)
			}
		}' "$1"
}

# Print the anchor of every heading the way GitHub derives it: lower case,
# punctuation dropped, spaces to hyphens, "-1", "-2" for repeated headings.
anchors_of() {
	awk '
		/^[ \t]*(```|~~~)/ { fence = !fence; next }
		fence || !/^#+ / { next }
		{
			h = $0
			sub(/^#+ +/, "", h)
			sub(/ +#+ *$/, "", h)
			while (match(h, /\[[^]]*\]\([^)]*\)/)) {
				text = substr(h, RSTART + 1, RLENGTH - 1)
				sub(/\]\(.*$/, "", text)
				h = substr(h, 1, RSTART - 1) text substr(h, RSTART + RLENGTH)
			}
			h = tolower(h)
			gsub(/[^a-z0-9 _-]/, "", h)
			gsub(/ /, "-", h)
			n = seen[h]++
			print (n ? h "-" n : h)
		}' "$1"
}

# check_link <file> <line> <target>: a local target must exist inside the
# repository, and a fragment must match a heading of the target document.
check_link() {
	local file="$1" line="$2" target="$3" path fragment="" resolved
	case "$target" in
	http://* | https://* | mailto:*) return 0 ;;
	esac
	path="${target%%#*}"
	if [ "$path" != "$target" ]; then fragment="${target#*#}"; fi
	case "$path" in
	"") resolved="$file" ;;
	/*) resolved="${path#/}" ;;
	*) resolved="$(dirname "$file")/$path" ;;
	esac
	resolved="$(realpath -m --relative-to=. "$resolved")"
	case "$resolved" in
	../* | /*)
		fail "$file:$line: link leaves the repository: $target"
		return 0
		;;
	esac
	if [ ! -e "$resolved" ]; then
		fail "$file:$line: broken link: $target"
		return 0
	fi
	if [ -n "$fragment" ] && [ -f "$resolved" ] && [[ $resolved == *.md ]]; then
		if ! grep -qxF -- "$fragment" < <(anchors_of "$resolved"); then
			fail "$file:$line: no heading '#$fragment' in $resolved"
		fi
	fi
}

check_links() {
	local file line target
	while IFS= read -r file; do
		while IFS=$'\t' read -r line target; do
			check_link "$file" "$line" "$target"
		done < <(links_of "$file")
	done < <(md_files)
}

cmd_check() {
	check_indexes
	check_adrs
	check_links
	if [ "$status" -ne 0 ]; then
		echo "Documentation checks FAILED" >&2
		exit 1
	fi
	echo "Documentation checks passed"
}

# --- external links ----------------------------------------------------------

# Only an answer that proves a page is gone counts as broken: 404, 410, or
# no answer at all. Sites that refuse automated clients (401, 403, 429) and
# server errors are listed as unverified and do not fail the run.
cmd_links_external() {
	local file url code broken=0
	while IFS= read -r url; do
		code="$(curl -sS -o /dev/null -L --max-time 30 --retry 2 --retry-delay 5 \
			-A "docs-link-check" -w '%{http_code}' "$url" 2>/dev/null || true)"
		case "$code" in
		2* | 3*) ;;
		404 | 410 | 000 | "")
			echo "BROKEN ($code) $url"
			broken=$((broken + 1))
			;;
		*) echo "unverified ($code) $url" ;;
		esac
	done < <(md_files | while IFS= read -r file; do
		links_of "$file" | cut -f 2
	done | grep -E '^https?://' | sed 's/#.*$//' | LC_ALL=C sort -u)
	if [ "$broken" -gt 0 ]; then
		echo "$broken broken external link(s)" >&2
		exit 1
	fi
	echo "No broken external links"
}

# --- new decision record -------------------------------------------------------

cmd_adr() {
	local title="${1:-}" slug last=0 number file
	if [ -z "$title" ]; then
		echo "Usage: $0 adr \"<title>\"   (or: make adr TITLE=\"<title>\")" >&2
		exit 2
	fi
	slug="$(printf '%s' "$title" | tr '[:upper:]' '[:lower:]' | sed -E 's/[^a-z0-9]+/-/g; s/^-+|-+$//g')"
	if [ -z "$slug" ]; then
		echo "Title needs at least one letter or digit" >&2
		exit 2
	fi
	while IFS= read -r file; do
		last="$(basename "$file")"
		last="${last%%-*}"
	done < <(adr_files)
	number="$(printf '%04d' "$((10#$last + 1))")"
	file="$adr_dir/$number-$slug.md"
	sed -e "s/^# ADR-NNNN: .*/# ADR-$number: $(printf '%s' "$title" | sed 's/[&/\]/\\&/g')/" \
		-e "s/^- Date: .*/- Date: $(date -u +%F)/" "$adr_dir/template.md" >"$file"
	cmd_index
	echo "created $file"
}

# --- documentation impact ------------------------------------------------------

# matches <path> <pattern>...: shell patterns, where * also crosses "/".
matches() {
	local path="$1" pattern
	shift
	for pattern in "$@"; do
		# shellcheck disable=SC2254 # the pattern is meant to be a glob
		case "$path" in $pattern) return 0 ;; esac
	done
	return 1
}

cmd_impact() {
	local base="${1:-}" head="${2:-}" kind pattern docs change path hit satisfied i
	local -a changed_status=() changed_path=() doc_patterns=()
	if [ -z "$base" ] || [ -z "$head" ]; then
		echo "Usage: $0 impact <base-commit> <head-commit>" >&2
		exit 2
	fi
	case ",${DOCS_IMPACT_LABELS:-}," in
	*",$waiver_label,"*)
		echo "Label '$waiver_label' is set: documentation impact check waived"
		return 0
		;;
	esac
	while IFS=$'\t' read -r change path; do
		changed_status+=("$change")
		changed_path+=("$path")
	done < <(git diff --name-status --no-renames "$base...$head")

	while read -r kind pattern docs; do
		case "$kind" in "" | "#"*) continue ;; esac
		read -r -a doc_patterns <<<"$docs"
		hit=""
		satisfied=""
		for i in "${!changed_path[@]}"; do
			path="${changed_path[$i]}"
			if matches "$path" "${doc_patterns[@]}"; then satisfied=yes; fi
			if [ "$kind" = add-del ] && [ "${changed_status[$i]}" = M ]; then continue; fi
			if matches "$path" "$pattern"; then hit="$hit $path"; fi
		done
		if [ -n "$hit" ] && [ -z "$satisfied" ]; then
			fail "Changed:$hit"
			fail "  expected a change to one of: $docs"
		fi
	done <"$rules"

	if [ "$status" -ne 0 ]; then
		echo "These paths define architecture, policy or pinned inputs (see $rules)." >&2
		echo "Update the documentation or add a decision record ('make adr') in this" >&2
		echo "pull request. If the change truly needs neither, a maintainer applies" >&2
		echo "the label '$waiver_label'." >&2
		exit 1
	fi
	echo "Documentation impact check passed"
}

# --- self-test -----------------------------------------------------------------

# expect <pass|fail> <description> <command>...
expect() {
	local want="$1" what="$2" got=pass
	shift 2
	if ! "$@" >/dev/null 2>&1; then got=fail; fi
	if [ "$got" = "$want" ]; then
		echo "ok: $what"
	else
		echo "SELF-TEST FAILED: $what (expected $want, got $got)" >&2
		status=1
	fi
}

selftest_fixture() {
	mkdir -p docs/adr tool src
	git init -q .
	git config user.name selftest
	git config user.email selftest@example.invalid
	git config commit.gpgsign false
	printf '%s\n' '# Fixture' '' 'See [the guide](docs/guide.md#second-part).' >README.md
	printf '%s\n' '# Guide' '' '## First part' '' 'Back to the [start](../README.md).' '' \
		'## Second part' '' '```sh' 'echo "[not a link](missing.md)"' '```' >docs/guide.md
	printf '%s\n' '# Documentation' '' '<!-- BEGIN GENERATED: documents -->' \
		'<!-- END GENERATED: documents -->' >docs/README.md
	printf '%s\n' '# Decisions' '' '<!-- BEGIN GENERATED: decisions -->' \
		'<!-- END GENERATED: decisions -->' >docs/adr/README.md
	printf '%s\n' '# ADR-NNNN: Title' '' '- Status: Proposed' '- Date: YYYY-MM-DD' '' \
		'## Context' '' '## Decision' '' '## Consequences' >docs/adr/template.md
	printf '%s\n' '# policy changes need the guide or a decision record' \
		'any     src/policy*  docs/guide.md docs/adr/*' \
		'add-del src/parts/*  docs/guide.md' >tool/docs-impact.rules
	echo "allow nothing" >src/policy.conf
	"$self" adr "First decision" >/dev/null
	sed -i 's/^- Status: .*/- Status: Accepted/' docs/adr/0001-first-decision.md
	"$self" index >/dev/null
	git add -A
	git commit -q -m base
}

cmd_selftest() {
	local tmp base
	tmp="$(mktemp -d)"
	# shellcheck disable=SC2064 # expand now: tmp is local
	trap "rm -rf '$tmp'" EXIT
	cd "$tmp"
	export DOCS_ROOT="$tmp"
	unset DOCS_IMPACT_LABELS
	selftest_fixture
	base="$(git rev-parse HEAD)"

	expect pass "clean fixture passes" "$self" check

	echo "[gone](docs/gone.md)" >>README.md
	expect fail "broken relative link is reported" "$self" check
	git checkout -q README.md

	echo "[gone](docs/guide.md#third-part)" >>README.md
	expect fail "broken anchor is reported" "$self" check
	git checkout -q README.md

	echo "[out](../../etc/passwd)" >>README.md
	expect fail "link leaving the repository is reported" "$self" check
	git checkout -q README.md

	printf '%s\n' '# Extra' >docs/extra.md
	expect fail "document missing from the index is reported" "$self" check
	"$self" index >/dev/null
	expect pass "regenerated index passes" "$self" check
	rm docs/extra.md
	git checkout -q docs/README.md

	sed -i 's/^- Status: .*/- Status: Maybe/' docs/adr/0001-first-decision.md
	expect fail "unknown decision status is reported" "$self" check
	git checkout -q docs/adr

	sed -i '/^## Consequences$/d' docs/adr/0001-first-decision.md
	expect fail "missing section in a decision record is reported" "$self" check
	git checkout -q docs/adr

	git mv docs/adr/0001-first-decision.md docs/adr/0003-first-decision.md
	sed -i 's/^# ADR-0001/# ADR-0003/' docs/adr/0003-first-decision.md
	"$self" index >/dev/null
	expect fail "gap in decision numbering is reported" "$self" check
	git reset -q --hard "$base"

	echo "allow everything" >src/policy.conf
	git commit -q -am "policy only"
	expect fail "policy change without documentation is reported" "$self" impact "$base" HEAD
	DOCS_IMPACT_LABELS="bug,docs-not-needed" expect pass "waiver label is honoured" \
		"$self" impact "$base" HEAD
	echo "Policy now allows everything." >>docs/guide.md
	git commit -q -am "document it"
	expect pass "policy change with documentation passes" "$self" impact "$base" HEAD
	git reset -q --hard "$base"

	mkdir src/parts
	echo one >src/parts/a
	git add -A
	git commit -q -m "add part"
	expect fail "added file under an add-del rule is reported" "$self" impact "$base" HEAD
	base="$(git rev-parse HEAD)"
	echo two >src/parts/a
	git commit -q -am "modify part"
	expect pass "modified file under an add-del rule passes" "$self" impact "$base" HEAD

	if [ "$status" -ne 0 ]; then exit 1; fi
	echo "Self-test passed"
}

case "${1:-}" in
index) cmd_index ;;
check) cmd_check ;;
adr) cmd_adr "${2:-}" ;;
impact) cmd_impact "${2:-}" "${3:-}" ;;
links-external) cmd_links_external ;;
selftest) cmd_selftest ;;
*)
	sed -n '4,18p' "$0" | sed 's/^# \{0,1\}//' >&2
	exit 2
	;;
esac
