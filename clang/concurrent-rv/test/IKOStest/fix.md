● 前置条件（两种方式都要）：
   
  export PATH="/home/yjq/LLVM/TrustC/llvm-project/build/bin:/home/yjq/environmen
  t/jdk1.8.0_301/bin:$PATH"

  pigz（make 项目）

  cd /home/yjq/LLVM/TrustC/llvm-project/clang/concurrent-rv/test/IKOStest/pigz
  rm -f *.o pigz unpigz && rm -rf crv-aspect          # 清旧产物（含 
  crv-aspect）

  # ① 不用 ikos（全插桩，564 站点）
  RV_MOP=$PWD/../bound.mop "$(clang --print-resource-dir)/bin/crv-make" -j8

  # ② 用 ikos 减冗余（362 站点，-30%）
  rm -f *.o pigz unpigz && rm -rf crv-aspect
  RV_MOP=$PWD/../bound.mop RV_IKOS=1 "$(clang
  --print-resource-dir)/bin/crv-make" -j1

  跑监控（务必 -p 1 单线程，bound.mop 的监控器无锁，多线程会竞争——本 session
  实测多线程输出损坏、单线程完美）：

  ./pigz -p 1 -k something.tar        # 压缩，越界会打印 Array out of bounds at 
  pigz.c:行:列
  ./unpigz -p 1 -c something.tar.gz | cmp - something.tar   # 解压校验

  redis（make 项目）

  cd /home/yjq/LLVM/TrustC/llvm-project/clang/concurrent-rv/test/IKOStest/redis
  make clean && rm -rf crv-aspect                      # 连 deps 一起清用 make 
  distclean

  # ① 不用 ikos
  RV_MOP=$PWD/../bound.mop "$(clang --print-resource-dir)/bin/crv-make" -j8

  # ② 用 ikos
  make clean && rm -rf crv-aspect
  RV_MOP=$PWD/../bound.mop RV_IKOS=1 "$(clang
  --print-resource-dir)/bin/crv-make" -j1

  跑监控：./src/redis-server redis.conf（或先 ./src/redis-server --version
  冒烟）。

  说明

  - ikos 变体必须 -j1：项目模式每个 TU 重写共享的
  crv-aspect/ikos_result.json，并行会互相覆盖（不会错剪、只会少剪或回退全插桩，
  但会污染对比数据）；基准变体可以放心 -j8/-j108
  - ikos 变体编译耗时主要是每个 TU 跑一遍 ikos -a=boa（pigz 13 个 TU 共
  64s），无 main 的 TU 由 driver 自动提取函数名传 -e（bug1 修复），ikos 失败会打
  falling back to full instrumentation 警告并全插桩，不会中断构建
  - 数插桩点：for f in $(find . -name '*.o' -not -path '*/crv-aspect/*'); do 
  objdump -r $f | grep -o '__RVC_Array_[a-z]*'; done | sort | uniq -c
  - cmake 项目等价用法（这两个不是，备忘）：RV_MOP=... RV_IKOS=1 cmake -C 
  "$(clang --print-resource-dir)/cmake/ConcurrentRV.cmake" 
  -DCMAKE_C_COMPILER=clang -B build -S . 然后 cmake --build build -- -j1
  - 单文件对照（黄金路径）：clang -frv=bound.mop -frv-ikos overrun_st.c -o main 
  && ./main
