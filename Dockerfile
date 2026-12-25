# 目前 docker 环境支持构建：clang、ikos、concurrent-rv

# 构建脚本: 
#    `  docker build -f ./Dockerfile --progress=plain -t trustc-llvm-project-base .  `

# 运行脚本: (记得挂载命名卷，不然每次编译重新下载.m2)
# ```
# cd llvm-project
# docker run --rm -it --name my-trustc-project -p 8080:8080 \
#     -v "$PWD":/home/ubuntu/llvm-project \
#     -v trustc-concurrent-rv-m3:/home/ubuntu/.m2 \
#     trustc-llvm-project-base:latest
# ```   

# 改动代码后记得重新编译：
# ```
#   cd /home/ubuntu/llvm-project \
#     && mkdir -p build && cd build \
#     && cmake -G Ninja -S ../llvm -B . \
#         -DCMAKE_BUILD_TYPE=Release \
#         -DLLVM_ENABLE_PROJECTS=clang \
#         -DLLVM_TARGETS_TO_BUILD=X86 \
#         -DLLVM_ENABLE_ASSERTIONS=ON \
#         -DCLANG_BUILD_CONCURRENT_RV=ON \
#         -DLLVM_USE_LINKER=lld \
#         -DBUILD_SHARED_LIBS=OFF \
#         -DLLVM_ENABLE_RTTI=ON \
#         -DTRUSTC_ENABLE_VERIFIERS=ON \
#         -DCMAKE_INSTALL_PREFIX=/home/ubuntu/llvm-project/install \
#     && ninja \
#     && ninja install
# ```
# 编译产物会留在宿主机

# 构建脚本开始
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive \
     TZ=Asia/Shanghai

RUN sed -i 's|http://archive.ubuntu.com|http://mirrors.tuna.tsinghua.edu.cn|g; \
            s|http://security.ubuntu.com|http://mirrors.tuna.tsinghua.edu.cn|g' \
        /etc/apt/sources.list.d/ubuntu.sources \
    && apt-get update && apt-get install -y \
        git \
        build-essential \
        cmake \
        ninja-build \
        lld \
        make \
        flex \
        bison \
        python3 \
        python3-venv \
        libgmp-dev \
        zlib1g-dev \
        libedit-dev \
        libboost-dev \
        libboost-filesystem-dev \
        libboost-thread-dev \
        libboost-test-dev \
        libsqlite3-dev \
        libtbb-dev \
        libzstd-dev \
        libz3-dev \
        libgc-dev \
        jq \
        openjdk-8-jdk \
        maven \
        sudo \
        file \
        autoconf \
        automake \
        libtool \
        pkg-config \
        gperf \
        texinfo \
        unzip
        
# Maven 走国内镜像，避免构建 concurrent-rv 时从 Maven Central / S3 拉依赖过慢。
RUN printf '%s\n' \
    '<settings xmlns="http://maven.apache.org/SETTINGS/1.0.0">' \
    '  <mirrors>' \
    '    <mirror>' \
    '      <id>aliyun</id>' \
    '      <name>Aliyun Public</name>' \
    '      <url>https://maven.aliyun.com/repository/public</url>' \
    '      <mirrorOf>*</mirrorOf>' \
    '    </mirror>' \
    '  </mirrors>' \
    '</settings>' \
    > /usr/share/maven/conf/settings.xml

ENV JAVA_HOME="/usr/lib/jvm/java-8-openjdk-amd64"
ENV PATH="${JAVA_HOME}/bin:/home/ubuntu/llvm-project/install/bin:${PATH}" 

RUN mkdir -p /home/ubuntu/llvm-project /home/ubuntu/.m2 \
    && chown -R ubuntu:ubuntu /home/ubuntu
RUN echo 'ubuntu ALL=(ALL) NOPASSWD:ALL' > /etc/sudoers.d/ubuntu \
    && chmod 0440 /etc/sudoers.d/ubuntu    
USER ubuntu
WORKDIR /home/ubuntu/llvm-project

CMD ["/bin/bash"]