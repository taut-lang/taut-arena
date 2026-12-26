// arenas/http-arena/clevernet-race/rivals/rust/main.rs
// Zero-crate rustc -C opt-level=3 single-core kqueue/epoll HTTP/1.1 + HTTP/2 (h2c) rival server
// implementing cleverNet's exact "Every answer different" 8-rotating-response contract.
use std::collections::HashMap;
use std::io::{ErrorKind, Read, Write};
use std::net::{TcpListener, TcpStream};
use std::os::fd::{AsRawFd, RawFd};
use std::time::{SystemTime, UNIX_EPOCH};

const VARIANTS: [&[u8]; 8] = [
    b"aaaa",
    b"bbbbbbbbbbb",
    b"ccccccccccccccccccc",
    b"dddddddddddddddddddddddddd",
    b"eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee",
    b"fffffffffffffffffffffffffffffffffffffffff",
    b"gggggggggggggggggggggggggggggggggggggggggggggggggggg",
    b"hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh",
];

const H2_PREF: &[u8] = b"PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";

#[cfg(any(target_os = "macos", target_os = "freebsd"))]
mod poller {
    use std::os::fd::RawFd;
    pub const EVFILT_READ: i16 = -1;
    pub const EVFILT_WRITE: i16 = -2;
    pub const EV_ADD: u16 = 0x0001;
    pub const EV_DELETE: u16 = 0x0002;

    #[repr(C)]
    #[derive(Clone, Copy)]
    pub struct Kevent {
        pub ident: usize,
        pub filter: i16,
        pub flags: u16,
        pub fflags: u32,
        pub data: isize,
        pub udata: *mut core::ffi::c_void,
    }

    #[repr(C)]
    pub struct Timespec {
        pub tv_sec: isize,
        pub tv_nsec: isize,
    }

    unsafe extern "C" {
        pub fn kqueue() -> i32;
        pub fn kevent(
            kq: i32,
            changelist: *const Kevent,
            nchanges: i32,
            eventlist: *mut Kevent,
            nevents: i32,
            timeout: *const Timespec,
        ) -> i32;
    }

    pub fn open() -> i32 {
        unsafe { kqueue() }
    }

    pub fn add_read(kq: i32, fd: RawFd) {
        let ev = Kevent {
            ident: fd as usize,
            filter: EVFILT_READ,
            flags: EV_ADD,
            fflags: 0,
            data: 0,
            udata: core::ptr::null_mut(),
        };
        unsafe { kevent(kq, &ev, 1, core::ptr::null_mut(), 0, core::ptr::null()) };
    }

    pub fn mod_write(kq: i32, fd: RawFd, enable: bool) {
        let ev = Kevent {
            ident: fd as usize,
            filter: EVFILT_WRITE,
            flags: if enable { EV_ADD } else { EV_DELETE },
            fflags: 0,
            data: 0,
            udata: core::ptr::null_mut(),
        };
        unsafe { kevent(kq, &ev, 1, core::ptr::null_mut(), 0, core::ptr::null()) };
    }

    pub fn wait(kq: i32, out: &mut [(RawFd, bool)]) -> usize {
        let mut raw = [Kevent {
            ident: 0,
            filter: 0,
            flags: 0,
            fflags: 0,
            data: 0,
            udata: core::ptr::null_mut(),
        }; 256];
        let ts = Timespec { tv_sec: 0, tv_nsec: 10_000_000 };
        let n = unsafe { kevent(kq, core::ptr::null(), 0, raw.as_mut_ptr(), 256, &ts) };
        if n <= 0 {
            return 0;
        }
        let count = (n as usize).min(out.len());
        for i in 0..count {
            out[i] = (raw[i].ident as RawFd, raw[i].filter == EVFILT_WRITE);
        }
        count
    }
}

#[cfg(target_os = "linux")]
mod poller {
    use std::os::fd::RawFd;
    const EPOLL_CTL_ADD: i32 = 1;
    const EPOLL_CTL_MOD: i32 = 3;
    const EPOLLIN: u32 = 0x001;
    const EPOLLOUT: u32 = 0x004;

    #[repr(C, packed)]
    #[derive(Clone, Copy)]
    pub struct EpollEvent {
        pub events: u32,
        pub data: u64,
    }

    unsafe extern "C" {
        pub fn epoll_create1(flags: i32) -> i32;
        pub fn epoll_ctl(epfd: i32, op: i32, fd: i32, event: *const EpollEvent) -> i32;
        pub fn epoll_wait(epfd: i32, events: *mut EpollEvent, maxevents: i32, timeout: i32) -> i32;
    }

    pub fn open() -> i32 {
        unsafe { epoll_create1(0) }
    }

    pub fn add_read(ep: i32, fd: RawFd) {
        let ev = EpollEvent { events: EPOLLIN, data: fd as u64 };
        unsafe { epoll_ctl(ep, EPOLL_CTL_ADD, fd, &ev) };
    }

    pub fn mod_write(ep: i32, fd: RawFd, enable: bool) {
        let ev = EpollEvent {
            events: if enable { EPOLLIN | EPOLLOUT } else { EPOLLIN },
            data: fd as u64,
        };
        unsafe { epoll_ctl(ep, EPOLL_CTL_MOD, fd, &ev) };
    }

    pub fn wait(ep: i32, out: &mut [(RawFd, bool)]) -> usize {
        let mut raw = [EpollEvent { events: 0, data: 0 }; 256];
        let n = unsafe { epoll_wait(ep, raw.as_mut_ptr(), 256, 10) };
        if n <= 0 {
            return 0;
        }
        let count = (n as usize).min(out.len());
        for i in 0..count {
            out[i] = (raw[i].data as RawFd, (raw[i].events & EPOLLOUT) != 0);
        }
        count
    }
}

struct Conn {
    stream: TcpStream,
    proto: u8, // 0=detect, 1=h1, 2=h2c
    h2_pref_done: bool,
    rbuf: Vec<u8>,
    wbuf: Vec<u8>,
    woff: usize,
    wreg: bool,
}

fn format_date_from_unix(secs: u64) -> String {
    let days = (secs / 86400) as i64;
    let rem = secs % 86400;
    let h = rem / 3600;
    let m = (rem % 3600) / 60;
    let s = rem % 60;
    let dow = ((days + 4).rem_euclid(7)) as usize;
    let z = days + 719468;
    let era = if z >= 0 { z } else { z - 146096 } / 146097;
    let doe = (z - era * 146097) as u64;
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y0 = yoe as i64 + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let mo = if mp < 10 { mp + 3 } else { mp - 9 } as usize;
    let y = if mo <= 2 { y0 + 1 } else { y0 };
    const DOW: [&str; 7] = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
    const MON: [&str; 12] = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    format!("{}, {:02} {} {:04} {:02}:{:02}:{:02} GMT", DOW[dow], d, MON[mo - 1], y, h, m, s)
}

fn parse_u64(b: &[u8]) -> Option<u64> {
    if b.is_empty() || b.len() > 19 {
        return None;
    }
    let mut v: u64 = 0;
    for &c in b {
        if !c.is_ascii_digit() {
            return None;
        }
        v = v * 10 + (c - b'0') as u64;
    }
    Some(v)
}

fn push_h1_response(out: &mut Vec<u8>, path: &[u8], date: &[u8], s16k: &[u8], s1k: &[u8]) {
    if let Some(rest) = path.strip_prefix(b"/vary/") {
        let vid = (parse_u64(rest).unwrap_or(0) & 7) as usize;
        out.extend_from_slice(b"HTTP/1.1 200 OK\r\nServer: rust-kqueue\r\nDate: ");
        out.extend_from_slice(date);
        out.extend_from_slice(b"\r\nContent-Type: text/plain\r\nX-Variant: ");
        out.extend_from_slice(VARIANTS[vid]);
        out.extend_from_slice(b"\r\nContent-Length: 13\r\nConnection: keep-alive\r\n\r\nHello, World!");
    } else if path == b"/plaintext" || path == b"/" {
        out.extend_from_slice(b"HTTP/1.1 200 OK\r\nServer: rust-kqueue\r\nDate: ");
        out.extend_from_slice(date);
        out.extend_from_slice(b"\r\nContent-Type: text/plain\r\nContent-Length: 13\r\nConnection: keep-alive\r\n\r\nHello, World!");
    } else if let Some(rest) = path.strip_prefix(b"/users/") {
        if let Some(id) = parse_u64(rest) {
            let body = format!("{{\"id\":{},\"name\":\"{}\"}}", id, id);
            out.extend_from_slice(b"HTTP/1.1 200 OK\r\nServer: rust-kqueue\r\nDate: ");
            out.extend_from_slice(date);
            out.extend_from_slice(b"\r\nContent-Type: application/json\r\nContent-Length: ");
            out.extend_from_slice(body.len().to_string().as_bytes());
            out.extend_from_slice(b"\r\nConnection: keep-alive\r\n\r\n");
            out.extend_from_slice(body.as_bytes());
        } else {
            out.extend_from_slice(b"HTTP/1.1 400 Bad Request\r\nContent-Type: text/plain\r\nContent-Length: 11\r\nConnection: keep-alive\r\n\r\nbad request");
        }
    } else if path == b"/static/16k.bin" {
        out.extend_from_slice(b"HTTP/1.1 200 OK\r\nServer: rust-kqueue\r\nDate: ");
        out.extend_from_slice(date);
        out.extend_from_slice(b"\r\nContent-Type: application/octet-stream\r\nContent-Length: 16384\r\nConnection: keep-alive\r\n\r\n");
        out.extend_from_slice(s16k);
    } else if path == b"/static/1k.bin" {
        out.extend_from_slice(b"HTTP/1.1 200 OK\r\nServer: rust-kqueue\r\nDate: ");
        out.extend_from_slice(date);
        out.extend_from_slice(b"\r\nContent-Type: application/octet-stream\r\nContent-Length: 1024\r\nConnection: keep-alive\r\n\r\n");
        out.extend_from_slice(s1k);
    } else if path == b"/json" {
        out.extend_from_slice(b"HTTP/1.1 200 OK\r\nServer: rust-kqueue\r\nDate: ");
        out.extend_from_slice(date);
        out.extend_from_slice(b"\r\nContent-Type: application/json\r\nContent-Length: 27\r\nConnection: keep-alive\r\n\r\n{\"message\":\"Hello, World!\"}");
    } else {
        out.extend_from_slice(b"HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\nContent-Length: 9\r\nConnection: keep-alive\r\n\r\nnot found");
    }
}

fn h2_push_hdr(out: &mut Vec<u8>, len: usize, ftype: u8, flags: u8, sid: u32) {
    out.push(((len >> 16) & 255) as u8);
    out.push(((len >> 8) & 255) as u8);
    out.push((len & 255) as u8);
    out.push(ftype);
    out.push(flags);
    out.push(((sid >> 24) & 127) as u8);
    out.push(((sid >> 16) & 255) as u8);
    out.push(((sid >> 8) & 255) as u8);
    out.push((sid & 255) as u8);
}

fn h2_push_int(out: &mut Vec<u8>, val: usize, prefix: u32, mask: u8) {
    let maxp = (1usize << prefix) - 1;
    if val < maxp {
        out.push(mask | (val as u8));
        return;
    }
    out.push(mask | (maxp as u8));
    let mut rem = val - maxp;
    while rem >= 128 {
        out.push(((rem & 127) | 128) as u8);
        rem >>= 7;
    }
    out.push((rem & 127) as u8);
}

fn h2_read_int(buf: &[u8], off: usize, prefix: u32) -> Option<(usize, usize)> {
    if off >= buf.len() {
        return None;
    }
    let maxp = (1usize << prefix) - 1;
    let mut v = (buf[off] as usize) & maxp;
    if v < maxp {
        return Some((v, off + 1));
    }
    let mut pos = off + 1;
    let mut shift = 0u32;
    while pos < buf.len() && shift <= 28 {
        let b = buf[pos];
        pos += 1;
        v += ((b & 127) as usize) << shift;
        if (b & 128) == 0 {
            return Some((v, pos));
        }
        shift += 7;
    }
    None
}

fn push_h2_response(out: &mut Vec<u8>, sid: u32, path: &[u8], s16k: &[u8]) {
    let mut hb = Vec::with_capacity(128);
    hb.push(0x88); // :status 200
    let dyn_body: Vec<u8>;
    let body: &[u8];
    if let Some(rest) = path.strip_prefix(b"/vary/") {
        let vid = (parse_u64(rest).unwrap_or(0) & 7) as usize;
        h2_push_int(&mut hb, 31, 4, 0);
        h2_push_int(&mut hb, 10, 7, 0);
        hb.extend_from_slice(b"text/plain");
        hb.push(0);
        h2_push_int(&mut hb, 9, 7, 0);
        hb.extend_from_slice(b"x-variant");
        h2_push_int(&mut hb, VARIANTS[vid].len(), 7, 0);
        hb.extend_from_slice(VARIANTS[vid]);
        h2_push_int(&mut hb, 28, 4, 0);
        h2_push_int(&mut hb, 2, 7, 0);
        hb.extend_from_slice(b"13");
        body = b"Hello, World!";
    } else if let Some(rest) = path.strip_prefix(b"/users/") {
        let id = parse_u64(rest).unwrap_or(0);
        dyn_body = format!("{{\"id\":{},\"name\":\"{}\"}}", id, id).into_bytes();
        h2_push_int(&mut hb, 31, 4, 0);
        h2_push_int(&mut hb, 16, 7, 0);
        hb.extend_from_slice(b"application/json");
        body = &dyn_body;
    } else if path == b"/static/16k.bin" {
        h2_push_int(&mut hb, 31, 4, 0);
        h2_push_int(&mut hb, 24, 7, 0);
        hb.extend_from_slice(b"application/octet-stream");
        body = s16k;
    } else {
        h2_push_int(&mut hb, 31, 4, 0);
        h2_push_int(&mut hb, 10, 7, 0);
        hb.extend_from_slice(b"text/plain");
        body = b"Hello, World!";
    }
    h2_push_hdr(out, hb.len(), 1, 4, sid);
    out.extend_from_slice(&hb);
    h2_push_hdr(out, body.len(), 0, 1, sid);
    out.extend_from_slice(body);
}

fn process_h1(c: &mut Conn, date: &[u8], s16k: &[u8], s1k: &[u8]) {
    let mut pos = 0;
    while pos < c.rbuf.len() {
        let slice = &c.rbuf[pos..];
        let mut end = None;
        for i in 0..slice.len().saturating_sub(3) {
            if &slice[i..i + 4] == b"\r\n\r\n" {
                end = Some(i + 4);
                break;
            }
        }
        let Some(req_len) = end else { break };
        let mut sp1 = 0;
        while sp1 < req_len && slice[sp1] != b' ' {
            sp1 += 1;
        }
        let pstart = (sp1 + 1).min(req_len);
        let mut sp2 = pstart;
        while sp2 < req_len && slice[sp2] != b' ' && slice[sp2] != b'?' {
            sp2 += 1;
        }
        push_h1_response(&mut c.wbuf, &slice[pstart..sp2], date, s16k, s1k);
        pos += req_len;
    }
    if pos > 0 {
        c.rbuf.drain(0..pos);
    }
}

fn process_h2(c: &mut Conn, s16k: &[u8]) {
    let mut pos = 0;
    if !c.h2_pref_done {
        if c.rbuf.len() < H2_PREF.len() {
            return;
        }
        c.h2_pref_done = true;
        pos = H2_PREF.len();
        h2_push_hdr(&mut c.wbuf, 18, 4, 0, 0);
        c.wbuf.extend_from_slice(&[0, 1, 0, 0, 0, 0, 0, 3, 0, 0, 1, 0, 0, 4, 0, 16, 0, 0]);
        h2_push_hdr(&mut c.wbuf, 4, 8, 0, 0);
        c.wbuf.extend_from_slice(&[0, 16, 0, 0]);
    }
    while c.rbuf.len() - pos >= 9 {
        let f = &c.rbuf[pos..];
        let flen = ((f[0] as usize) << 16) | ((f[1] as usize) << 8) | (f[2] as usize);
        let ftype = f[3];
        let flags = f[4];
        let sid = (((f[5] & 127) as u32) << 24)
            | ((f[6] as u32) << 16)
            | ((f[7] as u32) << 8)
            | (f[8] as u32);
        if 9 + flen > c.rbuf.len() - pos {
            break;
        }
        let pay = &c.rbuf[pos + 9..pos + 9 + flen];
        pos += 9 + flen;
        if ftype == 4 && (flags & 1) == 0 {
            h2_push_hdr(&mut c.wbuf, 0, 4, 1, 0);
        } else if ftype == 6 && (flags & 1) == 0 && flen == 8 {
            h2_push_hdr(&mut c.wbuf, 8, 6, 1, 0);
            c.wbuf.extend_from_slice(pay);
        } else if ftype == 1 {
            let mut hpos = 0;
            let mut hend = flen;
            if (flags & 8) != 0 && hpos < hend {
                let pad = pay[hpos] as usize;
                hpos += 1;
                if pad <= hend - hpos {
                    hend -= pad;
                }
            }
            if (flags & 32) != 0 && hend - hpos >= 5 {
                hpos += 5;
            }
            let hslice = &pay[hpos..hend];
            let mut p = 0;
            let mut path: &[u8] = b"/";
            while p < hslice.len() {
                let b = hslice[p];
                if (b & 128) != 0 {
                    let Some((idx, nx)) = h2_read_int(hslice, p, 7) else { break };
                    p = nx;
                    if idx == 4 {
                        path = b"/";
                    }
                } else if (b & 64) != 0 || (b & 32) == 0 {
                    let pref = if (b & 64) != 0 { 6 } else { 4 };
                    let Some((idx, mut nx)) = h2_read_int(hslice, p, pref) else { break };
                    let mut is_p = idx == 4 || idx == 5;
                    if idx == 0 {
                        let Some((nl, n2)) = h2_read_int(hslice, nx, 7) else { break };
                        if n2 + nl > hslice.len() {
                            break;
                        }
                        is_p = &hslice[n2..n2 + nl] == b":path";
                        nx = n2 + nl;
                    }
                    let Some((vl, v2)) = h2_read_int(hslice, nx, 7) else { break };
                    if v2 + vl > hslice.len() {
                        break;
                    }
                    if is_p {
                        path = &hslice[v2..v2 + vl];
                    }
                    p = v2 + vl;
                } else {
                    let Some((_, nx)) = h2_read_int(hslice, p, 5) else { break };
                    p = nx;
                }
            }
            push_h2_response(&mut c.wbuf, sid, path, s16k);
        }
    }
    if pos > 0 {
        c.rbuf.drain(0..pos);
    }
}

fn flush_conn(c: &mut Conn) -> bool {
    while c.woff < c.wbuf.len() {
        match c.stream.write(&c.wbuf[c.woff..]) {
            Ok(0) => return false,
            Ok(n) => c.woff += n,
            Err(e) if e.kind() == ErrorKind::WouldBlock => return true,
            Err(_) => return false,
        }
    }
    c.wbuf.clear();
    c.woff = 0;
    true
}

fn main() {
    let mut addr = String::from("127.0.0.1:8080");
    let args: Vec<String> = std::env::args().collect();
    let mut i = 1;
    while i < args.len() {
        if args[i] == "--listen" && i + 1 < args.len() {
            addr = args[i + 1].clone();
            i += 2;
        } else {
            i += 1;
        }
    }
    let s16k: Vec<u8> = (0..16384).map(|k| b'A' + (k % 26) as u8).collect();
    let s1k: Vec<u8> = (0..1024).map(|k| b'A' + (k % 26) as u8).collect();

    let listener = TcpListener::bind(&addr).expect("bind failed");
    listener.set_nonblocking(true).expect("nonblocking failed");
    let lfd = listener.as_raw_fd();
    let pfd = poller::open();
    poller::add_read(pfd, lfd);

    let mut conns: HashMap<RawFd, Conn> = HashMap::new();
    let mut events = [(0 as RawFd, false); 256];
    let mut tmp = [0u8; 16384];
    let mut cached_sec = 0u64;
    let mut cached_date = String::new();

    loop {
        let now_sec = SystemTime::now().duration_since(UNIX_EPOCH).unwrap_or_default().as_secs();
        if now_sec != cached_sec {
            cached_sec = now_sec;
            cached_date = format_date_from_unix(now_sec);
        }
        let nev = poller::wait(pfd, &mut events);
        for &(fd, is_write) in &events[..nev] {
            if fd == lfd {
                loop {
                    match listener.accept() {
                        Ok((stream, _)) => {
                            let _ = stream.set_nonblocking(true);
                            let _ = stream.set_nodelay(true);
                            let cfd = stream.as_raw_fd();
                            poller::add_read(pfd, cfd);
                            conns.insert(
                                cfd,
                                Conn {
                                    stream,
                                    proto: 0,
                                    h2_pref_done: false,
                                    rbuf: Vec::with_capacity(4096),
                                    wbuf: Vec::with_capacity(8192),
                                    woff: 0,
                                    wreg: false,
                                },
                            );
                        }
                        Err(e) if e.kind() == ErrorKind::WouldBlock => break,
                        Err(_) => break,
                    }
                }
            } else if let Some(c) = conns.get_mut(&fd) {
                let mut dead = false;
                if is_write {
                    if !flush_conn(c) {
                        dead = true;
                    } else if c.wbuf.is_empty() && c.wreg {
                        poller::mod_write(pfd, fd, false);
                        c.wreg = false;
                    }
                } else {
                    loop {
                        match c.stream.read(&mut tmp) {
                            Ok(0) => {
                                dead = true;
                                break;
                            }
                            Ok(n) => c.rbuf.extend_from_slice(&tmp[..n]),
                            Err(e) if e.kind() == ErrorKind::WouldBlock => break,
                            Err(_) => {
                                dead = true;
                                break;
                            }
                        }
                    }
                    if !c.rbuf.is_empty() {
                        if c.proto == 0 {
                            if c.rbuf.len() >= H2_PREF.len() && &c.rbuf[..H2_PREF.len()] == H2_PREF {
                                c.proto = 2;
                            } else if c.rbuf.len() >= H2_PREF.len() || &H2_PREF[..c.rbuf.len()] != &c.rbuf[..] {
                                c.proto = 1;
                            }
                        }
                        if c.proto == 1 {
                            process_h1(c, cached_date.as_bytes(), &s16k, &s1k);
                        } else if c.proto == 2 {
                            process_h2(c, &s16k);
                        }
                        if !flush_conn(c) {
                            dead = true;
                        } else if c.woff < c.wbuf.len() && !c.wreg {
                            poller::mod_write(pfd, fd, true);
                            c.wreg = true;
                        }
                    }
                }
                if dead {
                    conns.remove(&fd);
                }
            }
        }
    }
}
