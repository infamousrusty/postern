# ADR-0015: Keep documentation current with deterministic checks, not automated writes

- Status: Proposed
- Date: 2026-12-12
- Deciders: maintainer

## Context

Documentation in a security project is evidence. A threat model or a
platform record that has drifted from the code is worse than none, because
readers rely on it. With one maintainer there is no second reader to notice
drift, so the repository has to notice it.

There are two ways to automate this. A workflow can write: regenerate files
and push them or open a pull request. Or a workflow can check: fail a pull
request until its author has brought the documentation up to date.

Writing needs a token with write access to the repository. The repository's
settings deliberately give no workflow that: the default token is
read-only, GitHub Actions may not create pull requests, and no secrets are
defined. A pull request opened with the workflow token would also not
trigger the required checks, so it could not be merged without manual
intervention.

## Decision

Documentation is kept current by checks that are deterministic, run
offline, and hold no write permission to repository contents.

- Generated content (the ADR index and the document index) is produced by
  `make docs` on the author's machine and committed with the change. CI
  regenerates it and fails if the committed copy differs.
- CI validates every decision record (name, numbering, status, date,
  required sections) and every local link and anchor in every Markdown
  file.
- A pull request that changes a path defining architecture, policy or
  pinned inputs must also change documentation or add a decision record.
  The paths and the documents that satisfy each are listed in
  `tool/docs-impact.rules`. A maintainer can waive the check for one pull
  request with the label `docs-not-needed`, which leaves a visible record.
- External links are requested once a week. A failure opens or updates one
  issue. That job is the only one with a write permission (`issues: write`);
  it checks out nothing and runs no code from the repository.
- No workflow drafts or rewrites prose, and none calls a language model.

## Alternatives considered

- A scheduled workflow that regenerates indexes and opens a pull request.
  Rejected for the token and trigger reasons above; and because the check
  already keeps `main` from ever holding a stale index, there would be
  nothing for it to do.
- A language model in CI that drafts documentation updates. Rejected: it
  needs a secret and a write token, its output is not reproducible, and
  unreviewed generated text in a threat model undermines the reason for
  having one. Drafting with such a tool outside CI, reviewed through a
  normal pull request, remains possible and needs nothing from this
  repository.
- A third-party link checker. A small script covers local links and
  anchors without adding a binary to the supply chain
  ([ADR-0014](0014-ci-tools-by-checksum-github-actions-only.md)).

## Consequences

- The checks prove that documentation was touched and is well formed. They
  cannot prove that it is right. Accuracy still rests on the author.
- A contributor's pull request can change the checking script itself, as
  with every other check here. The checks guard against honest omission;
  review of `tool/` guards against a hostile change.
- Authors must run `make docs` after adding a document or a decision
  record. The failure message says so.
- The waiver label can be applied only by someone with triage rights, so an
  outside contributor cannot waive the check for their own pull request.

## References

- [Documentation guide](../documentation.md).
- `tool/docs.sh`, `tool/docs-impact.rules`, `.github/workflows/docs.yml`.
- [Repository settings](../repo-settings.md), section 3.
