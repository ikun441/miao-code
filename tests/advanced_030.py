#!/usr/bin/env python3
"""Regression tests for the 0.3.0 advanced language features."""
from pathlib import Path
import subprocess
import sys
import tempfile

binary = str(Path(sys.argv[1] if len(sys.argv) > 1 else "./miao").resolve())
count = 0

def case(name, source, expected=None, error=None, mode="run"):
    global count
    with tempfile.TemporaryDirectory(prefix="miao-advanced-") as temp:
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
        count += 1

case("coalescing and optional access",
     "耄耋 a=空;猫谱 m={x:[42]};喵(a?.x??7,m?.x?[0],m?.z??9);",
     "7 42 9\n")
case("ascending and descending ranges",
     "喵(长度(区间(1,6)),长度(区间(6,0,-2)));逐只(i 在 区间(1,6,2)){喵(i);}逐只(j 在 区间(3,0,-1)){喵(j);}",
     "5 3\n1\n3\n5\n3\n2\n1\n")
case("automatic range direction", "喵(长度(区间(3,0)),长度(区间(0,3,-1)),长度(区间(3,0,1)),长度(区间(4,4)));", "3 0 0 0\n")
case("range cannot have zero step", "区间(0,3,0);", error="步长不能为零")
case("higher order functions",
     "耄耋 twice=哈基米 吕布 (吕布 x){回窝 x*2;};耄耋 positive=哈基米 老六 (吕布 x){回窝 x>0;};"
     "喵(映射([1,2,3],twice),筛选([-1,0,2,3],positive),"
     "折叠([1,2,3],0,哈基米 吕布 (吕布 a,吕布 b){回窝 a+b;}),"
     "任一([1,2,3],哈基米 老六 (吕布 x){回窝 x==3;}),全都([1,2,3],positive));",
     "[2, 4, 6] [2, 3] 6 真 真\n")
case("higher order short circuit",
     "喵(任一([1,2,3],哈基米 老六 (吕布 x){回窝 x==1;}),全都([1,2,3],哈基米 老六 (吕布 x){回窝 x<2;}));",
     "真 假\n")
case("stable sorting and slicing",
     '猫窝 a=[3,1,2,1];喵(排序(a),a,切片(a,1,4),切片(a,3,-5,-1),切片("猫😀咪",0,3,2));',
     "[1, 1, 2, 3] [3, 1, 2, 1] [1, 2, 1] [1, 2, 1, 3] 猫咪\n")
case("sorting keeps exact large integer order",
     "喵(排序([9007199254740993,9007199254740992]));",
     "[9007199254740992, 9007199254740993]\n")
case("range slicing stays lazy",
     "耄耋 r=切片(区间(0,10),1,8,2);喵(类型名(r),长度(r));逐只(x 在 r){喵(x);}",
     "猫步 4\n1\n3\n5\n7\n")
case("range slice representation preserves its exclusive stop",
     "喵(切片(区间(10,0,-2),1,4));",
     "<猫步 8:2:-2>\n")
case("reverse range slicing stays lazy",
     "耄耋 r=切片(区间(0,6),4,0,-2);喵(r);逐只(x 在 r){喵(x);}",
     "<猫步 4:0:-2>\n4\n2\n")
case("custom stable sorting of records",
     "猫窝 rows=[{n:2,id:\"a\"},{n:1,id:\"b\"},{n:2,id:\"c\"}];"
     "喵(映射(排序(rows,哈基米 吕布 (耄耋 a,耄耋 b){"
     "围观(a.n<b.n){回窝 -1;}围观(a.n>b.n){回窝 1;}回窝 0;"
     "}),哈基米 老吴 (耄耋 row){回窝 row.id;}));",
     "[b, a, c]\n")
case("custom sort rejects nonnumeric comparator result",
     "排序([2,1],哈基米 老吴 (耄耋 a,耄耋 b){回窝 \"先后\";});",
     error="必须返回有限数字")
case("custom sort propagates comparator throws",
     "试试{排序([2,1],哈基米 (耄耋 a,耄耋 b){炸毛 \"比较炸毛\";});}接住(e){喵(e);}",
     "比较炸毛\n")
case("typed array pattern binding",
     "看看([[1,2]]){当 [吕布[] xs]{喵(xs);}}",
     "[1, 2]\n")
case("sorting rejects mixed values", '排序([1,"猫"]);', error="必须全部是数字")
case("slice rejects zero step", "切片([1,2],0,2,0);", error="步长不能为零")
case("higher order propagates thrown values",
     "试试{映射([1],哈基米(吕布 x){炸毛 \"猫\";});}接住(e){喵(e);}",
     "猫\n")
case("match arrays, typed binding, and guard",
     "对暗号([4,5]){当 [吕布 x,吕布 y] 守卫(x<0){喵(\"negative\");}"
     "当 [吕布 x,吕布 y] 守卫(x==4){喵(x+y);}"
     "当 _{喵(\"wildcard\");}}",
     "9\n")
case("match fallback and no match",
     "对暗号(\"猫\"){当 1{喵(1);}否则{喵(\"fallback\");}}对暗号(2){当 3{喵(3);}}",
     "fallback\n")
case("look at me match alias",
     "看看([42]){当 [吕布 x]{喵(x);}}",
     "42\n")
case("match scrutinee evaluated once",
     "吕布 n=0;哈基米 f(){n++;回窝 [42];}对暗号(f()){当 [吕布 x] 守卫(x==42){喵(n,x);}}",
     "1 42\n")

print(f"miao-code: {count} advanced 0.3.0 cases passed")
