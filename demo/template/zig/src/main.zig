const std = @import("std");
const unisym = @import("unisym");

pub fn main(init: std.process.Init) !void {
	var buffer: [256]u8 = undefined;
	var stdout: std.Io.File.Writer = .init(.stdout(), init.io, &buffer);
	try stdout.interface.print("Hello, unisym! 2 + 3 = {d}\n", .{unisym.Add(2, 3)});
	try stdout.interface.flush();
}
