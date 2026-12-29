# Contributing

Start with the [tests that run without the game](README.md#build-and-test-without-game-files). For a parser change, add a small synthetic example and a malformed input that should be rejected. Keep platform dependencies inside the HAL.

In a pull request, describe the observed behavior, your interpretation, and the command you used to verify it. For graphics changes, include the OS, compiler and OpenGL version. For a bug report, include the level name and a minimal reproduction.

Keep disc images, extracted assets, proprietary code, binary dumps, SDKs and generated reports out of commits and issue attachments. Use invented test data. Check `git diff --cached --stat` and `git diff --cached --check` before committing.

Contributions are provided under the [MIT license](LICENSE).
