# ADR-0001: Record architecture decisions

- Status: Accepted
- Date: 2026-12-12
- Deciders: maintainer

## Context

Postern is a public, security-focused project with one maintainer. Its
foundational choices (platform, kernel, hardware, language, licence) were
made in planning discussions outside this repository. A reader of the code
cannot tell a deliberate trade-off from an accident, and a later maintainer
cannot tell which constraints still hold. An assurance argument in the
sense of NIST SP 800-160 Vol. 1 Rev. 1 (Appendix F) also needs the reasoning
behind a design, not only the design.

## Decision

Decisions that shape the architecture, the trust model, the supply chain or
the way the project is run are recorded as architecture decision records
(ADRs) in `docs/adr/`, one file per decision.

- Format: Michael Nygard's record (context, decision, consequences) with two
  additions, "Alternatives considered" and "References". The template is
  [template.md](template.md).
- Files are named `NNNN-short-title.md` and numbered without gaps.
- Status is one of Proposed, Accepted, Rejected, Deprecated or "Superseded
  by" with a link to the replacing record.
- An accepted record is not rewritten. A changed decision gets a new record
  that supersedes the old one; only the status line of the old one changes.
  Corrections of fact and broken links may be fixed in place.
- A record is required when a change does any of the following: replaces or
  adds a platform element (kernel, framework release line, hardware, boot
  chain); adds a component with network, device or key access; changes a
  trust boundary or a default-deny policy; adds a cryptographic mechanism or
  a key; changes the licence, the build inputs policy or the merge workflow;
  accepts a security risk permanently.
- The index in [README.md](README.md) is generated, and CI rejects a pull
  request whose records are malformed or whose index is stale
  ([ADR-0015](0015-documentation-kept-current-by-deterministic-checks.md)).

Records 0002 to 0014 back-fill decisions taken before this one. They carry
the date on which the decision was taken, not the date of writing.

## Alternatives considered

- The full MADR template. It has more fields (decision drivers, pros and
  cons per option, confirmation) than a one-person project will keep filled
  in honestly. The two added sections cover what matters from it.
- The GitHub wiki. It is switched off because its content bypasses pull
  requests ([repository settings](../repo-settings.md)).
- Pull-request descriptions and issues only. They are not versioned with
  the code and are hard to find later.

## Consequences

- Every architectural pull request carries a small documentation cost.
- Superseded decisions stay visible, which is the point: the history of why
  the project moved from seL4 to Genode is part of its assurance story.
- The records state what was known at the time. They are not kept current;
  the living documents are the [architecture overview](../architecture/README.md),
  the [threat model](../security/threat-model.md) and the
  [limitations register](../limitations.md).

## References

- M. Nygard, "Documenting Architecture Decisions", 2011.
- MADR, Markdown Architectural Decision Records, <https://adr.github.io/madr/>.
- NIST SP 800-160 Vol. 1 Rev. 1, Appendix F.
