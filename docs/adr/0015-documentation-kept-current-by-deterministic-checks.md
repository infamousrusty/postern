# ADR-0015: Keep documentation current with deterministic checks, not automated writes

- Status: Accepted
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

Checks have a limit. They can show that documentation was touched and is
well formed, not that it is still true. Finding prose that has quietly
gone stale takes a reader.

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

In addition, a weekly review runs outside CI. An AI assistant operated by
the maintainer reads the changes merged since the previous review against
the documentation. Where it finds drift it opens an ordinary pull request
that names, for each edit, the commit that made it necessary and marks
anything it could not verify. It has no credential stored in this
repository, its pull request passes the same checks as any other, and
nothing it writes reaches `main` without the maintainer's review. It does
not rewrite accepted decision records and does not touch code, workflows
or pinned inputs.

## Alternatives considered

- A scheduled workflow that regenerates indexes and opens a pull request.
  Rejected for the token and trigger reasons above; and because the check
  already keeps `main` from ever holding a stale index, there would be
  nothing for it to do.
- A language model inside CI that drafts documentation updates. Rejected:
  it needs a secret and a write token in the pipeline, and its output is
  not reproducible. The weekly review above keeps the drafting outside CI
  and behind a normal pull request instead.
- Deterministic checks alone. Considered, and extended with the weekly
  review because checks cannot tell whether prose is still true.
- A third-party link checker. A small script covers local links and
  anchors without adding a binary to the supply chain
  ([ADR-0014](0014-ci-tools-by-checksum-github-actions-only.md)).

## Consequences

- The checks prove that documentation was touched and is well formed. They
  cannot prove that it is right. Accuracy still rests on the author.
- Text drafted by the weekly review can be fluent and wrong. The control is
  the maintainer's review of its pull request, which is self-review of a
  second kind and does not remove residual risk R1
  ([ADR-0013](0013-pull-requests-only-single-maintainer.md)). Its pull
  requests say that they were machine-drafted.
- The weekly review depends on a service outside the repository. If it
  stops, the checks still hold and nothing in CI breaks.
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
