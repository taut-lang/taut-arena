# benchmarks/peer-languages-arena/workloads/mojo/min_cli.mojo
from std.sys import argv


def main():
    var args = argv()
    var n: Int64 = 1000
    if len(args) > 1:
        try:
            n = Int64(atol(String(args[1])))
        except:
            n = 1000
    var acc: Int64 = 0
    var i: Int64 = 1
    while i <= n:
        acc += i
        i += 1
    print(acc)
