#!/usr/bin/env bash
# SPDX-License-Identifier: AGPL-3.0-only
#
# Source validation, formatting and lint checks. CI runs exactly this script,
# so a clean local run means a clean CI run.
#
#   tool/lint.sh            run every check
#   tool/lint.sh <check>... run the named checks only
#   tool/lint.sh fix        rewrite files to satisfy the formatters
#
# Checks: source format-cpp format-shell shell yaml markdown workflows
#         complexity secrets
# Needs clang-format (Ubuntu 24.04 package, version 18) plus the pinned tools
# that tool/ci/install-tools.sh puts into work/ci-tools.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
"$root/tool/ci/install-tools.sh"
PATH="${CI_TOOLS_DIR:-$root/work/ci-tools}/bin:$PATH"

# Tracked files only, so nothing under work/ is ever inspected.
cpp_files() { git ls-files -- '*.cc' '*.h'; }
shell_files() { git ls-files -- '*.sh'; }

# Coding rule: every source file carries an SPDX identifier. Files must end
# with a newline, hold no CR line endings and no trailing whitespace.
check_source() {
	local status=0 file
	while IFS= read -r file; do
		case "$file" in
		LICENSE | *.json | *.txt | *.md | .gitignore | .editorconfig | .github/CODEOWNERS) ;;
		*)
			if ! grep -q 'SPDX-License-Identifier: AGPL-3.0-only' < <(head -n 5 "$file"); then
				echo "$file: missing SPDX-License-Identifier in first 5 lines" >&2
				status=1
			fi
			;;
		esac
		[ "$file" = LICENSE ] && continue
		if grep -q $'\r' "$file"; then
			echo "$file: CR line ending" >&2
			status=1
		fi
		if grep -nE '[[:space:]]+$' "$file" >/dev/null; then
			echo "$file: trailing whitespace" >&2
			status=1
		fi
		if [ -s "$file" ] && [ -n "$(tail -c 1 "$file")" ]; then
			echo "$file: no newline at end of file" >&2
			status=1
		fi
	done < <(git ls-files)
	# Nothing large or binary belongs in this repository.
	while IFS= read -r file; do
		if [ "$(wc -c <"$file")" -gt 262144 ]; then
			echo "$file: larger than 256 KiB" >&2
			status=1
		fi
	done < <(git ls-files)
	return "$status"
}

check_format_cpp() { cpp_files | xargs -r clang-format --dry-run --Werror; }
check_format_shell() { shell_files | xargs -r shfmt -d; }
check_shell() { shell_files | xargs -r shellcheck -x; }
check_yaml() { yamllint --strict .; }
check_markdown() { markdownlint-cli2; }

check_workflows() {
	actionlint
	# Offline audits only: no token leaves the machine.
	zizmor --offline --persona pedantic .github/
}

# Coding rule 4 (function length at most 60 lines) and a cyclomatic
# complexity ceiling of 10 per function, for own C++ code.
check_complexity() {
	cpp_files | xargs -r lizard --CCN 10 --length 60 --arguments 6 --warnings_only
}

# Scan of the commit history reachable from HEAD, which covers every tracked
# file and nothing under work/. CI additionally scans all refs.
check_secrets() { gitleaks git --no-banner --redact .; }

fix() {
	cpp_files | xargs -r clang-format -i
	shell_files | xargs -r shfmt -w
}

all=(source format-cpp format-shell shell yaml markdown workflows complexity secrets)
if [ "${1:-}" = fix ]; then
	fix
	exit 0
fi

failed=""
if [ "$#" -gt 0 ]; then
	checks=("$@")
else
	checks=("${all[@]}")
fi
for check in "${checks[@]}"; do
	case " ${all[*]} " in
	*" $check "*) ;;
	*)
		echo "Unknown check: $check" >&2
		exit 2
		;;
	esac
	echo "== $check"
	if ! "check_${check//-/_}"; then
		failed="$failed $check"
	fi
done
if [ -n "$failed" ]; then
	echo "FAILED:$failed" >&2
	exit 1
fi
echo "All checks passed"
