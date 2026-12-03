# UNISYM for Zig

Requires Zig 0.17.0 or later within the compatible 0.17 toolchain. The build files follow the local 0.17.1 templates and standard library; later versions require verification.

This package exposes the `unisym` source module. Its initial API is `Add(left: isize, right: isize) isize`. The primitive requires neither an allocator nor an operating system. Signed overflow follows Zig's selected build mode.

From this directory:

```sh
zig build
zig build check
zig build test
zig build check -Dtarget=x86_64-linux-gnu -Doptimize=ReleaseSafe
```

`zig build` and `zig build check` compile unit and public API tests without running them. `zig build test` runs both test executables and requires a runnable target. These checks do not establish support for every freestanding target; use a suitable target-specific check when adding embedded functionality.

A consumer declares a path or URL dependency in `build.zig.zon`, obtains it with `b.dependency("unisym", .{ .target = target, .optimize = optimize })`, and adds its `module("unisym")` to the consumer module's imports. Source files then use `@import("unisym")`.

See `../../../demo/template/zig` for a complete consumer, including hello output and C/C++ archive linking notes. This package does not emit a precompiled static or dynamic library.
