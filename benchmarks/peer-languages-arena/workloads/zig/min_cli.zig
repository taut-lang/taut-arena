// benchmarks/peer-languages-arena/workloads/zig/min_cli.zig
const std = @import("std");

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    var n: i64 = 1000;
    var it = try init.minimal.args.iterateAllocator(init.gpa);
    defer it.deinit();
    _ = it.next();
    if (it.next()) |arg| {
        n = std.fmt.parseInt(i64, arg, 10) catch 1000;
    }
    var acc: i64 = 0;
    var i: i64 = 1;
    while (i <= n) : (i += 1) acc += i;
    var buf: [64]u8 = undefined;
    const msg = try std.fmt.bufPrint(&buf, "{d}\n", .{acc});
    try std.Io.File.stdout().writeStreamingAll(io, msg);
}
