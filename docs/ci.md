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
| 05 | Static analysis | Clang static analyser through Genode's `STATIC_ANALYZE`; Lizard for complexity and function length | `ci.yml` / `build-and-test`; `quality.yml` / `lint` | Implemented |
| 05 | Static analysis | clang-tidy, cppcheck | | Planned (priority 2) |
| 06 | Security analysis | Gitleaks over the full history | `security.yml` / `secrets` | Implemented |
| 06 | Security analysis | CodeQL, Semgrep | | Planned (priority 2). CodeQL needs a public repository or GitHub Code Security |
| 07 | Dependency auditing | Dependabot for actions and lint-tool lock files; inputs pinned by commit and checksum | `dependabot.yml`, `pins.env` | Implemented |
| 07 | Dependency auditing | Upstream release watch for the Genode pin; dependency review; OpenSSF Scorecard | | Planned (priority 2) |
| 08 | Unit testing | Host-side tests of hardware-independent logic | | Planned (priority 3). M1 has no such logic to test yet |
| 09 | Integration testing | M1 and M3 scenarios in QEMU: session routing, denial, quota containment, default-deny network routing | `ci.yml` / `build-and-test` | Implemented |
| 10 | Compatibility testing | One supported target today, so no matrix | | Applies from M2 |
| 11 | Build validation | Full boot image build with `-Werror` | `ci.yml` / `build-and-test` | Implemented |
| 12 | Coverage analysis | gcov over host-side tests | | Planned with stage 08 |
| 13 | Performance testing | None | | Not applicable yet: no performance requirement is defined |
| 14 | Release validation | Checksums, SBOM, provenance | | Planned (priority 4) |

Local equivalents: `make lint`, `make m1`, `make m3`, `make analyze`.

## Workflow hardening

- Workflow-level `permissions: contents: read`; no job holds a write token.
- Actions pinned to full commit SHAs. Only GitHub-authored actions are used.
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
| Critical or high vulnerability in a pinned input | Blocks release. Move the pin or record an exception |
| Medium vulnerability | Fix or record an exception |
| Low vulnerability | Track in an issue |

Complexity limits for own C++ code: cyclomatic complexity at most 10,
function length at most 60 lines (coding rule 4), at most 6 parameters.

## Exception register

An exception needs every field and an expiry date. Expired entries are
removed or renewed in a pull request, never left in place.

| ID | Finding | Component | Risk assessment | Justification | Compensating controls | Owner | Expires | Remediation plan |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| | None | | | | | | | |

## Residual risks

| # | Risk | Mitigation in place | Revisit when |
| --- | --- | --- | --- |
| R1 | Single maintainer: no independent human review. A mistake or a compromised maintainer account can merge any change that passes the automated checks | Pull requests mandatory, required checks, no bypass for administrators, CODEOWNERS ready for a second reviewer, two-factor authentication on the account | A second maintainer joins |
| R2 | The Genode commit, toolchain, ports and the tool binaries in `tool/ci/tools.env` are outside Dependabot's reach | Pinned by commit or SHA-256, changed only by pull request | Upstream release watch lands (priority 2) |
| R3 | No CVE feed covers Genode components as a package ecosystem, so scanners such as OSV-Scanner have nothing to match | Quarterly review at each Genode release (limitation 8) | Third-party ports with CPE identifiers (lwIP at M3) enter the build |
| R4 | clang-format cannot express the Genode coding style exactly. Own code uses a clang-format style that keeps tabs and brace placement but differs from upstream Genode in detail | Style is enforced mechanically and applies to own code only | Never, unless code is contributed upstream |
| R5 | Tcl run scripts and HID configuration have no static check | Executed in QEMU on every change | A linter becomes available |
| R6 | GitHub-hosted runner images change weekly; `apt` packages on them are not pinned | Genode toolchain is pinned by checksum; lint tools are pinned | Release builds move to a pinned container (priority 4) |

## Evidence and retention

Workflow logs and results are kept by GitHub for the repository's retention
period (90 days by default). Evidence that must outlive that period, such as
release checksums, SBOMs and attestations, is attached to releases.

Repository settings that complete these controls are listed in
[repo-settings.md](repo-settings.md).
