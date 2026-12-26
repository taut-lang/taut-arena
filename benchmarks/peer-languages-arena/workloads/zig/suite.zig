// benchmarks/peer-languages-arena/workloads/zig/suite.zig
// Peer Languages Arena — Case 5 (Zig 0.16.0, -OReleaseFast)

const std = @import("std");

fn nowMs(io: std.Io) f64 {
    const ts = std.Io.Clock.awake.now(io);
    return @as(f64, @floatFromInt(ts.nanoseconds)) * 1e-6;
}

fn benchSieve(allocator: std.mem.Allocator) !i64 {
    const limit: usize = 5_000_000;
    var checksum: i64 = 0;
    for (0..4) |_| {
        const is_prime = try allocator.alloc(u8, limit);
        defer allocator.free(is_prime);
        @memset(is_prime, 1);
        is_prime[0] = 0;
        is_prime[1] = 0;
        var p: usize = 2;
        while (p * p < limit) : (p += 1) {
            if (is_prime[p] != 0) {
                var m = p * p;
                while (m < limit) : (m += p) is_prime[m] = 0;
            }
        }
        var count: i64 = 0;
        var sum: i64 = 0;
        for (is_prime, 0..) |v, i| {
            if (v != 0) {
                count += 1;
                sum += @intCast(i);
            }
        }
        checksum += count + sum;
    }
    return checksum;
}

fn benchSort(allocator: std.mem.Allocator) !i64 {
    const n: usize = 2_000_000;
    const arr = try allocator.alloc(i64, n);
    defer allocator.free(arr);
    var st: u64 = 42;
    for (arr) |*slot| {
        st = st *% 6364136223846793005 +% 1442695040888963407;
        slot.* = @intCast((st >> 17) & 0x7fff_ffff);
    }
    std.mem.sortUnstable(i64, arr, {}, comptime std.sort.asc(i64));
    var h: i64 = arr[0] + arr[n / 2] * 3 + arr[n - 1] * 7;
    var i: usize = 0;
    while (i < n) : (i += 1024) h += arr[i];
    return h;
}

const TreeNode = struct {
    left: ?*TreeNode,
    right: ?*TreeNode,
};

fn treeBuild(allocator: std.mem.Allocator, depth: u32) !*TreeNode {
    const node = try allocator.create(TreeNode);
    if (depth == 0) {
        node.* = .{ .left = null, .right = null };
    } else {
        node.* = .{
            .left = try treeBuild(allocator, depth - 1),
            .right = try treeBuild(allocator, depth - 1),
        };
    }
    return node;
}

fn treeCheck(node: *const TreeNode) i64 {
    if (node.left) |l| {
        return 1 + treeCheck(l) + treeCheck(node.right.?);
    }
    return 1;
}

fn treeFree(allocator: std.mem.Allocator, node: ?*TreeNode) void {
    if (node) |n| {
        treeFree(allocator, n.left);
        treeFree(allocator, n.right);
        allocator.destroy(n);
    }
}

fn benchBinaryTrees(allocator: std.mem.Allocator) !i64 {
    const min_depth: u32 = 4;
    const max_depth: u32 = 16;
    const stretch = try treeBuild(allocator, max_depth + 1);
    var total = treeCheck(stretch);
    treeFree(allocator, stretch);
    const long_lived = try treeBuild(allocator, max_depth);
    var d: u32 = min_depth;
    while (d <= max_depth) : (d += 2) {
        const iters: usize = @as(usize, 1) << @intCast(max_depth - d + min_depth);
        for (0..iters) |_| {
            const t = try treeBuild(allocator, d);
            total += treeCheck(t);
            treeFree(allocator, t);
        }
    }
    total += treeCheck(long_lived);
    treeFree(allocator, long_lived);
    return total;
}

const Xorshift32 = struct {
    s: u32 = 2463534242,
    fn next(self: *Xorshift32) u32 {
        var x = self.s;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        self.s = x;
        return x;
    }
    fn nextKey(self: *Xorshift32) i64 {
        const hi: u64 = self.next();
        const lo: u64 = self.next();
        return @intCast(((hi << 32) | lo) & 0x7fff_ffff_ffff_ffff);
    }
};

fn benchHashmap(allocator: std.mem.Allocator) !i64 {
    const n: usize = 500_000;
    var rng = Xorshift32{};
    const keys = try allocator.alloc(i64, n);
    defer allocator.free(keys);
    var m = std.AutoHashMap(i64, i64).init(allocator);
    defer m.deinit();
    try m.ensureTotalCapacity(n);
    for (keys) |*slot| {
        const k = rng.nextKey();
        slot.* = k;
        try m.put(k, k >> 40);
    }
    var hits: i64 = 0;
    var found: i64 = 0;
    for (keys) |k| {
        if (m.get(k)) |v| { hits += 1; found += v; }
        if (m.get(rng.nextKey())) |v| { hits += 1; found += v; }
    }
    var i: usize = 0;
    while (i < n) : (i += 2) _ = m.remove(keys[i]);
    for (keys) |k| {
        if (m.get(k)) |v| { hits += 1; found += v; }
    }
    return hits * 1_000_000 + found;
}

fn benchNbody(_: std.mem.Allocator) !i64 {
    const pi: f64 = 3.141592653589793;
    const solar_mass = 4.0 * pi * pi;
    const dpy = 365.24;
    var x = [5]f64{ 0.0, 4.84143144246472090e+00, 8.34336671824457987e+00, 1.28943695621391310e+01, 1.53796971148509165e+01 };
    var y = [5]f64{ 0.0, -1.16032004402742839e+00, 4.12479856412430479e+00, -1.51111514016986312e+01, -2.59193146099879641e+01 };
    var z = [5]f64{ 0.0, -1.03622044471123109e-01, -4.03523417114321381e-01, -2.23307578892655734e-01, 1.79258772950371181e-01 };
    var vx = [5]f64{ 0.0, 1.66007664274403694e-03 * dpy, -2.76742510726862411e-03 * dpy, 2.96460137564761618e-03 * dpy, 2.68067772490389322e-03 * dpy };
    var vy = [5]f64{ 0.0, 7.69901118419740425e-03 * dpy, 4.99852801234917238e-03 * dpy, 2.37847173959480950e-03 * dpy, 1.62824170038242295e-03 * dpy };
    var vz = [5]f64{ 0.0, -6.90460016972063023e-05 * dpy, 2.30417297573763929e-05 * dpy, -2.96589568540237556e-05 * dpy, -9.51592254519715870e-05 * dpy };
    const mass = [5]f64{ solar_mass, 9.54791938424326609e-04 * solar_mass, 2.85885980666130812e-04 * solar_mass, 4.36624404335156298e-05 * solar_mass, 5.15138902046611451e-05 * solar_mass };
    var px: f64 = 0.0;
    var py: f64 = 0.0;
    var pz: f64 = 0.0;
    for (0..5) |i| { px += vx[i] * mass[i]; py += vy[i] * mass[i]; pz += vz[i] * mass[i]; }
    vx[0] = -px / solar_mass;
    vy[0] = -py / solar_mass;
    vz[0] = -pz / solar_mass;
    const dt: f64 = 0.01;
    for (0..2_000_000) |_| {
        for (0..5) |i| {
            for ((i + 1)..5) |j| {
                const dx = x[i] - x[j];
                const dy = y[i] - y[j];
                const dz = z[i] - z[j];
                const dsq = dx * dx + dy * dy + dz * dz;
                const mag = dt / (dsq * @sqrt(dsq));
                vx[i] -= dx * mass[j] * mag;
                vy[i] -= dy * mass[j] * mag;
                vz[i] -= dz * mass[j] * mag;
                vx[j] += dx * mass[i] * mag;
                vy[j] += dy * mass[i] * mag;
                vz[j] += dz * mass[i] * mag;
            }
        }
        for (0..5) |i| {
            x[i] += dt * vx[i];
            y[i] += dt * vy[i];
            z[i] += dt * vz[i];
        }
    }
    var e: f64 = 0.0;
    for (0..5) |i| {
        e += 0.5 * mass[i] * (vx[i] * vx[i] + vy[i] * vy[i] + vz[i] * vz[i]);
        for ((i + 1)..5) |j| {
            const dx = x[i] - x[j];
            const dy = y[i] - y[j];
            const dz = z[i] - z[j];
            e -= (mass[i] * mass[j]) / @sqrt(dx * dx + dy * dy + dz * dz);
        }
    }
    return @intFromFloat(@round(e * 1e9));
}

inline fn evalA(i: usize, j: usize) f64 {
    const ij = i + j;
    return 1.0 / @as(f64, @floatFromInt(ij * (ij + 1) / 2 + i + 1));
}

fn mulAv(inp: []const f64, out: []f64) void {
    for (0..out.len) |i| {
        var s: f64 = 0.0;
        for (0..inp.len) |j| s += evalA(i, j) * inp[j];
        out[i] = s;
    }
}

fn mulAtv(inp: []const f64, out: []f64) void {
    for (0..out.len) |i| {
        var s: f64 = 0.0;
        for (0..inp.len) |j| s += evalA(j, i) * inp[j];
        out[i] = s;
    }
}

fn benchSpectralnorm(allocator: std.mem.Allocator) !i64 {
    const n: usize = 2000;
    const u = try allocator.alloc(f64, n);
    defer allocator.free(u);
    const v = try allocator.alloc(f64, n);
    defer allocator.free(v);
    const t = try allocator.alloc(f64, n);
    defer allocator.free(t);
    @memset(u, 1.0);
    @memset(v, 0.0);
    @memset(t, 0.0);
    for (0..10) |_| {
        mulAv(u, t);
        mulAtv(t, v);
        mulAv(v, t);
        mulAtv(t, u);
    }
    var vbv: f64 = 0.0;
    var vv: f64 = 0.0;
    for (0..n) |i| {
        vbv += u[i] * v[i];
        vv += v[i] * v[i];
    }
    return @intFromFloat(@round(@sqrt(vbv / vv) * 1e9));
}

inline fn mix64(x0: u64) u64 {
    var x = x0;
    x ^= x >> 30;
    x *%= 0xbf58476d1ce4e5b9;
    x ^= x >> 27;
    x *%= 0x94d049bb133111eb;
    x ^= x >> 31;
    return x;
}

fn benchLedgerVerified(_: std.mem.Allocator) !i64 {
    const accounts: usize = 4096;
    const max_bal: i64 = 1_000_000_000_000;
    const init_bal: i64 = 10_000_000;
    const txs: usize = 4_000_000;
    var bal = [_]i64{init_bal} ** accounts;
    var frozen = [_]u8{0} ** accounts;
    var rng: u64 = 0x9e3779b97f4a7c15;
    var chain: u64 = 0x123456789abcdef0;
    var accepted: i64 = 0;
    for (0..txs) |i| {
        rng ^= rng << 13;
        rng ^= rng >> 7;
        rng ^= rng << 17;
        const op = rng % 100;
        const from: usize = @intCast((rng >> 8) & 4095);
        const to: usize = @intCast((rng >> 20) & 4095);
        const amt: i64 = @intCast(((rng >> 32) % 50000) + 1);
        if (op < 92) {
            if (from != to and frozen[from] == 0 and frozen[to] == 0 and
                bal[from] >= amt and bal[to] <= max_bal - amt)
            {
                bal[from] -= amt;
                bal[to] += amt;
                accepted += 1;
                const payload = @as(u64, @intCast(i)) ^ (@as(u64, @intCast(from)) << 12) ^ (@as(u64, @intCast(to)) << 24) ^ @as(u64, @intCast(amt));
                chain = mix64(chain ^ payload);
            }
        } else if (op < 96) {
            frozen[from] = 1;
        } else {
            frozen[from] = 0;
        }
    }
    var supply: i64 = 0;
    for (bal) |b| supply += b;
    if (supply != init_bal * @as(i64, accounts)) return -1;
    return @as(i64, @intCast(chain & 0x7fff_ffff)) + accepted * 1000 + supply;
}

fn benchMatmulF32(allocator: std.mem.Allocator) !i64 {
    const n: usize = 512;
    const a = try allocator.alloc(f32, n * n);
    defer allocator.free(a);
    const b = try allocator.alloc(f32, n * n);
    defer allocator.free(b);
    const c = try allocator.alloc(f32, n * n);
    defer allocator.free(c);
    @memset(c, 0.0);
    for (0..n) |i| {
        for (0..n) |k| {
            const av: i32 = @as(i32, @intCast((i * 131 + k * 17) % 251)) - 125;
            const bv: i32 = @as(i32, @intCast((i * 73 + k * 29) % 251)) - 125;
            a[i * n + k] = @as(f32, @floatFromInt(av)) * 0.004;
            b[i * n + k] = @as(f32, @floatFromInt(bv)) * 0.004;
        }
    }
    for (0..n) |i| {
        const ci = c[i * n .. (i + 1) * n];
        const ai = a[i * n .. (i + 1) * n];
        for (0..n) |k| {
            const aik = ai[k];
            const bk = b[k * n .. (k + 1) * n];
            for (0..n) |j| ci[j] += aik * bk[j];
        }
    }
    var score: f64 = 0.0;
    for (0..n) |i| {
        const ci = c[i * n .. (i + 1) * n];
        var mx = ci[0];
        for (ci[1..]) |val| {
            if (val > mx) mx = val;
        }
        var denom: f64 = 0.0;
        for (ci) |val| denom += @exp(@as(f64, val - mx));
        score += (@as(f64, ci[i] - mx) + 10.0) / denom;
    }
    return @intFromFloat(@round(score * 1_000.0));
}

fn runOne(io: std.Io, allocator: std.mem.Allocator, name: []const u8, comptime f: fn (std.mem.Allocator) anyerror!i64) !void {
    const t0 = nowMs(io);
    const chk = try f(allocator);
    const t1 = nowMs(io);
    var buf: [256]u8 = undefined;
    const msg = try std.fmt.bufPrint(&buf, "WORKLOAD {s} CHECKSUM={d} MS={d:.3}\n", .{ name, chk, t1 - t0 });
    try std.Io.File.stdout().writeStreamingAll(io, msg);
}

pub fn main(init: std.process.Init) !void {
    const io = init.io;
    const allocator = std.heap.c_allocator;
    var w: []const u8 = "all";
    var it = try init.minimal.args.iterateAllocator(allocator);
    defer it.deinit();
    _ = it.next();
    if (it.next()) |arg| w = arg;
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "sieve")) try runOne(io, allocator, "sieve", benchSieve);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "sort")) try runOne(io, allocator, "sort", benchSort);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "binary_trees")) try runOne(io, allocator, "binary_trees", benchBinaryTrees);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "hashmap")) try runOne(io, allocator, "hashmap", benchHashmap);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "nbody")) try runOne(io, allocator, "nbody", benchNbody);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "spectralnorm")) try runOne(io, allocator, "spectralnorm", benchSpectralnorm);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "ledger_verified")) try runOne(io, allocator, "ledger_verified", benchLedgerVerified);
    if (std.mem.eql(u8, w, "all") or std.mem.eql(u8, w, "matmul_f32")) try runOne(io, allocator, "matmul_f32", benchMatmulF32);
}
