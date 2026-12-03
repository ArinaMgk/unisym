# Zig hello using UNISYM

Requires Zig 0.17.0 or a compatible later 0.17 version. Syntax was checked with the local Zig 0.17.1 toolchain; builds and execution remain to be verified. Keep this example inside the repository: its path dependency points to `../../../lib/zig/unisym`. If copying it elsewhere, update that dependency.

From Windows:

```powershell
cd D:\her\unisym\demo\template\zig
zig build check
zig build run
zig build -Doptimize=ReleaseSafe
```

From another host, enter `demo/template/zig` and use the same Zig commands. The default build installs the executable under `zig-out/bin`. Expected output:

```text
Hello, unisym! 2 + 3 = 5
```

## Linking libl64d.a

Yes. The repository's `lib/make/cgl64.make` produces `libl64d.a` using GCC/G++ with `-m64` and `_Linux64`. Link it only into a matching x86_64 Linux program; a Windows-native executable needs a Windows build of UNISYM instead. Cross-compiling on Windows does not make the resulting Linux executable runnable there.

The hello example uses only the Zig module. To extend it with an existing archive, add the following after creating `exe` in `build.zig`, using the actual archive path on your machine:

```zig
exe.root_module.addObjectFile(.{ .cwd_relative = "D:/her/_bin/libl64d.a" });
exe.root_module.link_libc = true;
```

Then build for the matching target:

```powershell
zig build -Dtarget=x86_64-linux-gnu
```

Declare the C ABI functions you actually call with matching Zig `extern` declarations, or translate the appropriate C header with `@cImport` and configure include paths and platform macros. Macros and inline functions in headers are not necessarily exported archive symbols. Check the declarations and archive symbols before choosing an entry point.

For C++ classes, templates, or overloaded functions, provide a C++ wrapper exposing `extern "C"` functions, then call those functions from Zig. Objects built with G++ may also require the matching GNU `libstdc++`, its ABI support, and other system libraries. Zig's bundled C++ runtime must not be assumed to replace the GNU runtime. Supply the matching target libraries/sysroot or perform the final link with the matching G++ toolchain. Additional runtime requirements depend on the archive objects pulled in by the functions used.

The archive path is intentionally explicit: it depends on the existing UNISYM build output location, not on the Zig package dependency.
