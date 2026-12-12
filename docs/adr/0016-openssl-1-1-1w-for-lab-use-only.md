# ADR-0016: OpenSSL 1.1.1w for lab use only

- Status: Superseded by [ADR-0017](0017-own-port-of-openssl-3-5-for-tls.md)
- Date: 2026-12-12
- Deciders: maintainer

## Context

The log forwarder ([ADR-0011](0011-syslog-over-tls-to-rsyslog.md)) needs a
TLS 1.3 client. The only TLS library among the ports of the pinned Genode
release 26.11 is OpenSSL 1.1.1w, the last public release of a series that
reached end of life upstream on 11 September 2023.

The dependency audit matches 1.1.1w against 35 published vulnerabilities:
3 critical, 18 high, 12 medium and 2 low. The 21 critical and high findings
fail the audit and so block the merge of milestone M4
([CI controls](../ci.md), quality gates).

None of the 35 has been assessed for whether the forwarder can reach the
affected code. What is known:

- The forwarder links 29 OpenSSL functions, all of the TLS client, the
  certificate store and PEM loading. It uses no server, DTLS, CMS or
  PKCS#12 interface.
- It connects to one configured address and port, which the NIC router
  enforces, accepts one pinned CA and negotiates TLS 1.3 only.
- It parses handshake data from that peer, or from anyone who can answer
  in the peer's place on the network path, before the peer is
  authenticated.
- A maintained library exists outside the pinned release: the community
  repository genode-world carries OpenSSL 3.5.7 and GnuTLS as Goa projects
  (commit `f643fce`, 10 December 2026). Neither has been built for this
  project. The audit's own data lists fixes in 3.5.8, 3.5.9 and 3.5.10, so
  3.5.7 is itself behind.

M4 runs in QEMU against test servers on the build host. Nothing is
deployed.

## Decision

M4 merges with OpenSSL 1.1.1w, restricted to lab networks, and replacing
the TLS library is the next piece of work after M4.

- Each of the 21 blocking findings gets its own line in
  `tool/ci/vuln-exceptions.txt`, all pointing at one register entry, EX-3,
  and all expiring on 31 January 2027. A finding published later is not
  covered and fails the audit until it is looked at.
- An image containing the forwarder must not be connected to a network
  where an untrusted party can reach the path between the endpoint and the
  log receiver. Limitations register entry 15 states this.
- The exceptions are not to be renewed as they stand. If the replacement
  is not merged by the expiry date, the findings are triaged one by one
  and this record is superseded.

## Alternatives considered

- Hold M4 until the library is replaced. Not chosen: the forwarder, its
  tests and the network policy are independent of the library version,
  the 3.x interface for the functions used is the same, and holding the
  merge would keep that code out of the checks that run on `main`.
- Triage all 35 findings first. Not chosen: the effort goes into a library
  that is to be removed, and the result would not change the need to
  replace it.
- One blanket exception for the component. Rejected: it would also hide
  findings published after this decision.

## Consequences

- `main` contains a TLS library with known critical vulnerabilities whose
  reachability is not assessed. The restriction to lab networks is a
  procedural control, not a technical one.
- The audit stays meaningful: new findings against 1.1.1w block, and the
  exceptions fail the audit by themselves after 31 January 2027.
- The replacement has open questions: how a Goa-built library is consumed
  by this repository's build, whether the genode-world package works with
  lwIP through the C library, and which 3.5 patch release to pin.
- The inbound console bridge (M5) must not be built on 1.1.1w.

## References

- [CI controls](../ci.md), exception register entry EX-3.
- [Limitations register](../limitations.md), entry 15.
- [Log forwarder](../log-forwarder.md).
- OpenSSL project, end-of-life announcement for the 1.1.1 series, 11
  September 2023.
- genode-world, `crypto/openssl3/import` and `network/gnutls`, at
  <https://codeberg.org/genodelabs/genode-world>.
