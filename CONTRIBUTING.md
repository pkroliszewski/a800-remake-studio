# Contributing to A800 Remake Studio

Read the [development guidelines](AGENTS.md) before changing code. Keep public documentation and comments in English.

## Test a clean installation

On a clean Apple Silicon Mac, follow [Installation](README.md#installation) from a fresh clone without copying an existing build or emulator settings. Run the [built-in demo](README.md#run-the-built-in-demo-without-a-game-rom). Check that one square stays teal while the other alternates between two colors. Run `python3 -B tests/acceptance.py` to repeat the build and automated tests in a temporary directory.

## Report a bug

Check [Troubleshooting](README.md#troubleshooting) and search [Issues](https://github.com/pkroliszewski/a800-remake-studio/issues) before opening a report. Include the following details.

- macOS version (`sw_vers -productVersion`), architecture (`uname -m`) and release or commit (`git rev-parse HEAD`).
- Steps to reproduce, including the exact command, and what you expected and observed.
- The first error message, with usernames and private paths removed.

Provide a minimal synthetic example whenever possible. Start with the [6502 probe](examples/probe/README.md).

## Improve the documentation

Open a focused pull request. Describe what was unclear, run the commands you changed and check links and headings in the Markdown preview. Mention any steps you could not verify.

## Build a graphics package

Follow the [package authoring guide](USER.AGENTS.md) using your own program and artwork. Test locally and describe which scenes and transitions you checked.

Keep ROMs, dumps, memory captures and artwork you lack permission to redistribute out of issues, pull requests and attachments. Share synthetic source code that generates test data locally.
