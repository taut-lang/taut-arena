// benchmarks/peer-languages-arena/workloads/go/min_cli.go
package main

import (
	"fmt"
	"os"
	"strconv"
)

func main() {
	var n int64 = 1000
	if len(os.Args) > 1 {
		if v, err := strconv.ParseInt(os.Args[1], 10, 64); err == nil {
			n = v
		}
	}
	var acc int64
	for i := int64(1); i <= n; i++ {
		acc += i
	}
	fmt.Println(acc)
}
