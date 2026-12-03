const std = @import("std");
const unisym = @import("unisym");

test "consumer can import the public API" {
	try std.testing.expectEqual(@as(isize, 42), unisym.Add(19, 23));
}
