# CI, quality and security controls

This document maps the project's "GitHub Actions: Engineering, Quality and
Security Standard" (version 1.0, 12 December 2026) onto this repository. It
states what is implemented, what is planned, what does not apply and why, and
which risks remain.

## Technology profile

The profile follows what the repository actually contains (standard,
acceptance criterion 12).

| Technology | Present | Profile applied |
| --- | --- | --- |
| C++ (Genode components) | Yes | 8.2 C/C++ and 8.6 embedded firmware |
| Shell and Make tooling | Yes | 8.4 shell |
| YAML (workflows, configuration) | Yes | 8.5, YAML parts only |
| Markdown | Yes | markdownlint |
| Tcl run scripts, Genode HID configuration | Yes | No mature linter exists. Exercised by the QEMU run on every change |
| Python, JavaScript, Go, Java | No | Not applied. `tool/ci` holds lock files for lint tools only, nothing that ships |
| Rust | No | Not applied. Genode documents no supported Rust path (limitation 3) |
| Docker, Compose, Kubernetes, Terraform, Ansible | No | Hadolint, Trivy, Checkov, kubeconform, TFLint, Ansible Lint not applied |
| Network service with an HTTP or API surface | No | DAST (ZAP, Nuclei, Schemathesis) not applied. The endpoint's network behaviour is tested in QEMU scenarios from M3 |

Supported target: `x86_64`, kernel NOVA, board `pc`, in QEMU. The Lenovo
ThinkCentre M920q joins the matrix at M2 through hardware-in-the-loop tests.

## Pipeline stages

| # | Stage | Implementation | Workflow / job | Status |
| --- | --- | --- | --- | --- |
| 01 | Source validation | SPDX identifier, line endings, trailing whitespace, final newline, file size | `quality.yml` / `lint` | Implemented |
| 02 | Workflow validation | actionlint, zizmor (pedantic persona, offline) | `quality.yml` / `lint` | Implemented |
| 03 | Formatting | clang-format, shfmt | `quality.yml` / `lint` | Implemented |
| 04 | Linting | ShellCheck, yamllint, markdownlint-cli2 | `quality.yml` / `lint` | Implemented |
| 04 | Linting | Documentation: generated indexes current, decision records well formed, local links resolve; documentation impact of architecture-relevant changes ([documentation guide](documentation.md)) | `docs.yml` / `docs`, `docs-impact` | Implemented |
| 05 | Static analysis | Clang static analyser through Genode's `STATIC_ANALYZE` and clang-tidy, both with the compiler flags of the real build | `ci.yml` / `build-and-test` | Implemented |
| 05 | Static analysis | cppcheck; Lizard for complexity and function length; textual checks for coding rules 3, 5, 8 and 9 | `quality.yml` / `lint` | Implemented |
| 06 | Security analysis | Gitleaks over the full history | `security.yml` / `secrets` | Implemented |
| 06 | Security analysis | CodeQL (`security-extended`) over own C++ without a build, and over the workflows | `codeql.yml` / `Analyze (c-cpp)`, `Analyze (actions)` | Implemented |
| 07 | Dependency auditing | Dependabot for actions and lint-tool lock files; inputs pinned by commit and checksum | `dependabot.yml`, `pins.env` | Implemented |
| 07 | Dependency auditing | CycloneDX SBOM of the pinned inputs matched against the Grype vulnerability database, with expiring exceptions | `dependency-audit.yml` / `sbom-audit` | Implemented |
| 07 | Dependency auditing | Genode pin integrity (tag still at the pinned commit) and an issue when a newer release exists | `dependency-audit.yml` / `pins` | Implemented |
| 07 | Dependency auditing | Dependency review of pull requests; OpenSSF Scorecard | `security.yml` / `dependency-review`; `scorecard.yml` | Implemented |
| 08 | Unit testing | Host-side tests of the log forwarder's Genode-free logic, built with the address and undefined-behaviour sanitisers | `ci.yml` / `build-and-test` | Implemented for the log forwarder |
| 08 | Fuzz testing | libFuzzer harness over the same logic with property checks (sanitised output is printable ASCII, frames match their RFC 5425 octet count, calendar conversion round-trips). Committed corpus replayed on every change, 60 seconds of fuzzing per change, 15 minutes weekly | `host-tests.yml` / `fuzz` | Implemented |
| 09 | Integration testing | M1, M3 and M4 scenarios in QEMU: session routing, denial, quota containment, default-deny network routing, log delivery over TLS with receiver loss and impostors | `ci.yml` / `build-and-test` | Implemented |
| 10 | Compatibility testing | One supported target today, so no matrix | | Applies from M2 |
| 11 | Build validation | Full boot image build with `-Werror`; size report of own components and boot images in the run summary | `ci.yml` / `build-and-test` | Implemented |
| 12 | Coverage analysis | Clang source-based line and branch coverage of the host-testable logic, reported in the run summary, with floors in `tool/ci/coverage.floor` | `host-tests.yml` / `coverage` | Implemented. Code that needs Genode to run is not measured (R10) |
| 13 | Performance testing | None | | Not applicable yet: no performance requirement is defined |
| 14 | Release validation | Checksums, provenance, SBOM attached to a release | | Planned (priority 4). The SBOM generator exists (`tool/sbom.sh`) |

Local equivalents: `make lint`, `make m1`, `make m3`, `make m4`, `make test`, `make analyze`,
`make tidy`, `make coverage`, `make fuzz`, `tool/audit.sh`, `tool/sbom.sh`.

Semgrep is not used, which deviates from the standard's priority 2 list.
It was trialled: the community edition installs 72 Python packages, one of
them (`mcp`, pinned exactly by Semgrep) with a high-severity advisory that
the dependency review rejected, and its C++ parser could not tell `new T()`
from braced initialisation. The four project rules it carried are matched
textually in `tool/lint.sh` instead, and CodeQL covers semantic security
analysis. Revisit if own code grows beyond what textual rules can police.

## Workflow hardening

- Workflow-level `permissions: contents: read`. Write scopes are granted per
  job and only where needed: `issues: write` for the release watch and for
  the report of dead documentation links, `security-events: write` for
  CodeQL and Scorecard uploads, `id-token: write` for Scorecard's signed
  result.
- Actions pinned to full commit SHAs. All are GitHub-authored except
  `ossf/scorecard-action`.
- Lint and scan tools are not consumed as third-party actions. They are
  fetched as release binaries verified by SHA-256 (`tool/ci/tools.env`) or
  installed from hash-locked files (`tool/ci/requirements.txt`,
  `tool/ci/package-lock.json`).
- `pull_request` only. No `pull_request_target`, no `workflow_run`.
- `persist-credentials: false` on every checkout, a timeout on every job,
  concurrency groups that cancel superseded pull-request runs.
- GitHub-hosted runners only. No self-hosted runner exists. One will be
  needed for hardware-in-the-loop tests at M2 and must follow section 7.4 of
  the standard.
- No secrets are defined, so none can leak to pull-request code.

## Quality gates

| Finding | Action |
| --- | --- |
| Exposed secret | Blocks merge. Revoke and rotate before anything else |
| Formatting, lint, workflow audit or complexity failure | Blocks merge |
| Build failure, compiler warning, failed QEMU scenario | Blocks merge |
| Any static analyser finding | Blocks merge (coding rule 10: zero findings) |
| Critical or high vulnerability in a pinned input | Fails `sbom-audit`. Move the pin or record an exception |
| Medium vulnerability | Fix or record an exception |
| Low vulnerability | Track in an issue |

Complexity limits for own C++ code: cyclomatic complexity at most 10,
function length at most 60 lines (coding rule 4), at most 6 parameters.

## Exception register

An exception needs every field and an expiry date. Expired entries are
removed or renewed in a pull request, never left in place.

| ID | Finding | Component | Risk assessment | Justification | Compensating controls | Owner | Expires | Remediation plan |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| EX-1 | CVE-2020-22283: out-of-bounds read in lwIP's ICMPv6 error path, fixed in lwIP 2.1.3 | lwIP 2.1.2 as pinned by Genode 26.11, built with `LWIP_IPV6=1` | Vulnerable code is in the image. Reaching it needs an IPv6 packet delivered to the lwIP instance. Impact is disclosure of memory of the one component that links lwIP | Fix requires a newer lwIP in Genode or a local patch to a pinned port | The NIC router forwards ARP and IPv4 only and drops every other frame type (`repos/os/src/server/nic_router/interface.cc`), and it is the only path to the component | RUSTY | 2027-03-31 | Raise with Genode upstream; re-check at Genode 27.02; otherwise carry a patch or build lwIP with IPv6 off |
| EX-2 | CVE-2020-22284: overflow in lwIP's `zepif_linkoutput`, fixed in lwIP 2.1.3 | lwIP 2.1.2 as pinned by Genode 26.11 | Not affected: `zepif.c` belongs to lwIP's 6LoWPAN file list, which Genode's `lwip.mk` does not compile | Scanner matches by version, not by compiled files | None needed | RUSTY | 2027-03-31 | Lapses when the pin moves to an lwIP of 2.1.3 or later |
| EX-3 | 21 critical and high findings against OpenSSL 1.1.1w, listed one per line in `tool/ci/vuln-exceptions.txt`: CVE-2024-5535, CVE-2024-9143, CVE-2025-9230, CVE-2025-69421, CVE-2026-28388, CVE-2026-28389, CVE-2026-28390, CVE-2026-34180, CVE-2026-45447, CVE-2026-7383, CVE-2026-9076, CVE-2026-54874, CVE-2026-84782, CVE-2026-107493, CVE-2026-107496, CVE-2024-4741, CVE-2025-69419, CVE-2025-69420, CVE-2026-28387, CVE-2026-63072, CVE-2026-84786 | OpenSSL 1.1.1w (`openssl-minimal`) as pinned by Genode 26.11, linked into `log_forwarder` only | Not assessed per finding. The library is in the image and parses handshake data before the peer is authenticated. Worst case is code execution in the forwarder, which holds the client key and sees every log line | The pinned Genode release has no other TLS library; the maintainer decided to merge M4 for lab use and replace the library next ([ADR-0016](adr/0016-openssl-1-1-1w-for-lab-use-only.md)) | TLS 1.3 client only, one destination enforced by the NIC router, one pinned CA. Procedural: lab networks only (limitations entry 15). Findings published later are not covered and block | RUSTY | 2027-01-31 | Replace the library with a maintained one (candidate: OpenSSL 3.5 from genode-world). Not to be renewed as it stands: triage each finding if the replacement is late |

## cppcheck suppressions

cppcheck runs without the Genode headers, so these checks are switched off
in `tool/ci/cppcheck-suppressions.txt`:

| Check | Reason |
| --- | --- |
| `noExplicitConstructor` | Genode convention: single-argument constructors of components and sessions are not marked `explicit` |
| `unusedStructMember` | False positive: members are used through Genode's RPC marshalling, which cppcheck cannot see |
| `ignoredReturnValue` | False positive: `Genode::log()` is taken for the C library's `log()`. Unchecked results are caught by `-Werror` with `[[nodiscard]]` instead |
| `missingInclude`, `missingIncludeSystem` | Expected, the headers are deliberately not provided |

## Residual risks

| # | Risk | Mitigation in place | Revisit when |
| --- | --- | --- | --- |
| R1 | Single maintainer: no independent human review. A mistake or a compromised maintainer account can merge any change that passes the automated checks | Pull requests mandatory, required checks, no bypass for administrators, CODEOWNERS ready for a second reviewer, two-factor authentication on the account | A second maintainer joins |
| R2 | The Genode commit, toolchain, ports and the tool binaries in `tool/ci/tools.env` are outside Dependabot's reach | Pinned by commit or SHA-256, changed only by pull request. A weekly job checks the Genode tag and opens an issue for a newer release. Tool binaries are updated by hand | A tool binary falls a major version behind |
| R9 | Coding rules 3, 5 and 9 are matched textually, so a construct hidden behind a macro or alias would pass. Rule 8 bans such macros in own code | Review; clang-tidy covers `malloc`, `goto`, recursion and pointer arithmetic on the syntax tree | Own code outgrows textual rules |
| R10 | Coverage and fuzzing reach only logic that is free of Genode dependencies. Component glue, session handling and the TLS link are exercised by the QEMU scenarios without a coverage figure | Coding rules keep parsing and formatting logic in Genode-free headers so that it stays testable | A component grows logic that cannot be moved into such a header |
| R3 | Vulnerability matching covers only ports with a CPE in `tool/ci/cpe.map` (lwIP, Linux, FreeBSD libc). Genode itself, NOVA, the GRUB fork and jitterentropy have no usable identifier and are not matched | Quarterly review at each Genode release (limitation 8) | Each Genode release |
| R4 | clang-format cannot express the Genode coding style exactly. Own code uses a clang-format style that keeps tabs and brace placement but differs from upstream Genode in detail | Style is enforced mechanically and applies to own code only | Never, unless code is contributed upstream |
| R5 | Tcl run scripts and HID configuration have no static check | Executed in QEMU on every change | A linter becomes available |
| R7 | Linux and FreeBSD libc findings are report-only. Their CPEs cover a whole operating system of which the image holds one driver and a C library, so most matches concern absent code and gating on them would keep the audit permanently red | Findings are kept as an artefact of every run. The Linux driver runs isolated in its own component (limitation 4) | A driver or libc finding is confirmed to apply |
| R8 | CodeQL extracts C++ without a build, so code behind unresolved Genode headers is analysed less precisely | clang-tidy and the Clang static analyser run with the full build flags | A traced build under CodeQL is worth its 15 minutes per run |
| R6 | GitHub-hosted runner images change weekly; `apt` packages on them are not pinned | Genode toolchain is pinned by checksum; lint tools are pinned | Release builds move to a pinned container (priority 4) |

## Evidence and retention

The SBOM, the full scan result and the audit summary are uploaded as an
artefact of every `sbom-audit` run and kept for 90 days. Workflow logs and results are kept by GitHub for the repository's retention
period (90 days by default). Evidence that must outlive that period, such as
release checksums, SBOMs and attestations, is attached to releases.

Repository settings that complete these controls are listed in
[repo-settings.md](repo-settings.md).
