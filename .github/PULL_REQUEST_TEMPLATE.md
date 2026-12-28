## Summary

<!-- Describe what this PR changes and why. -->

## Related Issues

<!-- Link related issues (e.g., Fixes #123). -->

## Target `sonarlib` Version

<!-- By default CI pairs automatically with the PR's base branch (staging -> sonarlib/staging, master -> sonarlib/master).
     To build this PR against a different sonarlib branch, commit, tag, or unmerged PR, uncomment ONE line below:
sonarlib: staging
sonarlib: master
sonarlib: v0.4.1
sonarlib: <40-char-commit-sha>
sonarlib: owner/sonarlib@branch-name
Depends-on: team-osp/sonarlib#123
-->

## Target Branch

- [ ] This PR targets `staging` (not `master`; `master` is updated via `staging` promotion PRs).

## Testing

<!-- Describe the platform/compiler and tests you ran locally (e.g., `./preburst test`, Windows CLANG64, in-game check). -->

## Checklist

- [ ] `decomp/` is untouched; all game changes are overrides (`override/` + `port.lock`), shadows (`include/`), or seams (`seam/`).
- [ ] Shared engine/UI/input/rendering fixes belong in `team-osp/sonarlib`, not workarounds here.
- [ ] Every edit in `port.lock` uses the proper `kind` (`seam`, `portability`, `interpolation`, `enhancement`, or `change`).
- [ ] Files use LF line endings, start with `SPDX-License-Identifier: GPL-3.0-or-later`, and contain no game data or local paths.
