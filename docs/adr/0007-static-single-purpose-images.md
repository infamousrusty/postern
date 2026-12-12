# ADR-0007: Ship static, single-purpose boot images

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The project's aim is a light endpoint with a unique build for each specific
purpose. Genode supports two styles of system. Sculpt OS is a general,
dynamic system: components are installed from a package depot and started
at run time. A static scenario is a single boot image that holds the
kernel, the components and one `init` configuration naming every component,
its resource quota and each session route.

The security argument for the endpoint rests on being able to read that
configuration and know everything the system can do. NIST SP 800-160 Vol. 1
Rev. 1 names the properties sought: least functionality (E.14), least
persistence (E.15), least privilege (E.16), protective defaults (E.22).

## Decision

Each Postern product is one static boot image built for one purpose.

- The image contains only the components that purpose needs.
- The init configuration has no default route. Every service a component
  may use is listed explicitly; anything not listed is denied.
- Nothing is installed, loaded or reconfigured at run time. There is no
  shell, no package manager and no dynamic component start.
- The image runs from memory. The design keeps no writable persistent
  state, so a restart returns the endpoint to the built state.
- A change of function or configuration, including addresses, policy and
  credentials, is a new image built from a reviewed commit.

## Alternatives considered

- Sculpt OS with a locked-down configuration. Carries a far larger set of
  components and a run-time management plane that the endpoint does not
  need and would have to defend.
- A static image with a run-time configuration channel. Convenient, but the
  channel becomes the most valuable target on the device.

## Consequences

- The access-control policy of an image is a reviewable text file, and the
  run scripts under `repos/endpoint/run/` are security-sensitive
  (CODEOWNERS, documentation impact rules).
- Every configuration change costs a build and a deployment. Updating a
  deployed device means replacing the whole image; signed updates with
  rollback protection are planned for a later phase and not built yet.
- Device-specific values (addresses, certificates) make images
  device-specific. How per-device secrets enter a build without entering
  the repository is an open design item (see [operations](../operations.md)).
- No persistence also means no local log history across restarts. Logs
  leave the device over the network
  ([ADR-0011](0011-syslog-over-tls-to-rsyslog.md)).

## References

- Genode OS Framework Foundations 26.05, sections 3.3 and 5.4.
- NIST SP 800-160 Vol. 1 Rev. 1, Appendix E.
- [Architecture overview](../architecture/README.md).
