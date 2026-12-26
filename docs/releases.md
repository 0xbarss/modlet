# Releases

Release tags use `vMAJOR.MINOR.PATCH` and must match the CMake project version in
`CMakeLists.txt`. Update the version and [changelog](../CHANGELOG.md) before tagging. The
`release.yml` workflow rejects tags that do not match the configured version. See the
[compatibility policy](reference/compatibility.md) for source/API and wire-compatibility guarantees,
versioning, and deprecation rules.

Push an annotated tag to build and publish a release:

```sh
git tag -a vX.Y.Z -m "modlet vX.Y.Z"
git push origin vX.Y.Z
```

The workflow builds the default Release configuration with `BUILD_TESTING=OFF`, installs the
libraries, public headers, CMake package, license, and user documentation, then attaches a
Linux x86_64 `tar.gz` package and its SHA-256 checksum to the GitHub release. GitHub also
provides source archives for the tag. The binary package records its commit, tag, OS, compiler,
CMake, and build command in `share/doc/modlet/release-info.txt`.

The installed package exports `modlet::modlet` and, when available, `modlet::modlet_posix`.
Consumers can use `find_package(modlet CONFIG REQUIRED)` with the package prefix; the public API
and ownership rules are documented in [api.md](reference/api.md).

The Linux binary is built on the `ubuntu-24.04` GitHub-hosted runner image using its installed
toolchain; it is not a cross-platform binary and does not imply a stable binary ABI. For other
platforms or toolchains, build from the tagged source archive. Verify downloads with the
published `.sha256` file.
