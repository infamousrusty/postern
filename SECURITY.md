# Security policy

## Supported versions

There are no releases yet. Only the `main` branch is maintained.

## Reporting a vulnerability

Report vulnerabilities privately through GitHub's private vulnerability
reporting: open the repository's **Security** tab and choose **Report a
vulnerability**. Do not open a public issue for a suspected vulnerability.

Please include the affected commit, the component or script concerned, how to
reproduce the problem and what an attacker gains.

This is a single-maintainer project. Expect an acknowledgement within seven
days and an assessment within thirty. Fixes are published together with an
advisory once a corrected `main` is available.

## Scope

In scope: this project's own components and run scripts under
`repos/endpoint/`, the build and test tooling under `tool/`, the pinned
inputs in `pins.env` and the CI configuration under `.github/`.

Out of scope here, report upstream instead: the Genode OS Framework, the NOVA
kernel, and ported third-party code. A report is still welcome if this
project pins a vulnerable upstream version or composes upstream parts
insecurely.

## Handling exposed credentials

A credential that reaches the repository is treated as compromised. It is
revoked and rotated first; removing it from the history comes second and does
not replace rotation.

## Known limitations

Accepted weaknesses and the point at which each is revisited are recorded in
[docs/limitations.md](docs/limitations.md). CI controls, vulnerability
thresholds and the exception register are in [docs/ci.md](docs/ci.md).
