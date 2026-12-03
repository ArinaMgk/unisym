//! UNISYM primitives for hosted and freestanding Zig programs.

const std = @import("std");

/// Adds two signed machine integers; overflow follows the selected build mode.
pub fn Add(left: isize, right: isize) isize {
	return left + right;
}

test "Add signed integers" {
	try std.testing.expectEqual(@as(isize, 5), Add(2, 3));
	try std.testing.expectEqual(@as(isize, 0), Add(-1, 1));
	try std.testing.expectEqual(@as(isize, -5), Add(-2, -3));
}
