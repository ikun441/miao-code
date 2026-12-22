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

case("numbers", '喵(0x2a,0b101010,1.25e2,7/2,7%2);', "42 42 125 3 1\n")
case("precedence", '喵(1+2*3,(1+2)*3,真||假&&假);', "7 9 真\n")
case("UTF-8 indexing", '喵(长度("猫😀a"),"猫😀a"[0],"猫😀a"[1],"猫😀a"[2]);', "3 猫 😀 a\n")
case("escaped strings", r'喵("猫\n粮\t\"喵\"\\");', '猫\n粮\t"喵"\\\n')
case("mixed list and map", '猫窝 a=[1,"猫",真];猫谱 m={a:1,b:2};m.a=3;m["c"]=4;喵(a,m.a,m["c"],长度(m),m.none);', '[1, 猫, 真] 3 4 3 空\n')
case("array aliases", '猫窝 a=[];吕布[] b=a;加入(a,1);b[0]=42;喵(a[0]);', '42\n')
case("typed alias rejects", '猫窝 a=[];吕布[] b=a;加入(a,"猫");', error="类型不合")
case("typed initial rejects", '吕布[] a=[1,"猫"];', error="声明为")
case("typed assignment rejects", '吕布[] a=[1];a[0]=1.5;', error="不同类型")
case("typed function result", '哈基米 吕布[] f(){回窝 [];}耄耋 a=f();加入(a,"猫");', error="类型不合")
case("defaults", '吕布 a;刀哥 b;老六 c;老吴 d;猫窝 e;猫谱 f;耄耋 g;喵(a,b,c,长度(d),e,f,g);', '0 0 假 0 [] {} 空\n')
case("default arguments reference earlier parameters", '哈基米 吕布 f(吕布 a,吕布 b=a+1){回窝 b;}喵(f(40),f(40,9));', '41 9\n')
case("typed variadic arguments", '哈基米 吕布 总和(吕布... 数字){吕布 s=0;逐只(x 在 数字){s+=x;}回窝 s;}喵(总和(1,2,3,4));', '10\n')
case("variadic empty and default", '哈基米 吕布 拼(老吴 sep="/",耄耋... xs){喵(sep);回窝 长度(xs);}喵(拼(),拼("猫",1,2));', '/\n猫\n0 2\n')
case("variadic type rejects", '哈基米 f(吕布... xs){}f(1,"猫");', error="猫窝类型不合")
case("reserved literal and builtin names", '吕布 真=1;', error="不能重新声明", mode="check")
case("dynamic rebind", '耄耋 a=1;a="猫";a=空;喵(a);', '空\n')
case("strict typed null", '吕布 a=空;', error="声明为")
case("float promotion", '刀哥 a=1;a+=0.5;喵(a);', '1.5\n')
case("float array integer promotion", '刀哥[] a=[1,2.5];加入(a,3);a[0]=4;喵(a);', '[4, 2.5, 3]\n')
case("constant", '封印 吕布 a=1;a=2;', error="常量")
case("constant increment", '封印 吕布 a=1;a++;', error="常量")
case("shallow constant", '封印 猫窝 a=[1];a[0]=2;喵(a);', '[2]\n')
case("duplicate declaration", '吕布 a=1;吕布 a=2;', error="同一层")
case("scope", '吕布 a=1;{吕布 a=2;喵(a);}喵(a);', '2\n1\n')
case("scope leak", '{吕布 a=1;}喵(a);', error="找不到")
case("short circuit", '喵(假&&(1/0),真||不存在);', '假 真\n')
case("truthiness", '围观([]){喵(0);}否则{喵(1);}围观("猫"){喵(2);}', '1\n2\n')
case("branches", '围观(假){喵(0);}否则 围观(真){喵(1);}否则{喵(2);}', '1\n')
case("for continue break", '巡逻(吕布 i=0;i<6;i++){围观(i==1){嚼口香糖;}围观(i==4){溜了;}喵(i);}', '0\n2\n3\n')
case("while and foreach", '吕布 i=0;哈气(i<2){i++;}逐只(x 在 [3,4]){i+=x;}喵(i);', '9\n')
case("map foreach snapshot", '猫谱 m={a:1,b:2};逐只(k 在 m){删掉(m,k);喵(k);}喵(长度(m));', 'a\nb\n0\n')
case("string foreach utf8", '逐只(ch 在 "猫😀a"){喵(ch);}', '猫\n😀\na\n')
case("empty for", '巡逻(;;){喵("猫");溜了;}', '猫\n')
case("recursion", '哈基米 吕布 f(吕布 n){围观(n<=1){回窝 1;}回窝 n*f(n-1);}喵(f(8));', '40320\n')
case("closure escapes", '哈基米 make(吕布 n){回窝 哈基米 吕布 (){n++;回窝 n;};}耄耋 f=make(40);喵(f(),f());', '41 42\n')
case("higher order", '哈基米 call(f,x){回窝 f(x);}喵(call(哈基米(x){回窝 x*2;},21));', '42\n')
case("match literal and wildcard", '对暗号(2){当 1{喵("one");}当 2{喵("two");}否则{喵("other");}}', 'two\n')
case("match typed and array binding", '对暗号([3,4]){当 [吕布 x,吕布 y]{喵(x+y);}否则{喵("bad");}}', '7\n')
case("match guard falls through", '对暗号(4){当 吕布 x 守卫(x<0){喵("neg");}当 吕布 x{喵(x);}}', '4\n')
case("match no branch", '对暗号("猫"){当 "狗"{喵(1);}}喵(2);', '2\n')
case("看看 alias", '看看(2){当 2{喵("看到了");}否则{喵("没看到");}}', '看到了\n')
case("arity", '哈基米 f(x){回窝 x;}f();', error="需要至少1个参数")
case("return type", '哈基米 吕布 f(){回窝 "猫";}f();', error="约定返回")
case("missing typed return", '哈基米 吕布 f(){}f();', error="约定返回")
case("repeat output", '喵喵("a","b");', 'a b\na b\n')
case("no op meow", '喵();', '\n')
case("builtin identity", '喵(吸猫("喵"));', '喵\n')
case("enum", '猫籍 T{a=3,b,c=10,d}喵(T.a,T.b,T.c,T.d);', '3 4 10 11\n')
case("class inheritance", '猫咖 A{哈基米 出生(x){本喵.x=x;}哈基米 value(){回窝 本喵.x;}}猫咖 B 继承 A{哈基米 value(){回窝 本喵.x+1;}}耄耋 b=B(41);耄耋 f=b.value;喵(f());', '42\n')
case("instance identity", '猫咖 A{}耄耋 a=A();耄耋 b=a;喵(a==b,a==A());', '真 假\n')
case("exception from call", '哈基米 f(){炸毛 42;}试试{f();喵("bad");}接住(e){喵(e);}最后{喵("done");}', '42\ndone\n')
case("nested rethrow", '试试{试试{炸毛 "x";}最后{喵("inner");}}接住(e){喵(e);}', 'inner\nx\n')
case("finally before return", '哈基米 f(){试试{回窝 41;}最后{喵("done");}}喵(f());', 'done\n41\n')
case("finally override return", '哈基米 f(){试试{回窝 41;}最后{回窝 42;}}喵(f());', '42\n')
case("finally break", '哈气(真){试试{溜了;}最后{喵("bye");}}', 'bye\n')
case("uncaught call throw", '哈基米 f(){炸毛 "lost";}f();', error="未捕获")
case("runtime is not user throw", '试试{喵(1/0);}接住(e){喵("bad");}', error="除数")
case("single evaluation assignment", '吕布 i=0;猫窝 a=[1,2];a[i++]+=4;喵(i,a);', '1 [5, 2]\n')
case("evaluation order assignment", '吕布 i=0;猫窝 a=[1,2];a[i++]=i;喵(i,a);', '1 [1, 2]\n')
case("int precision", '喵(9007199254740992==9007199254740993,9007199254740993>9007199254740992);', '假 真\n')
case("int min", '吕布 x=-9223372036854775807-1;喵(x,x%(-1),x*0);', '-9223372036854775808 0 0\n')
for expr in ['9223372036854775807+1','(-9223372036854775807-1)-1','9223372036854775807*2','(-9223372036854775807-1)/(-1)','-(-9223372036854775807-1)']:
    case("overflow "+expr, '喵('+expr+');', error="溢出")
case("compound overflow", '吕布 x=9223372036854775807;x+=1;', error="溢出")
case("float finite", '喵(1.0e308*10);', error="有限范围")
case("array bound", '喵([1][-1]);', error="下标")
case("string bound", '喵("猫"[1]);', error="下标")
case("parse return", '回窝 1;', error="回窝只能", mode="check")
case("parse break", '溜了;', error="只能出现在", mode="check")
case("parse nested break", '哈气(真){哈基米 f(){溜了;}}', error="只能出现在", mode="check")
case("parse missing semicolon", '吕布 a=1', error="分号", mode="check")
case("invalid utf8", b'\xff', error="UTF-8", mode="check")
case("NUL", b'//\x00', error="UTF-8", mode="check")
case("invalid escape", r'喵("\q");', error="转义", mode="check")
case("unclosed comment", '/*', error="注释", mode="check")
case("nested comment and BOM", '\ufeff/* a /* b */ c */喵(42);', '42\n')
case("module", '串门 "lib.miao" 叫做 库;喵(库.f(21),库._private);串门 "lib.miao" 叫做 又;喵(又.n);', 'loaded\n42 空\n42\n',
     files={'lib.miao':'喵("loaded");吕布 n=42;吕布 _private=1;哈基米 f(x){回窝 x*2;}'})
case("module direct import", '串门 "lib.miao";喵(n);', '42\n', files={'lib.miao':'吕布 n=42;'})
case("module cycle", '串门 "a.miao";', error="循环串门", files={'a.miao':'串门 "b.miao";','b.miao':'串门 "a.miao";'})
case("module missing", '串门 "absent.miao";', error="找不到串门")
case("check does not import", '串门 "absent.miao";', '', mode="check")
case("caught module throw retry", '试试{串门 "x.miao";}接住(e){喵(e);}试试{串门 "x.miao";}接住(e){喵(e);}', '42\n42\n', files={'x.miao':'炸毛 42;'})
case("recursive guard", '哈基米 f(){回窝 f();}f();', error="层")
case("print loop budget", '巡逻(吕布 i=0;i<2200;i++){喵(i);}', ''.join(str(i)+'\n' for i in range(2200)))
case("cyclic output", '猫窝 a=[];加入(a,a);喵(a==a);', '真\n')
case("map stdlib order and delete", '猫谱 m={a:1,b:"二",c:3};喵(键们(m),值们(m),有无(m,"b"),删掉(m,"b"),有无(m,"b"),键们(m));', '[a, b, c] [1, 二, 3] 真 真 假 [a, c]\n')
case("stdlib map miss and missing delete", '猫谱 m={a:1};喵(有无(m,"z"),删掉(m,"z"),键们(m),值们(m));', '假 假 [a] [1]\n')
case("stdlib array and string membership", '猫窝 a=[1,"猫",真];喵(有无(a,"猫"),有无(a,2),有无("哈基米","基米"),有无("哈基米","吕布"));', '真 假 真 假\n')
case("stdlib type names", '喵(类型名(1),类型名(1.5),类型名("猫"),类型名(真),类型名([]),类型名({}),类型名(空));', '吕布 刀哥 老吴 老六 猫窝 猫谱 耄耋\n')
case("stdlib arity and container errors", '键们([]);', error="键们的参数必须是猫谱")
case("stdlib membership key type error", '有无({},1);', error="第二个参数必须是老吴字符串")
case("stdlib delete key type error", '删掉({},1);', error="第二个参数必须是老吴字符串键")
case("stdlib type name arity error", '类型名();', error="类型名需要一个参数")
print(f"miao-code: {count} regression cases passed")
