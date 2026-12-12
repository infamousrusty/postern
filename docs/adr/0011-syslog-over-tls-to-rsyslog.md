# ADR-0011: Forward logs as RFC 5424 syslog over TLS to rsyslog

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The endpoint keeps no persistent state
([ADR-0007](0007-static-single-purpose-images.md)), so its logs must leave
the device to be of any use. The maintainer's log receiver is rsyslog; a
fuller logging stack is planned, so the output must be easy to repoint.

Genode can already route LOG sessions to `terminal_log` and on to
`tcp_terminal`, but that path is plain TCP with no encryption and no
authentication of either end.

TLS normally depends on trusted time for certificate validity, and the
endpoint's time source is unauthenticated
([ADR-0012](0012-sntp-from-internal-time-server.md)).

## Decision

One own component, the log forwarder, receives the LOG session of every
other component and sends each line to the receiver.

- Format: RFC 5424, with the component's session label as the application
  name, a severity mapped from Genode's log levels and a UTC timestamp.
  Lines sent before the clock is synchronised are marked as such.
- Transport: RFC 5425, TLS 1.3 to TCP port 6514. The receiver's CA
  certificate is pinned in the image and the endpoint presents a client
  certificate, so both ends are authenticated and the trust decision does
  not depend on the endpoint's clock.
- Receiver address, port and pinned CA are configuration of the forwarder.
  Moving to another receiver is a configuration change and a new image.
- Failure behaviour: a fixed-size ring buffer holds recent lines while the
  receiver is unreachable. The oldest lines are dropped and the count of
  dropped lines is sent on reconnect. No component blocks on logging.
- Network policy: the NIC router permits this one flow for the forwarder
  and nothing else.

At the time of writing the forwarder is designed and not yet merged
(milestone M4).

## Alternatives considered

- Genode's existing `terminal_log` and `tcp_terminal` path. Rejected: no
  confidentiality, no integrity, no authentication.
- A receiver-specific protocol. Rejected: syslog is understood by rsyslog
  natively and by whatever replaces it.

## Consequences

- The forwarder sees every component's log and holds a private key. It is
  a high-value own component and must stay small.
- The only TLS library among the ports of the pinned Genode release 26.11
  is OpenSSL 1.1.1w. The 1.1.1 series reached end of life upstream on 11
  September 2023 and receives no public security fixes. Using it is an
  accepted risk for an outbound connection to one pinned receiver behind a
  default-deny router. It is not acceptable without review for an inbound
  service ([ADR-0009](0009-first-product-secure-console-server.md)), and it
  must be entered in the limitations register when the forwarder merges.
- Init prefixes each session label with the component's name, so a
  compromised component cannot log under another's name. It can flood the
  buffer and push out other components' lines; per-source limits are an
  open design item.
- Each endpoint needs a client certificate and key in its image, which
  makes images device-specific and makes the boot medium a secret.
- The receiver must offer a TLS listener and a CA must issue the client
  certificates. Both are the operator's to provide
  ([operations](../operations.md)).

## References

- RFC 5424, "The Syslog Protocol"; RFC 5425, "Transport Layer Security
  (TLS) Transport Mapping for Syslog".
- OpenSSL project, end-of-life announcement for the 1.1.1 series, 11
  September 2023.
- Genode 26.11 source, `repos/libports/ports/openssl-minimal.port`.
