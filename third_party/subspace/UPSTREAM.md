# Subspace

- Upstream: https://github.com/chromium/subspace
- Version: unreleased snapshot (2026-03-09)
- Revision: `101106771df792b5e5cfc2f2f2402c3aee654329`
- Copyright: Google LLC and contributors
- License: Apache-2.0, see [LICENSE](LICENSE)

The C++ library headers and selected runtime sources are copied verbatim. The
Meson target is project-owned. Upstream tests, tools, and documentation are
omitted.

## fmt

- Upstream: https://github.com/fmtlib/fmt
- Version: `11.1.4-53-gc7925241`
- Revision: `c7925241c76576dd610915f8120a055eedbe0ad7`
- Copyright: Victor Zverovich and contributors
- License: MIT with an exception for compiled code, see [fmt/LICENSE](fmt/LICENSE)

These are the core headers and formatting source from the fmt revision pinned
by the upstream Subspace snapshot.

The Meson dependency exports `SUS_CHECK_INTEGER_OVERFLOW=1` to the library
and consumers. Widgetloom uses borrowed slices, options, and iterators.
