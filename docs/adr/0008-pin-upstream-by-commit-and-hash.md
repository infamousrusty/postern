# ADR-0008: Pin upstream by commit and content hash, build from source, vendor nothing

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

A boot image is assembled almost entirely from code this project did not
write: Genode, the NOVA kernel, GRUB, Linux driver sources, lwIP, the C
library, and the Genode toolchain that compiles them. The build must be
repeatable, and a reader must be able to establish exactly which upstream
code is in an image.

## Decision

- Genode is referenced by release tag and full commit hash in `pins.env`.
  The setup script refuses to build if the checkout differs.
- The toolchain archive is verified against a SHA-256 in `pins.env`.
- Third-party ports are downloaded by Genode's port tool, which verifies
  each archive against the hash recorded in the pinned Genode commit. The
  resulting port hashes are recorded in `pins.env` and checked.
- Every component in the image is built from source. Nothing is taken from
  Genode's binary depot.
- Upstream code is never copied into this repository. Own code lives in a
  separate Genode source repository, `repos/endpoint/`.
- The pin moves only by pull request, which states where the new value
  comes from and how it was verified. It is reviewed at each quarterly
  Genode release.

## Alternatives considered

- Vendoring Genode into the repository. Makes local patches easy and
  invisible, and buries own code in several million lines of upstream.
- Following a Genode branch. Not repeatable, and a compromised upstream
  commit would be built without anyone choosing it.
- Using signed depot binaries. Faster builds, but the image would contain
  binaries the project did not build and cannot reproduce.

## Consequences

- Upstream fixes arrive only when the pin moves (limitations register,
  entry 8). No vulnerability feed covers Genode as a package ecosystem, so
  the quarterly review is manual ([CI controls](../ci.md), residual risks R2
  and R3).
- A first build needs network access to the hosts listed in the
  [platform record](../platform-record.md) and takes several minutes.
- Reproducibility is partial: the payload is identical for two clean builds
  at the same path, but paths and ISO timestamps are not yet normalised
  (limitations register, entry 7).
- Trust in the downloaded archives rests on the hashes inside the pinned
  Genode commit, and so on that commit having been chosen deliberately.

## References

- [Platform record](../platform-record.md).
- `pins.env`, `tool/setup.sh`.
- Genode OS Framework Foundations 26.05, sections 2.5.1 and 5.5.
