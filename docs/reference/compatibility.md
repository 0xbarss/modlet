# Compatibility and Deprecation Policy

This policy describes the compatibility guarantees for modlet's documented public API and
supported Modbus behavior. The public header and the protocol guide remain authoritative for
current declarations and behavior.

## Source and API compatibility

The supported source interface consists of the declarations in `include/modlet/modlet.h`,
the documented public types and constants, the CMake targets `modlet::modlet` and
`modlet::modlet_posix` when available, and the documented `MODLET_ENABLE_*` build options.
Internal headers, implementation details, and undocumented symbols are not compatibility
commitments.

After 1.0, backward-incompatible changes to the public API or documented wire behavior require
a major version. Additive functions, types, options, or targets may be introduced in a minor
release; compatible fixes and documentation updates may be released as patches. The public API
uses C99, but modlet does not promise a stable binary ABI: consumers should rebuild against
the release and toolchain they use.

Before 1.0, patches remain compatible fixes and documentation updates; minor releases may add
capabilities or, under Semantic Versioning, include breaking changes. The project will
nevertheless preserve existing public signatures and documented behavior by default. Any
breaking change before 1.0 requires explicit approval and must be called out in the changelog
and release notes.

## Wire compatibility

Existing supported function codes, RTU and TCP framing, and their documented validation and
response behavior are part of the compatibility surface. Adding support for another function
code is additive. Changing the encoding, interpretation, or response behavior of an existing
supported request is a wire-breaking change and follows the versioning rules above.

The policy covers modlet's documented behavior; it does not guarantee interoperability with
every device or implementation, nor does it extend support to undocumented function codes or
non-standard protocol extensions.

## Deprecation and removal

When a public API, build option, target, or documented wire behavior is scheduled for removal,
the deprecation notice will identify the affected item, its replacement or migration path, and
the earliest planned removal release. The notice will appear in the public documentation and
changelog, and API deprecations will also be marked at the declaration where practical.

Removal will occur no sooner than both 90 days after the deprecation is published and one
subsequent minor release. Starting with 1.0, removal of a public API or documented wire
behavior is reserved for a major release. Before 1.0, removals require explicit approval and
must meet the same notice period; the release notes will identify the breaking change.

## Release records

Every release updates the [changelog](../../CHANGELOG.md). Release tags use the
`vMAJOR.MINOR.PATCH` format described in the [release guide](../releases.md).
