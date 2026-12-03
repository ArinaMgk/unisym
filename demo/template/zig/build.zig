const std = @import("std");

pub fn build(b: *std.Build) void {
	const target = b.standardTargetOptions(.{});
	const optimize = b.standardOptimizeOption(.{});
	const unisym = b.dependency("unisym", .{
		.target = target,
		.optimize = optimize,
	});
	const exe = b.addExecutable(.{
		.name = "unisym-hello",
		.root_module = b.createModule(.{
			.root_source_file = b.path("src/main.zig"),
			.target = target,
			.optimize = optimize,
			.imports = &.{.{ .name = "unisym", .module = unisym.module("unisym") }},
		}),
	});
	b.installArtifact(exe);

	const check = b.step("check", "Compile the hello example without running it");
	check.dependOn(&exe.step);

	const run = b.addRunArtifact(exe);
	run.addPassthruArgs();
	const run_step = b.step("run", "Run the hello example");
	run_step.dependOn(&run.step);
}
