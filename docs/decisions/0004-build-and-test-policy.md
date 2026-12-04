# ADR-0004: Build modes, sanitizers and tests

**Status:** Accepted

## Context
`CMakeLists.txt` enabled `-fsanitize=address,thread` together in Debug builds
by default. GCC refuses this combination, so a plain Debug configure failed.
There were no tests and no CI.

## Decision
- One option, `ACR_SANITIZER`, with values `none | address | thread |
  undefined`. Any other value (including a combination) fails at configure
  time. Use one build directory per mode.
- Tests are part of the build (`ACR_BUILD_TESTS`, default ON) and run through
  CTest. C++ tests use a small in-repo harness; no third-party test dependency.
  Python binding tests use `unittest`.
- The Python module is built by default (`ACR_BUILD_PYTHON`); it is turned off
  for sanitizer builds because the interpreter would need the sanitizer
  runtime preloaded.
- CI (GitHub Actions) builds gcc and clang Release with Python, and gcc with
  each sanitizer, with warnings as errors.
- A test is accepted only if it fails when the bug it covers is reintroduced.

## Consequences
Concurrency claims (thread safety) are backed by TSan runs on concurrent tests,
not by reading the code. A host without the sanitizer runtime (for example
clang's TSan runtime on some distributions) cannot run that mode locally.
