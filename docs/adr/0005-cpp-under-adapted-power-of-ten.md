# ADR-0005: Write own components in Genode C++ under adapted Power of Ten rules

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The project's stated aim includes memory safety, and the original seL4 plan
foresaw Rust for new code. Genode's base framework and its component API are
C++. Neither Genode Foundations 26.05 nor Genode Applications 26.04
documents a way to write components in Rust; section 7.2 of Foundations
mentions Rust only as the inspiration for Genode's error-handling types. A
community Rust port exists but is not a documented, maintained path.

Genode's C++ dialect is restricted: the base framework has been free of C++
exceptions since release 25.05 and returns errors as values that the caller
must inspect (Foundations, section 7.2).

## Decision

Own components are written in Genode's C++ dialect. Every own component
follows the project's [coding rules](../coding-rules.md), which adapt G. J.
Holzmann's ten rules for safety-critical code to that dialect, and is
compiled with warnings as errors and checked by static analysis on every
change. Third-party code (ported drivers, lwIP, the C library) is exempt
from the rules and is contained by isolation instead.

## Alternatives considered

- Rust through the undocumented community port. Rejected: the project would
  own the language binding to the kernel interface, which is exactly the
  kind of code where a mistake defeats the isolation the binding is meant to
  preserve.
- Rust on top of Genode's POSIX layer. Possible for application logic but
  it pulls the C library into every such component and does not cover
  components that provide Genode sessions.

## Consequences

- Memory safety is not delivered by the language. It is approached through
  small single-purpose components, per-component isolation and quotas, the
  exception-free API, the coding rules and static analysis. That is weaker
  than a memory-safe language and is recorded as such (limitations
  register, entry 3).
- The rules are enforced partly by tools and partly by review. With one
  maintainer, review is self-review
  ([ADR-0013](0013-pull-requests-only-single-maintainer.md)).
- The decision is revisited when Genode documents a supported Rust path.

## References

- G. J. Holzmann, "The Power of Ten: Rules for Developing Safety-Critical
  Code", IEEE Computer, 2006.
- Genode OS Framework Foundations 26.05, sections 5.6 and 7.2.
- [Coding rules](../coding-rules.md).
