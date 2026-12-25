# TrustC

TrustC 是一门强调安全性与可验证性的通用编程语言，面向 C 语言生态中的系统级开发场景。它在尽量保持 C 的程序结构、函数调用约定、编译链接方式和运行时模型兼容的基础上，把内存安全、并发安全、规约描述和程序证明等能力引入编译期检查与验证流程。

本仓库是 TrustC 的编译器与工具链源码，基于 LLVM/Clang 15.0.4 扩展实现。TrustC 源文件使用 `.tc` 扩展名，头文件使用 `.th` 扩展名；编译器前端仍由 Clang 驱动，并在 Lexer、Parser、Sema、代码重写、clangd 等阶段加入 TrustC 语言扩展。


## 主要能力

TrustC 围绕“安全增强”组织语言能力，核心包括：

- 内存安全：通过 `_Owned`、`_Borrow`、`&_Mut`、`&_Const` 建模资源所有权、借用关系、生命周期和释放责任，在编译期检查悬垂指针、释放后使用、重复释放和资源泄漏等问题。
- 并发安全：通过线程所有权转移、共享所有权、锁保护注解和线程安全标记，约束跨线程数据共享、同步访问和锁使用。
- 规约增强：通过规约语言描述函数、模块或数据结构应满足的前置条件、后置条件和不变式。
- 证明增强：通过证明语言描述程序性质的证明过程，并生成或辅助验证关键性质。

语言体系上，TrustC 由三层组成：

- 基础语言：承载可执行的安全机制，包括所有权、借用、生命周期、安全区、成员方法、泛型、Trait、协程和空指针约束等。
- 规约语言：描述程序契约和安全性质，作为编译期检查和验证期推理的依据。
- 证明语言：描述程序性质的证明过程，与规约语言共同支撑可验证编程。

## 构建和安装

安装相关依赖：  
```bash
sudo apt update  
cat requirements_apt.txt | xargs sudo apt install -y  
```

推荐使用 Ninja 构建 LLVM 和 Clang：

```bash
mkdir build && cd build

cmake -G Ninja \
  -S ../llvm \
  -DLLVM_ENABLE_PROJECTS="clang;clang-tools-extra" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_USE_LINKER=lld \
  -DBUILD_SHARED_LIBS=OFF \
  -DLLVM_TARGETS_TO_BUILD="X86" \
  -DCMAKE_INSTALL_PREFIX=<install_dir>

ninja
```

使用 `ninja install` 安装上一步构建的 TrustC 编译器，安装目录为 `<install_dir>`：
```bash
ninja install
```

默认不构建 IKOS 和 BRICK，因此普通编译器安装不需要 Boost、TBB、SQLite、Z3
或 Python 虚拟环境等验译工具依赖。

如需一并构建和安装完整验译工具链，请先安装 `requirements_apt.txt`
中的全部依赖，并在配置时显式开启：

```bash
mkdir build-verifiers && cd build-verifiers

cmake -G Ninja \
  -S ../llvm \
  -DLLVM_ENABLE_PROJECTS="clang;clang-tools-extra" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_USE_LINKER=lld \
  -DBUILD_SHARED_LIBS=OFF \
  -DLLVM_ENABLE_RTTI=ON \
  -DLLVM_TARGETS_TO_BUILD="X86" \
  -DCMAKE_INSTALL_PREFIX=<install_dir> \
  -DTRUSTC_ENABLE_VERIFIERS=ON

ninja
ninja install
```

完整安装会额外提供：

```text
<install_dir>/bin/ikos
<install_dir>/bin/ikos-acsl-parser
<install_dir>/bin/brick
<install_dir>/include/ikos/analyzer/intrinsic.h
```

常用配置项：

- `ENABLE_TC=ON`：启用 TrustC 支持，默认开启。
- `ENABLE_TC_FUTURE=OFF`：关闭实验性 future 特性，默认关闭。
- `LLVM_ENABLE_PROJECTS="clang;clang-tools-extra"`：同时构建 Clang 和 clangd 等工具。只需要编译器时可使用 `clang`。
- `LLVM_ENABLE_RTTI=ON`：启用 RTTI，默认关闭；构建 IKOS 时必须开启。
- `TRUSTC_ENABLE_VERIFIERS=ON`：构建并安装 IKOS、ACSL 解析器和 BRICK，默认关闭。

构建完成后，可使用：

```bash
bin/clang --version
bin/clangd --version
```

可选构建: TrustC编译器项目中还提供了TrustC标准库`libtc`，用于支持TrustC语言的开发。

```bash
cd llvm-project
mkdir build_libtc && cd build_libtc
cmake -G "Ninja" -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=<install_dir>/bin/clang -DCMAKE_INSTALL_PREFIX=<install_dir> ../libtc
ninja stdtc
ninja install

```
安装后的 libtc SDK 提供 CMake 包 LibTC 和导入目标 TrustC::stdtc。应用通过
find_package(LibTC CONFIG REQUIRED) 查找 SDK，使用 libtc_add_executable(hello main.tc)
编译 TrustC 源码。配置时指定编译器和 CMAKE_PREFIX_PATH，无需手动列出模块目录。
详见 [libtc SDK 说明](libtc/README.md)。

### 验译工具的独立构建

完整工具链构建可以统一安装 IKOS 和 BRICK；如需单独开发、测试或只部署某一个
验译工具，也可以分别构建和安装。

#### 区间分析工具 IKOS
```bash
cd llvm-project
mkdir build_ikos && cd build_ikos
cmake ../ikos \
    -G Ninja \
    -DCMAKE_INSTALL_PREFIX=<install_dir>  \
    -DCMAKE_BUILD_TYPE="Release" \
    -DBUILD_SHARED_LIBS=OFF \
    -DLLVM_CONFIG_EXECUTABLE=<install_dir>/bin/llvm-config
ninja
ninja install
```
ikos 工具测试  
```bash
ninja check
```
仅针对 ikos 集成到 TrustC  测试  
```bash
ninja build-trustc-tests
ctest -R trustc
```

安装后，可将 `<install_dir>/bin` 加入 `PATH`：

```bash
export PATH=<install_dir>/bin:$PATH
clang --version
```

#### 限界验证工具 BRICK
除了LLVM，brick的构建还需依赖 Z3 Solver。在Ubuntu/Debian系统上，可使用以下命令进行安装：
```bash
sudo apt install -y libz3-dev
``` 
LLVM构建完成后，可使用以下命令构建brick
```bash
cd llvm-project/brick
mkdir build && cd build
cmake .. \
    -G Ninja \
    -DCMAKE_BUILD_TYPE="Release" \
    -DLLVM_DIR=<llvm_install_dir>/lib/cmake/llvm \
    -DCMAKE_INSTALL_PREFIX=<install_dir>
ninja
ninja install
```

构建完成后，可执行文件位于当前构建目录的 `bin/brick`；安装后位于 `<install_dir>/bin/brick`。

构建或安装完成后，可使用如下命令执行brick：
```bash
<path/to/brick> -f <path/to/llvm_ir_file> -a reach
```
其中，`<path/to/llvm_ir_file>`是通过如下命令编译得到的LLVM IR 文件：
```bash
<path/to/clang> -O2 -S -emit-llvm -fmath-errno -ffp-contract=on -fno-rounding-math -fno-builtin-malloc -fno-builtin-free -fno-builtin-strlen -fno-vectorize -I<llvm_install_dir>/inlclude -D__IKOS__ -g examples/byte_add-1.tc
```

以`llvm-project/brick/examples/test-requires.acsl_parsed.c.ll`为例，可使用以下命令进行限界验证
```bash
bin/brick -f <path/to/test-requires.acsl_parsed.c.ll> -a reach
```

#### 数据竞争检测工具 RaceChecker

先按前文完成 TrustC 的 LLVM/Clang 构建和安装，再在仓库根目录构建并安装
RaceChecker：

```bash
make -C racechecker/src cbmc.dir
test -x racechecker/src/cbmc/dranalysis
cmake --build build --target install-trustc-datarace
```

安装完成后，使用以下命令在编译 TrustC 程序的同时检测数据竞争：

```bash
clang -fverify=datarace examples/race.tc -pthread -o build/race-demo
```

分析参数使用内部默认值，检测结果直接输出到终端。RaceChecker 的构建原理、
自测方法和排错说明见 `racechecker/README.md`。

## 第一个 TrustC 程序
TrustC源码用`.tc`作为文件后缀。创建 `hello.tc`：

```c
#include <stdio.h>

_Safe int main(void) {
  int value = 41;
  int *_Borrow p = &_Mut value;
  *p = *p + 1;

  _Unsafe {
    printf("TrustC value = %d\n", value);
  }

  return 0;
}
```

编译并运行：

```bash
clang hello.tc -o hello
./hello
```

预期输出：

```text
TrustC value = 42
```

这个示例展示了几个基本概念：

- `_Safe` 标记受 TrustC 静态安全检查约束的函数。
- `&_Mut value` 创建对 `value` 的可写借用。
- `int *_Borrow p` 表示 `p` 只是临时访问权，不拥有 `value` 的释放责任。
- `_Unsafe { ... }` 显式标记调用 C 标准库等无法完全由 TrustC 静态验证的边界。

如果需要查看 TrustC 被重写后的 C 代码，可使用：

```bash
build/bin/clang -rewrite-tc hello.tc -o hello.rewritten.c
```

## 测试

开发时优先运行聚焦测试：

```bash
# 单个 TrustC 编译器测试
build/bin/llvm-lit clang/test/TC/Positive/...
build/bin/llvm-lit clang/test/TC/Negative/...

# TrustC clangd/LSP 测试
build/bin/llvm-lit clang-tools-extra/clangd/test/tc/...
```

需要更大范围回归时，可运行：

```bash
ninja -C build check-clang -j 20
```

## 目录参考

与 TrustC 相关的主要源码位置：

- `clang/include/clang/Basic/TokenKinds.def`：TrustC/TC 关键字定义。
- `clang/lib/Parse/TC/`：TrustC/TC 语法解析。
- `clang/lib/Sema/TC/`：所有权、借用、Trait、安全区、协程、析构等语义检查。
- `clang/lib/Analysis/TC/`：所有权、借用、空指针等分析逻辑。
- `clang/lib/Frontend/Rewrite/RewriteTC.cpp`：TrustC 到 C 的源码重写。
- `clang-tools-extra/clangd/test/tc/`：TrustC clangd/LSP 测试。
- `libtc/`：TrustC/TC 安全标准库相关源码。

## 上游 LLVM README 参考

以下内容保留自上游 `llvm-project` README，作为 LLVM/Clang 构建和社区资料的参考。

---

# The LLVM Compiler Infrastructure

This directory and its sub-directories contain the source code for LLVM,
a toolkit for the construction of highly optimized compilers,
optimizers, and run-time environments.

The README briefly describes how to get started with building LLVM.
For more information on how to contribute to the LLVM project, please
take a look at the
[Contributing to LLVM](https://llvm.org/docs/Contributing.html) guide.

## Getting Started with the LLVM System

Taken from [here](https://llvm.org/docs/GettingStarted.html).

### Overview

Welcome to the LLVM project!

The LLVM project has multiple components. The core of the project is
itself called "LLVM". This contains all of the tools, libraries, and header
files needed to process intermediate representations and convert them into
object files. Tools include an assembler, disassembler, bitcode analyzer, and
bitcode optimizer. It also contains basic regression tests.

C-like languages use the [Clang](http://clang.llvm.org/) frontend. This
component compiles C, C++, Objective-C, and Objective-C++ code into LLVM bitcode
-- and from there into object files, using LLVM.

Other components include:
the [libc++ C++ standard library](https://libcxx.llvm.org),
the [LLD linker](https://lld.llvm.org), and more.

### Getting the Source Code and Building LLVM

The LLVM Getting Started documentation may be out of date. The [Clang
Getting Started](http://clang.llvm.org/get_started.html) page might have more
accurate information.

This is an example work-flow and configuration to get and build the LLVM source:

1. Checkout LLVM (including related sub-projects like Clang):

     * ``git clone https://github.com/llvm/llvm-project.git``

     * Or, on windows, ``git clone --config core.autocrlf=false
    https://github.com/llvm/llvm-project.git``

2. Configure and build LLVM and Clang:

     * ``cd llvm-project``

     * ``cmake -S llvm -B build -G <generator> [options]``

        Some common build system generators are:

        * ``Ninja`` --- for generating [Ninja](https://ninja-build.org)
          build files. Most llvm developers use Ninja.
        * ``Unix Makefiles`` --- for generating make-compatible parallel makefiles.
        * ``Visual Studio`` --- for generating Visual Studio projects and
          solutions.
        * ``Xcode`` --- for generating Xcode projects.

        Some common options:

        * ``-DLLVM_ENABLE_PROJECTS='...'`` and ``-DLLVM_ENABLE_RUNTIMES='...'`` ---
          semicolon-separated list of the LLVM sub-projects and runtimes you'd like to
          additionally build. ``LLVM_ENABLE_PROJECTS`` can include any of: clang,
          clang-tools-extra, cross-project-tests, flang, libc, libclc, lld, lldb,
          mlir, openmp, polly, or pstl. ``LLVM_ENABLE_RUNTIMES`` can include any of
          libcxx, libcxxabi, libunwind, compiler-rt, libc or openmp. Some runtime
          projects can be specified either in ``LLVM_ENABLE_PROJECTS`` or in
          ``LLVM_ENABLE_RUNTIMES``.

          For example, to build LLVM, Clang, libcxx, and libcxxabi, use
          ``-DLLVM_ENABLE_PROJECTS="clang" -DLLVM_ENABLE_RUNTIMES="libcxx;libcxxabi"``.

        * ``-DCMAKE_INSTALL_PREFIX=directory`` --- Specify for *directory* the full
          path name of where you want the LLVM tools and libraries to be installed
          (default ``/usr/local``). Be careful if you install runtime libraries: if
          your system uses those provided by LLVM (like libc++ or libc++abi), you
          must not overwrite your system's copy of those libraries, since that
          could render your system unusable. In general, using something like
          ``/usr`` is not advised, but ``/usr/local`` is fine.

        * ``-DCMAKE_BUILD_TYPE=type`` --- Valid options for *type* are Debug,
          Release, RelWithDebInfo, and MinSizeRel. Default is Debug.

        * ``-DLLVM_ENABLE_ASSERTIONS=On`` --- Compile with assertion checks enabled
          (default is Yes for Debug builds, No for all other build types).

      * ``cmake --build build [-- [options] <target>]`` or your build system specified above
        directly.

        * The default target (i.e. ``ninja`` or ``make``) will build all of LLVM.

        * The ``check-all`` target (i.e. ``ninja check-all``) will run the
          regression tests to ensure everything is in working order.

        * CMake will generate targets for each tool and library, and most
          LLVM sub-projects generate their own ``check-<project>`` target.

        * Running a serial build will be **slow**. To improve speed, try running a
          parallel build. That's done by default in Ninja; for ``make``, use the option
          ``-j NNN``, where ``NNN`` is the number of parallel jobs to run.
          In most cases, you get the best performance if you specify the number of CPU threads you have.
          On some Unix systems, you can specify this with ``-j$(nproc)``.

      * For more information see [CMake](https://llvm.org/docs/CMake.html).

Consult the
[Getting Started with LLVM](https://llvm.org/docs/GettingStarted.html#getting-started-with-llvm)
page for detailed information on configuring and compiling LLVM. You can visit
[Directory Layout](https://llvm.org/docs/GettingStarted.html#directory-layout)
to learn about the layout of the source code tree.

## Getting in touch

Join [LLVM Discourse forums](https://discourse.llvm.org/), [discord chat](https://discord.gg/xS7Z362) or #llvm IRC channel on [OFTC](https://oftc.net/).

The LLVM project has adopted a [code of conduct](https://llvm.org/docs/CodeOfConduct.html) for
participants to all modes of communication within the project.
