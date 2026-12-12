# ADR-0014: Run CI with GitHub-authored actions only and tools verified by checksum

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

A third-party action is code that runs inside the CI environment with
whatever token the job holds. The project's CI standard requires such
actions to be audited, pinned to a full commit hash and monitored. For a
single maintainer, auditing a dozen actions and each of their updates is
not realistic, and most of them only wrap a command-line tool.

## Decision

- Workflows use only actions authored by GitHub, pinned to a full commit
  hash with the version in a trailing comment. Any exception is named in
  the repository's allowed-actions setting.
- Lint and scan tools are not consumed as actions. They are fetched as
  upstream release binaries verified against SHA-256 values in
  `tool/ci/tools.env`, or installed from hash-locked lock files under
  `tool/ci/`.
- CI calls the same scripts a developer runs locally (`make lint` and the
  other targets), so the workflow files stay thin.
- Workflows default to `contents: read`, use `pull_request` and never
  `pull_request_target` or `workflow_run`, set a timeout and a concurrency
  group, and do not persist checkout credentials. A job gets a write
  permission only if it needs one, and then only that one.

## Alternatives considered

- Marketplace actions pinned by hash. Pinning fixes what runs but does not
  review it, and every Dependabot update would need a fresh audit.
- Unpinned tools from the runner image or the distribution. Not repeatable,
  and the version in use would change without a pull request.

## Consequences

- The release binaries in `tool/ci/tools.env` are outside Dependabot's
  reach and are updated by hand ([CI controls](../ci.md), residual risk R2).
- Adding a tool means adding a checksum or a lock-file entry, in a reviewed
  pull request.
- Local and CI results agree, which is what makes self-review workable
  ([ADR-0013](0013-pull-requests-only-single-maintainer.md)).

## References

- [CI controls](../ci.md), "Workflow hardening".
- [Repository settings](../repo-settings.md), section 3.
