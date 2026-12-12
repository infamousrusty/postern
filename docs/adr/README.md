# Architecture decision records

Each record states one decision, the context it was taken in, the options
that were weighed and what follows from it. Records are written when the
decision is taken and are not kept current afterwards: a changed decision
gets a new record that supersedes the old one. The rules are in
[ADR-0001](0001-record-architecture-decisions.md).

Start a record with `make adr TITLE="Use X for Y"`, which copies
[template.md](template.md) under the next number and refreshes the table
below. The table is generated; do not edit it by hand.

<!-- BEGIN GENERATED: decisions -->

| ADR | Decision | Status | Date |
| --- | --- | --- | --- |
| [0001](0001-record-architecture-decisions.md) | Record architecture decisions | Accepted | 2026-12-12 |
| [0002](0002-genode-instead-of-sel4-microkit.md) | Build on the Genode OS Framework instead of seL4 Microkit | Accepted | 2026-12-12 |
| [0003](0003-nova-kernel.md) | Use the NOVA kernel | Accepted | 2026-12-12 |
| [0004](0004-lenovo-thinkcentre-m920q-target.md) | Target the Lenovo ThinkCentre M920q Tiny | Accepted | 2026-12-12 |
| [0005](0005-cpp-under-adapted-power-of-ten.md) | Write own components in Genode C++ under adapted Power of Ten rules | Accepted | 2026-12-12 |
| [0006](0006-agpl-3-0-only-for-own-code.md) | License own code under AGPL-3.0-only | Accepted | 2026-12-12 |
| [0007](0007-static-single-purpose-images.md) | Ship static, single-purpose boot images | Accepted | 2026-12-12 |
| [0008](0008-pin-upstream-by-commit-and-hash.md) | Pin upstream by commit and content hash, build from source, vendor nothing | Accepted | 2026-12-12 |
| [0009](0009-first-product-secure-console-server.md) | Make the first product a secure console server | Accepted | 2026-12-12 |
| [0010](0010-default-deny-network-through-nic-router.md) | Mediate all network traffic through a default-deny NIC router | Accepted | 2026-12-12 |
| [0011](0011-syslog-over-tls-to-rsyslog.md) | Forward logs as RFC 5424 syslog over TLS to rsyslog | Accepted | 2026-12-12 |
| [0012](0012-sntp-from-internal-time-server.md) | Take time by SNTP from an internal time server | Accepted | 2026-12-12 |
| [0013](0013-pull-requests-only-single-maintainer.md) | Change main only through pull requests and accept the single-maintainer risk | Accepted | 2026-12-12 |
| [0014](0014-ci-tools-by-checksum-github-actions-only.md) | Run CI with GitHub-authored actions only and tools verified by checksum | Accepted | 2026-12-12 |
| [0015](0015-documentation-kept-current-by-deterministic-checks.md) | Keep documentation current with deterministic checks, not automated writes | Accepted | 2026-12-12 |
| [0016](0016-openssl-1-1-1w-for-lab-use-only.md) | OpenSSL 1.1.1w for lab use only | Superseded by [ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md) | 2026-12-12 |
| [0017](0017-own-port-of-openssl-3-5-for-tls.md) | Own port of OpenSSL 3.5 for TLS | Accepted | 2026-12-12 |
| [0018](0018-ssh-on-own-libssh-port-for-the-console.md) | Secure the console connection with SSH on an own port of libssh | Accepted | 2026-12-12 |
| [0019](0019-libssh-port-without-finite-field-diffie-hellman-and-triple-des.md) | libssh port without finite-field Diffie-Hellman and Triple DES | Accepted | 2026-12-12 |

<!-- END GENERATED: decisions -->
