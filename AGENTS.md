# Agent Rules Index

## Documentation Map

- **README.md** - General project description.
- **docs/ARCHITECTURE.md** - Scope, route contract, UI shell and host tests.
- **docs/DESIGN.md** - Design direction of the web UI.

## Core Rules

- **Hobby-grade project** - Be gentle with advice. Be honest if the code smells.
- **Update docs on code change** - Check any `.md` file when the code changes. README.md and the docs/ rule files must stay in sync with the code.

## Quick Reference

All detailed coding rules are in the rule files under [docs/](docs/). Key reminders:

- Detect and match existing file coding style
- Run `/usr/bin/clang-format` (project `.clang-format`) on new/modified `.cpp` and `.h` files when done editing
- No changelogs, phase markers, or technical decisions in source comments: changelogs belong in git commit messages, "Fase X" markers belong nowhere, and technical decisions belong in the rule files under docs/
- Every `.cpp` and `.h` file must contain the copyright header with SPDX license identifier
- Every function must have a (possibly 1-line) description of what it does
- Before writing new code, search for existing functionality to prevent code duplication
- Run [`tools/bump-version.sh`](tools/bump-version.sh) on a code change commit.
