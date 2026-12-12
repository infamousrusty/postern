# ADR-0012: Take time by SNTP from an internal time server

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

Log lines need timestamps that can be correlated with other systems. The
maintainer operates an internal NTP server at stratum 2. Genode ships
`sntp_client`, which periodically asks one server for the time and reports
it in the form the real-time-clock driver accepts. Genode has no client for
authenticated time (NTS, RFC 8915).

## Decision

The endpoint runs Genode's `sntp_client` against the internal NTP server.

- The server address is static configuration in the image.
- The NIC router permits UDP port 123 to that one address for this
  component and nothing else.
- Time is used for log timestamps. No trust decision depends on it: TLS
  peers are authenticated against a pinned CA
  ([ADR-0011](0011-syslog-over-tls-to-rsyslog.md)).
- Until the first answer arrives, log lines are marked as carrying
  unsynchronised time.

At the time of writing this is designed and not yet merged (milestone M4).

## Alternatives considered

- Public NTP servers. Rejected: the endpoint would need a route out of the
  development network, and an internal server exists.
- Authenticated time (NTS). No Genode client exists; writing one is out of
  proportion to what time is used for here. Kept as a later item.
- No time synchronisation, timestamps added by the receiver only. Loses the
  order and timing of events while the receiver is unreachable.

## Consequences

- SNTP is unauthenticated. An attacker on the path between the endpoint and
  the time server can set the endpoint's clock. The effect is limited to
  wrong timestamps in forwarded logs; the receiver's own arrival time
  remains as a cross-check.
- Any later feature that makes a decision based on time (certificate
  expiry, replay windows, scheduled actions) reopens this decision.
- `sntp_client` brings its own small IP stack and is one more network-facing
  component, confined by its router domain.

## References

- Genode 26.11 source, `repos/libports/src/app/sntp_client/README`.
- RFC 4330, "Simple Network Time Protocol (SNTP) Version 4"; RFC 8915,
  "Network Time Security for the Network Time Protocol".
