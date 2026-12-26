// benchmarks/peer-languages-arena/workloads/go/suite.go
// Peer Languages Arena — Case 5 (Go 1.27.4)
package main

import (
	"fmt"
	"math"
	"os"
	"slices"
	"time"
)

func benchSieve() int64 {
	const limit = 5000000
	var checksum int64
	for r := 0; r < 4; r++ {
		isPrime := make([]byte, limit)
		for i := range isPrime {
			isPrime[i] = 1
		}
		isPrime[0] = 0
		isPrime[1] = 0
		for p := 2; p*p < limit; p++ {
			if isPrime[p] != 0 {
				for m := p * p; m < limit; m += p {
					isPrime[m] = 0
				}
			}
		}
		var count, sum int64
		for i := 0; i < limit; i++ {
			if isPrime[i] != 0 {
				count++
				sum += int64(i)
			}
		}
		checksum += count + sum
	}
	return checksum
}

func benchSort() int64 {
	const n = 2000000
	arr := make([]int64, n)
	var st uint64 = 42
	for i := 0; i < n; i++ {
		st = st*6364136223846793005 + 1442695040888963407
		arr[i] = int64((st >> 17) & 0x7fffffff)
	}
	slices.Sort(arr)
	h := arr[0] + arr[n/2]*3 + arr[n-1]*7
	for i := 0; i < n; i += 1024 {
		h += arr[i]
	}
	return h
}

type treeNode struct {
	left, right *treeNode
}

func buildTree(depth int) *treeNode {
	if depth == 0 {
		return &treeNode{}
	}
	return &treeNode{left: buildTree(depth - 1), right: buildTree(depth - 1)}
}

func checkTree(n *treeNode) int64 {
	if n.left == nil {
		return 1
	}
	return 1 + checkTree(n.left) + checkTree(n.right)
}

func benchBinaryTrees() int64 {
	const minDepth = 4
	const maxDepth = 16
	total := checkTree(buildTree(maxDepth + 1))
	longLived := buildTree(maxDepth)
	for d := minDepth; d <= maxDepth; d += 2 {
		iters := 1 << (maxDepth - d + minDepth)
		for i := 0; i < iters; i++ {
			total += checkTree(buildTree(d))
		}
	}
	total += checkTree(longLived)
	return total
}

type xorshift32 struct{ s uint32 }

func (r *xorshift32) next() uint32 {
	x := r.s
	x ^= x << 13
	x ^= x >> 17
	x ^= x << 5
	r.s = x
	return x
}

func (r *xorshift32) nextKey() int64 {
	hi := uint64(r.next())
	lo := uint64(r.next())
	return int64(((hi << 32) | lo) & 0x7fffffffffffffff)
}

func benchHashmap() int64 {
	const n = 500000
	rng := xorshift32{s: 2463534242}
	keys := make([]int64, n)
	m := make(map[int64]int64, n)
	for i := 0; i < n; i++ {
		k := rng.nextKey()
		keys[i] = k
		m[k] = k >> 40
	}
	var hits, found int64
	for _, k := range keys {
		if v, ok := m[k]; ok {
			hits++
			found += v
		}
		if v, ok := m[rng.nextKey()]; ok {
			hits++
			found += v
		}
	}
	for i := 0; i < n; i += 2 {
		delete(m, keys[i])
	}
	for _, k := range keys {
		if v, ok := m[k]; ok {
			hits++
			found += v
		}
	}
	return hits*1000000 + found
}

func benchNbody() int64 {
	const pi = 3.141592653589793
	const solarMass = 4.0 * pi * pi
	const dpy = 365.24
	x := [5]float64{0.0, 4.84143144246472090e+00, 8.34336671824457987e+00, 1.28943695621391310e+01, 1.53796971148509165e+01}
	y := [5]float64{0.0, -1.16032004402742839e+00, 4.12479856412430479e+00, -1.51111514016986312e+01, -2.59193146099879641e+01}
	z := [5]float64{0.0, -1.03622044471123109e-01, -4.03523417114321381e-01, -2.23307578892655734e-01, 1.79258772950371181e-01}
	vx := [5]float64{0.0, 1.66007664274403694e-03 * dpy, -2.76742510726862411e-03 * dpy, 2.96460137564761618e-03 * dpy, 2.68067772490389322e-03 * dpy}
	vy := [5]float64{0.0, 7.69901118419740425e-03 * dpy, 4.99852801234917238e-03 * dpy, 2.37847173959480950e-03 * dpy, 1.62824170038242295e-03 * dpy}
	vz := [5]float64{0.0, -6.90460016972063023e-05 * dpy, 2.30417297573763929e-05 * dpy, -2.96589568540237556e-05 * dpy, -9.51592254519715870e-05 * dpy}
	mass := [5]float64{solarMass, 9.54791938424326609e-04 * solarMass, 2.85885980666130812e-04 * solarMass, 4.36624404335156298e-05 * solarMass, 5.15138902046611451e-05 * solarMass}
	var px, py, pz float64
	for i := 0; i < 5; i++ {
		px += vx[i] * mass[i]
		py += vy[i] * mass[i]
		pz += vz[i] * mass[i]
	}
	vx[0] = -px / solarMass
	vy[0] = -py / solarMass
	vz[0] = -pz / solarMass
	const dt = 0.01
	for step := 0; step < 2000000; step++ {
		for i := 0; i < 5; i++ {
			for j := i + 1; j < 5; j++ {
				dx, dy, dz := x[i]-x[j], y[i]-y[j], z[i]-z[j]
				dsq := dx*dx + dy*dy + dz*dz
				mag := dt / (dsq * math.Sqrt(dsq))
				vx[i] -= dx * mass[j] * mag
				vy[i] -= dy * mass[j] * mag
				vz[i] -= dz * mass[j] * mag
				vx[j] += dx * mass[i] * mag
				vy[j] += dy * mass[i] * mag
				vz[j] += dz * mass[i] * mag
			}
		}
		for i := 0; i < 5; i++ {
			x[i] += dt * vx[i]
			y[i] += dt * vy[i]
			z[i] += dt * vz[i]
		}
	}
	var e float64
	for i := 0; i < 5; i++ {
		e += 0.5 * mass[i] * (vx[i]*vx[i] + vy[i]*vy[i] + vz[i]*vz[i])
		for j := i + 1; j < 5; j++ {
			dx, dy, dz := x[i]-x[j], y[i]-y[j], z[i]-z[j]
			e -= (mass[i] * mass[j]) / math.Sqrt(dx*dx+dy*dy+dz*dz)
		}
	}
	return int64(math.Round(e * 1e9))
}

func evalA(i, j int) float64 {
	ij := i + j
	return 1.0 / float64(ij*(ij+1)/2+i+1)
}

func benchSpectralnorm() int64 {
	const n = 2000
	u := make([]float64, n)
	v := make([]float64, n)
	t := make([]float64, n)
	for i := range u {
		u[i] = 1.0
	}
	mulAv := func(in, out []float64) {
		for i := 0; i < n; i++ {
			var s float64
			for j := 0; j < n; j++ {
				s += evalA(i, j) * in[j]
			}
			out[i] = s
		}
	}
	mulAtv := func(in, out []float64) {
		for i := 0; i < n; i++ {
			var s float64
			for j := 0; j < n; j++ {
				s += evalA(j, i) * in[j]
			}
			out[i] = s
		}
	}
	for it := 0; it < 10; it++ {
		mulAv(u, t)
		mulAtv(t, v)
		mulAv(v, t)
		mulAtv(t, u)
	}
	var vbv, vv float64
	for i := 0; i < n; i++ {
		vbv += u[i] * v[i]
		vv += v[i] * v[i]
	}
	return int64(math.Round(math.Sqrt(vbv/vv) * 1e9))
}

func mix64(x uint64) uint64 {
	x ^= x >> 30
	x *= 0xbf58476d1ce4e5b9
	x ^= x >> 27
	x *= 0x94d049bb133111eb
	x ^= x >> 31
	return x
}

func benchLedgerVerified() int64 {
	const accounts = 4096
	const maxBal int64 = 1000000000000
	const initBal int64 = 10000000
	const txs = 4000000
	var bal [accounts]int64
	var frozen [accounts]byte
	for i := range bal {
		bal[i] = initBal
	}
	var rng uint64 = 0x9e3779b97f4a7c15
	var chain uint64 = 0x123456789abcdef0
	var accepted int64
	for i := 0; i < txs; i++ {
		rng ^= rng << 13
		rng ^= rng >> 7
		rng ^= rng << 17
		op := rng % 100
		from := int((rng >> 8) & 4095)
		to := int((rng >> 20) & 4095)
		amt := int64(((rng >> 32) % 50000) + 1)
		if op < 92 {
			if from != to && frozen[from] == 0 && frozen[to] == 0 &&
				bal[from] >= amt && bal[to] <= maxBal-amt {
				bal[from] -= amt
				bal[to] += amt
				accepted++
				payload := uint64(i) ^ (uint64(from) << 12) ^ (uint64(to) << 24) ^ uint64(amt)
				chain = mix64(chain ^ payload)
			}
		} else if op < 96 {
			frozen[from] = 1
		} else {
			frozen[from] = 0
		}
	}
	var supply int64
	for _, b := range bal {
		supply += b
	}
	if supply != initBal*accounts {
		return -1
	}
	return int64(chain&0x7fffffff) + accepted*1000 + supply
}

func benchMatmulF32() int64 {
	const n = 512
	a := make([]float32, n*n)
	b := make([]float32, n*n)
	c := make([]float32, n*n)
	for i := 0; i < n; i++ {
		for k := 0; k < n; k++ {
			a[i*n+k] = float32(((i*131+k*17)%251)-125) * 0.004
			b[i*n+k] = float32(((i*73+k*29)%251)-125) * 0.004
		}
	}
	for i := 0; i < n; i++ {
		ci := c[i*n : (i+1)*n]
		ai := a[i*n : (i+1)*n]
		for k := 0; k < n; k++ {
			aik := ai[k]
			bk := b[k*n : (k+1)*n]
			for j := 0; j < n; j++ {
				ci[j] += aik * bk[j]
			}
		}
	}
	var score float64
	for i := 0; i < n; i++ {
		ci := c[i*n : (i+1)*n]
		mx := ci[0]
		for j := 1; j < n; j++ {
			if ci[j] > mx {
				mx = ci[j]
			}
		}
		var denom float64
		for j := 0; j < n; j++ {
			denom += math.Exp(float64(ci[j] - mx))
		}
		score += (float64(ci[i]-mx) + 10.0) / denom
	}
	return int64(math.Round(score * 1000.0))
}

func runOne(name string, fn func() int64) {
	t0 := time.Now()
	chk := fn()
	ms := float64(time.Since(t0).Nanoseconds()) * 1e-6
	fmt.Printf("WORKLOAD %s CHECKSUM=%d MS=%.3f\n", name, chk, ms)
}

func main() {
	w := "all"
	if len(os.Args) > 1 {
		w = os.Args[1]
	}
	if w == "all" || w == "sieve" {
		runOne("sieve", benchSieve)
	}
	if w == "all" || w == "sort" {
		runOne("sort", benchSort)
	}
	if w == "all" || w == "binary_trees" {
		runOne("binary_trees", benchBinaryTrees)
	}
	if w == "all" || w == "hashmap" {
		runOne("hashmap", benchHashmap)
	}
	if w == "all" || w == "nbody" {
		runOne("nbody", benchNbody)
	}
	if w == "all" || w == "spectralnorm" {
		runOne("spectralnorm", benchSpectralnorm)
	}
	if w == "all" || w == "ledger_verified" {
		runOne("ledger_verified", benchLedgerVerified)
	}
	if w == "all" || w == "matmul_f32" {
		runOne("matmul_f32", benchMatmulF32)
	}
}
