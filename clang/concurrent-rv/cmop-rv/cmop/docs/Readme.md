安装：

javamop：
    mvn package -Dmaven.test.skip=true
    
rv-monotor-master-llvm:
    mvn package -Dmaven.test.skip=true -rf :cfg
    
使用命令：
    javamop -v UAF.mop
    rv-monitor -c -p UAF.rvm
    ag++ test.cpp --weave_only  #weave_only 不生成可执行文件
    