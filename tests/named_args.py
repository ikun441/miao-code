#!/usr/bin/env python3
"""Focused named-argument binding regressions; no third-party packages."""
from pathlib import Path
import subprocess
import sys
import tempfile

binary = str(Path(sys.argv[1] if len(sys.argv) > 1 else "./miao").resolve())
count = 0

def case(name, source, expected=None, error=None, mode="run"):
    global count
    with tempfile.TemporaryDirectory(prefix="miao-named-args-") as temp:
        path = Path(temp) / "main.miao"
        path.write_text(source, encoding="utf-8")
        result = subprocess.run([binary, mode, str(path)], capture_output=True, timeout=10)
        stdout = result.stdout.decode("utf-8", "replace")
        stderr = result.stderr.decode("utf-8", "replace")
        if error:
            good = result.returncode == 1 and "哦内个内个 错误：" in stderr and error in stderr
        else:
            good = result.returncode == 0 and stdout == expected
        assert good, f"{name}: status={result.returncode}\nstdout={stdout!r}\nstderr={stderr!r}"
        assert "runtime error:" not in stderr and "AddressSanitizer" not in stderr, stderr
        count += 1

case("named reorder and omitted default",
     '哈基米 吕布 格式(吕布 a,吕布 b=3,吕布 c=0){回窝 a*100+b*10+c;}喵(格式(1,c:9),格式(c:8,a:2));',
     "139 238\n")
case("named parameters can follow positional arguments",
     '哈基米 吕布 取值(吕布 a,吕布 b,吕布 c){回窝 a*100+b*10+c;}喵(取值(1,c:3,b:2));',
     "123\n")
case("defaults evaluate in the call environment in declaration order",
     '哈基米 吕布 f(吕布 a,吕布 b=a+1,吕布 c=b+1){回窝 c;}喵(f(a:40),f(1,c:8));',
     "42 8\n")
case("variadic tail after named fixed parameters",
     '哈基米 吕布 sum(吕布 base=10,吕布... xs){吕布 n=base;逐只(x 在 xs){n+=x;}回窝 n;}喵(sum(1,2,3),sum(base:40));',
     "6 40\n")
case("lambda accepts named arguments",
     '耄耋 f=哈基米 吕布 (吕布 x,吕布 y){回窝 x*2+y;};喵(f(y:2,x:20));',
     "42\n")
case("constructor forwards named arguments",
     '猫咖 Pair{哈基米 出生(吕布 left,吕布 right=1){本喵.v=left*10+right;}}喵(Pair(right:2,left:4).v);',
     "42\n")
case("unknown named argument",
     '哈基米 f(吕布 x){}f(y:1);', error="没有名为")
case("duplicate named argument",
     '哈基米 f(吕布 x){}f(x:1,x:2);', error="重复传入")
case("positional and named duplicate binding",
     '哈基米 f(吕布 x){}f(1,x:2);', error="重复传入")
case("missing required argument after named binding",
     '哈基米 f(吕布 x,吕布 y){}f(y:2);', error="缺少参数“x”")
case("too many positionals before named argument",
     '哈基米 f(吕布 x){}f(1,2);', error="参数过多")
case("positional argument after named argument is rejected",
     '哈基米 f(吕布 x,吕布 y){}f(x:1,2);', error="命名参数后不能再放位置参数", mode="check")
case("native named arguments are rejected",
     '长度(x:[]);', error="内建函数暂不支持命名参数")
case("named argument expressions evaluate once in source order",
     '吕布 n=0;哈基米 吕布 f(吕布 a,吕布 b){回窝 a*10+b;}哈基米 吕布 bump(){n++;回窝 n;}喵(f(b:bump(),a:bump()),n);',
     "21 2\n")
print(f"miao-code: {count} named-argument cases passed")
