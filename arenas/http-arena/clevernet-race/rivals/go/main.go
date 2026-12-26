// arenas/http-arena/clevernet-race/rivals/go/main.go
// Zero-dependency Go 1.27+ stdlib single-core HTTP/1.1 + HTTP/2 (h2c) rival server
// implementing cleverNet's exact "Every answer different" 8-rotating-response contract.
package main

import (
	"flag"
	"fmt"
	"net"
	"net/http"
	"os"
	"runtime"
	"strconv"
	"strings"
)

var (
	helloBody = []byte("Hello, World!")
	jsonHello = []byte(`{"message":"Hello, World!"}`)
	variants  = [8]string{
		"aaaa",
		"bbbbbbbbbbb",
		"ccccccccccccccccccc",
		"dddddddddddddddddddddddddd",
		"eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee",
		"fffffffffffffffffffffffffffffffffffffffff",
		"gggggggggggggggggggggggggggggggggggggggggggggggggggg",
		"hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh",
	}
	static16k []byte
	static1k  []byte
)

func initPayloads() {
	static16k = make([]byte, 16384)
	for i := range static16k {
		static16k[i] = byte('A' + (i % 26))
	}
	static1k = make([]byte, 1024)
	for i := range static1k {
		static1k[i] = byte('A' + (i % 26))
	}
}

func handler(w http.ResponseWriter, r *http.Request) {
	p := r.URL.Path
	h := w.Header()
	h.Set("Server", "go-stdlib")
	if strings.HasPrefix(p, "/vary/") {
		id, _ := strconv.Atoi(p[6:])
		h.Set("Content-Type", "text/plain")
		h.Set("X-Variant", variants[id&7])
		h.Set("Content-Length", "13")
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write(helloBody)
		return
	}
	if p == "/plaintext" || p == "/" {
		h.Set("Content-Type", "text/plain")
		h.Set("Content-Length", "13")
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write(helloBody)
		return
	}
	if strings.HasPrefix(p, "/users/") {
		raw := p[7:]
		id, err := strconv.ParseUint(raw, 10, 64)
		if err != nil {
			h.Set("Content-Type", "text/plain")
			h.Set("Content-Length", "11")
			w.WriteHeader(http.StatusBadRequest)
			_, _ = w.Write([]byte("bad request"))
			return
		}
		var buf [64]byte
		out := append(buf[:0], `{"id":`...)
		out = strconv.AppendUint(out, id, 10)
		out = append(out, `,"name":"`...)
		out = strconv.AppendUint(out, id, 10)
		out = append(out, `"}`...)
		h.Set("Content-Type", "application/json")
		h.Set("Content-Length", strconv.Itoa(len(out)))
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write(out)
		return
	}
	if p == "/static/16k.bin" {
		h.Set("Content-Type", "application/octet-stream")
		h.Set("Content-Length", "16384")
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write(static16k)
		return
	}
	if p == "/static/1k.bin" {
		h.Set("Content-Type", "application/octet-stream")
		h.Set("Content-Length", "1024")
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write(static1k)
		return
	}
	if p == "/json" {
		h.Set("Content-Type", "application/json")
		h.Set("Content-Length", "27")
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write(jsonHello)
		return
	}
	h.Set("Content-Type", "text/plain")
	h.Set("Content-Length", "9")
	w.WriteHeader(http.StatusNotFound)
	_, _ = w.Write([]byte("not found"))
}

func main() {
	listen := flag.String("listen", "127.0.0.1:8080", "listen address HOST:PORT")
	workers := flag.Int("workers", 1, "GOMAXPROCS worker count")
	flag.Parse()

	if *workers < 1 {
		*workers = 1
	}
	runtime.GOMAXPROCS(*workers)
	initPayloads()

	ln, err := net.Listen("tcp4", *listen)
	if err != nil {
		fmt.Fprintf(os.Stderr, "go-rival: listen failed: %v\n", err)
		os.Exit(1)
	}
	var protos http.Protocols
	protos.SetHTTP1(true)
	protos.SetUnencryptedHTTP2(true)

	srv := &http.Server{
		Handler:   http.HandlerFunc(handler),
		Protocols: &protos,
	}
	if err := srv.Serve(ln); err != nil {
		fmt.Fprintf(os.Stderr, "go-rival: serve failed: %v\n", err)
		os.Exit(1)
	}
}
