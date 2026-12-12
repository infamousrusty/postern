# ADR-0013: Change main only through pull requests and accept the single-maintainer risk

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

The project has one maintainer. The project's CI standard asks for pull
requests, required status checks and independent review on protected
branches, and says that where there is a single maintainer the absence of
independent review is to be documented as a residual risk. GitHub does not
let an author approve their own pull request, so requiring one approval
would block every merge.

## Decision

- Every change reaches `main` through a pull request. Direct pushes, force
  pushes and branch deletion are blocked by a ruleset with an empty bypass
  list, administrators included.
- A pull request merges only when every required status check passes and
  every review conversation is resolved.
- Required approvals are set to zero until a second maintainer exists.
  `CODEOWNERS` already marks the security-sensitive paths, so independent
  review takes effect the day there is someone to give it.
- The lack of independent human review is accepted and recorded as residual
  risk R1 in the [CI controls](../ci.md).

## Alternatives considered

- Direct pushes to `main` by the maintainer. Faster, and it leaves no
  record of which checks a change passed.
- Requiring one approval and using a second account to give it. Review
  theatre: it would make the audit trail claim something untrue.

## Consequences

- Every change has an auditable record: the diff, the checks and the merge.
- A mistake by the maintainer, or an attacker in control of the
  maintainer's account, can merge anything that passes the automated
  checks. The compensating controls are the checks themselves, two-factor
  authentication with a hardware-backed second factor, and commit signing
  ([repository settings](../repo-settings.md)).
- Automated checks therefore carry more weight here than in a team, which
  is why they run from one script locally and in CI and why exceptions need
  an owner and an expiry date.

## References

- [CI controls](../ci.md), residual risk R1.
- [Repository settings](../repo-settings.md), section 2.
- [CONTRIBUTING](../../CONTRIBUTING.md).
