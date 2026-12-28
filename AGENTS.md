# Instructions for contributors and coding agents

- **The text decides.** A rule changes in `spec/` first. The schema, the examples, `tests/vectors.json` and the
  implementations follow at once, so that all of them fit together.
- **Write from the text.** An implementation isn't a translation of another one, as two readers with the same mistake
  don't show it. Whoever has to look into another implementation to know what a rule means has found a fault of the
  text.
- **A disagreement is a finding.** If two implementations say something else about a stream, find out what the text
  says, add the stream to `examples/`, and only then change code.
- **One maintainer** puts all changes in, on the branch `main`, which only moves forward and always passes
  `tests/run.py`. Everybody else reads here, and hands over whole files, a patch or a finding.
- **Commits** are one per change, with an imperative title and a body that says what was wrong or missing and what is
  the case now.
- **The READMEs of the readers** have the same chapters in the same order, and the same sentences where the same is
  true. Whoever changes one of these sentences changes it in all of them.
- **Samples:** nothing of a real image gets in here, no names of files and no hashes of them. The examples are made up.
- **Lines** have at most 120 characters. Comments say why, and not what.
