# ADR-0010: Mediate all network traffic through a default-deny NIC router

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The Ethernet driver is Linux code, the TCP/IP stack is lwIP, and both parse
data from the network. Neither is trusted to be correct. The design
principles adopted from NIST SP 800-160 Vol. 1 Rev. 1 ask for mediated
access (E.19), domain separation (E.12) and minimal trusted elements (E.20).

## Decision

The network path has three separate parts.

- The network driver (`pc_nic`) runs in its own component. It is given the
  Ethernet device and nothing else, has no IP address, and can only pass
  frames to the NIC router.
- Genode's NIC router is the single point where network policy is held and
  enforced. Each network-facing component is placed in a domain of its own.
  A domain has no access except the rules written for it: protocol,
  destination address and port. Nothing can be initiated towards a
  component unless a rule forwards it.
- Each component that speaks IP links its own lwIP instance. There is no
  shared IP stack component.

## Alternatives considered

- One shared TCP/IP stack component serving all clients. Fewer copies of
  lwIP, but a flaw in the stack would then compromise every network user at
  once and the stack would see every component's traffic.
- Filtering in the driver component. Puts policy inside the least trusted
  code on the path.
- Genode's Linux-based stack (lxip) instead of lwIP. More complete, and far
  more code inside each component.

## Consequences

- The NIC router and its configuration join the trusted computing base for
  network policy. The policy lives in the image's init configuration.
- A flaw in lwIP compromises the component that links it, bounded by that
  component's router domain and session routes (limitations register,
  entry 4).
- The policy is tested: milestone M3 probes one permitted and three
  forbidden destinations, with a live peer behind the forbidden TCP ones
  (limitations register, entry 12, lists what is not probed).
- Addresses are static and part of the image. There is no DHCP and no DNS
  (limitations register, entry 14).

## References

- `repos/endpoint/run/m3.run`.
- Genode Applications 26.04, section 3.4.
- NIST SP 800-160 Vol. 1 Rev. 1, Appendix E.
