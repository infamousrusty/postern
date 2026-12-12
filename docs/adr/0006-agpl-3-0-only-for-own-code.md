# ADR-0006: License own code under AGPL-3.0-only

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

Genode is licensed under the GNU Affero General Public License version 3,
with a clause that consents to linking with all commonly established
open-source licences, and is available under commercial terms from Genode
Labs (Genode Foundations 26.05, section 1.2; Genode Platforms 26.05,
section 2.1.1). Own components link against Genode's base libraries. They
may therefore carry any established open-source licence; a proprietary
licence would need a commercial agreement with Genode Labs.

## Decision

All own code in this repository is licensed `AGPL-3.0-only`, matching
Genode. Every source file starts with an SPDX licence identifier, which CI
checks.

## Alternatives considered

- A permissive licence (MIT, BSD, Apache-2.0) for own components. Allowed by
  Genode's linking clause, but the combined boot image is governed by the
  AGPLv3 in any case, so a second licence adds bookkeeping without changing
  what a recipient of an image may do.
- Proprietary licensing. Needs a commercial Genode licence and contradicts
  the aim of a publicly auditable endpoint.

## Consequences

- One licence for the whole image keeps compliance simple.
- Anyone who runs a modified Postern and lets others interact with it over
  a network must offer those users the corresponding source (AGPLv3,
  section 13). The console-server function is such an interaction.
- Third-party code is never copied into the repository
  ([ADR-0008](0008-pin-upstream-by-commit-and-hash.md)), so its licences are
  tracked through the pinned upstream, not here.
- Contributions are accepted under the same licence.

## References

- [LICENSE](../../LICENSE).
- Genode OS Framework Foundations 26.05, section 1.2.
- Genode Platforms 26.05, section 2.1.1.
