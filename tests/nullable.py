#!/usr/bin/env python3
"""Behavioral and failure regressions; no third-party packages."""
from pathlib import Path
import subprocess
import sys
import tempfile

binary = str(Path(sys.argv[1] if len(sys.argv) > 1 else "./miao").resolve())
count = 0

def case(name, source, expected=None, error=None, files=None, mode="run"):
    global count
    with tempfile.TemporaryDirectory(prefix="miao-test-") as temp:
        root = Path(temp)
        for path, text in (files or {}).items():
            (root / path).parent.mkdir(parents=True, exist_ok=True)
            (root / path).write_text(text, encoding="utf-8")
        path = root / "main.miao"
        if isinstance(source, bytes):
            path.write_bytes(source)
        else:
            path.write_text(source, encoding="utf-8")
        result = subprocess.run([binary, mode, str(path)], capture_output=True, timeout=10)
        stdout = result.stdout.decode("utf-8", "replace")
        stderr = result.stderr.decode("utf-8", "replace")
        if error:
            good = result.returncode == 1 and "哦内个内个 错误：" in stderr and error in stderr
        else:
            good = result.returncode == 0 and (expected is None or stdout == expected)
        assert good, f"{name}: status={result.returncode}\nstdout={stdout!r}\nstderr={stderr!r}"
        assert "runtime error:" not in stderr and "AddressSanitizer" not in stderr, stderr
        count += 1


case("null coalescing", '喵(空??42,假??42,0??42,""??42,[]??42);', "42 假 0  []\n")
case("coalescing short circuit", '喵(42??不存在,空??空??"猫");', "42 猫\n")
case("coalescing precedence", '喵(空??1+2*3,假??真||真,(空??假)||真);', "7 假 真\n")
case("coalescing evaluation order", '吕布 n=0;哈基米 f(){n++;回窝 空;}喵(f()??f()??n,n);', "2 2\n")
case("optional null properties", '耄耋 a=空;喵(a?.猫,a?.猫?.窝,a?["猫"]);', "空 空 空\n")
case("optional index skips side effects", '吕布 n=0;耄耋 a=空;喵(a?[n++],n,a?[不存在]);', "空 0 空\n")
case("optional nonnull access", '猫谱 a={猫:{窝:[42]}};喵(a?.猫?.窝?[0],a?.不存在??"猫", "猫😀"?[1]);', "42 猫 😀\n")
case("optional receiver evaluated once", '吕布 n=0;哈基米 f(){n++;回窝 {x:42};}喵(f()?.x,n);', "42 1\n")
case("optional index evaluated once", '吕布 n=0;喵([42]?[n++],n);', "42 1\n")
case("optional class method", '猫咖 A{哈基米 f(){回窝 42;}}耄耋 a=A();喵(a?.f());', "42\n")
case("optional does not swallow property type", '喵(1?.x);', error="点号属性")
case("optional does not swallow index type", '喵(1?[0]);', error="下标需要")
case("optional does not swallow bounds", '喵([]?[0]);', error="数组下标")
case("optional does not swallow string bounds", '喵("" ?[0]);', error="字符串下标")
case("optional is per access", '喵(空?.x.y);', error="点号属性")
case("ordinary null index evaluates key", '吕布 n=0;喵(空[n++]);', error="下标需要")
case("optional property assignment rejected", '猫谱 a={x:1};a?.x=2;', error="安全访问不能作为赋值目标", mode="check")
case("optional index assignment rejected", '猫窝 a=[1];a?[0]+=2;', error="安全访问不能作为赋值目标", mode="check")
case("optional nested assignment rejected", '猫谱 a={x:{y:1}};a?.x.y=2;', error="安全访问不能作为赋值目标", mode="check")
case("coalescing recursion bounded", '喵(' + '空??'*2000 + '42);', error="嵌套", mode="check")
print(f"miao-code: {count} nullable cases passed")
