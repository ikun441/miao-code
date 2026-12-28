# miao-code

> **纯整活**：用 C11 编写的中文猫梗编程语言实验。好玩优先，不面向生产使用。

吕布、刀哥、老六、老吴、耄耋进入类型系统；哈基米定义函数，围观选择分支，哈气和巡逻循环，看看/对暗号匹配模式，猫咖创建类，猫籍定义枚举，串门导入模块。完整规范和已知边界见 [SPEC.md](SPEC.md)，梗词与来源入口见 [MEMES.md](MEMES.md)。

<!-- project-film:start -->

## 90 秒项目短片

<a href=".github/media/promo.mp4">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset=".github/media/poster.png">
    <img src=".github/media/preview.gif" alt="miao-code · 90 秒项目短片" width="960">
  </picture>
</a>

[观看完整短片](.github/media/promo.mp4) · [静态封面](.github/media/poster.png) · [中文字幕](.github/media/captions.vtt) · [可编辑源码](.github/media/promo-source.zip)

90 秒 · 1080p · 原创配乐。功能动效采用已标注的示例数据，具体能力与限制以本文档为准。

<!-- project-film:end -->

## 快速开始

需要支持 C11 的编译器和 Make：

    make
    ./miao run examples/hello.miao
    ./miao check examples/advanced.miao

也可以直接编译：

    cc -std=c11 -Wall -Wextra -Wpedantic src/miao.c -lm -o miao

命令用法：miao run FILE 执行；miao check FILE 只检查语法；miao FILE 是 run 的简写；miao --version 查看版本。

## 示例

    哈基米 吕布 加起来(吕布 a, 吕布 b) {
        回窝 a + b;
    }
    吕布 答案 = 加起来(20, 22);
    围观 (答案 == 42) {
        喵("猫猫批准了这个答案");
    }

凶猫类型小剧场在 [examples/cats.miao](examples/cats.miao)，高级语法组合在 [examples/advanced.miao](examples/advanced.miao)，导入演示模块是 [examples/library.miao](examples/library.miao)。

## 语言特性

miao-code 不是把同一个“喵”重复很多遍的编码谜题，而是一门有常规表达式和清晰控制流、再把梗词放进语法与类型系统的中文实验语言。当前 0.3.0 解释器实现了：变量与常量、运行时类型约束、闭包和高阶函数、带默认值/命名参数/末尾可变参数的函数、数组与映射、短路逻辑、空值合并与空值安全访问、条件分支、while/for/foreach 循环、惰性整数区间、模式匹配、异常捕获与 finally、类与单继承、枚举、相对路径模块导入，以及 UTF-8 字符串长度、索引和逐只遍历。吕布/刀哥/老六/老吴也有典韦/曹操/貂蝉同类类型别名。

内建函数包括 长度、加入、吸猫、键们、值们、有无、删掉、类型名、区间、映射、筛选、折叠、任一、全都、排序和切片。排序默认对数字或字符串稳定升序，也可传入比较哈基米来排序映射、实例等任意值；切片支持数组、UTF-8 字符串与惰性区间。类型名册将吕布映射为整数、刀哥映射为浮点数、老六映射为布尔值、老吴映射为字符串、耄耋映射为动态值；猫窝和猫谱分别用于数组与映射，猫步表示整数区间。完整语法、行为和资源限制见 [SPEC.md](SPEC.md)。梗名来源、设计解释和查阅入口见 [MEMES.md](MEMES.md)。

这是一门树遍历解释器语言，不是工业级“全功能语言”。目前没有泛型、异步/协程、线程、宏、FFI、字节码/原生编译或通用迭代器协议。具体边界和安全说明见规范末尾。命令行回归测试可用 `make test`。

错误以“哦内个内个 错误：”开头，警告以“老吴 警告：”开头。解释器对源文件、内存、调用/求值深度、执行步数、模块层数和单项输出设有限额。导入的模块会作为源码执行，请只运行可信程序。

## 许可

本项目的原创内容采用 [MITNC-1.0（MIT + NO CLAUDE）](LICENSE) 许可。第 2 条明确排除 Anthropic, PBC、其关联方及该条列明的其他主体。
