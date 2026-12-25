#!/usr/bin/env python3
"""Exercise the installed SDK as an external consumer; no source-tree includes."""
import argparse
import hashlib
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

def run(args, *, env=None, cwd=None, failure=None):
    args = [str(a) for a in args]
    print("+", shlex.join(args), flush=True)
    result = subprocess.run(args, env=env, cwd=cwd, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    print(result.stdout, end="", flush=True)
    if failure is None:
        if result.returncode:
            raise RuntimeError("command failed")
    elif result.returncode == 0 or failure not in result.stdout:
        raise RuntimeError("expected diagnostic: " + failure)
    return result.stdout

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", required=True, type=Path)
    parser.add_argument("--compiler", required=True, type=Path)
    args = parser.parse_args()
    if not shutil.which("pkg-config"):
        raise RuntimeError("Install pkg-config to run SDK integration tests")
    build = args.build.resolve()
    with tempfile.TemporaryDirectory(prefix="libtc-sdk-test-") as tmp:
        root = Path(tmp)
        prefix = root / "original"
        moved = root / "relocated sdk"
        run(["cmake", "--build", build, "--target", "stdtc"])
        run(["cmake", "--install", build, "--prefix", prefix])
        prefix.rename(moved)  # The original install prefix no longer exists.
        pc = next(moved.rglob("libtc.pc"))
        config = next(moved.rglob("LibTCConfig.cmake"))
        for f in [pc, *config.parent.glob("*.cmake")]:
            text = f.read_text()
            assert str(build) not in text, f
            assert str(prefix) not in text, f
            assert "/root/llvm-project" not in text, f
        src = root / "consumer"
        shutil.copytree(moved / "share/libtc/examples/hello", src)
        env = os.environ.copy()
        env["PKG_CONFIG_LIBDIR"] = str(pc.parent)
        env.pop("PKG_CONFIG_PATH", None)
        flags = shlex.split(run(["pkg-config", "--cflags", "--libs", "--static", "libtc"], env=env))
        binary = root / "direct"
        run([args.compiler, "-std=c11", src / "main.tc", *flags, "-o", binary])
        assert run([binary]) == "Hello, TrustC!\n"
        def configure(name, extra=(), failure=None, compiler=None):
            return run(["cmake", "-S", src, "-B", root / name, "-G", "Ninja",
                        "-DCMAKE_C_COMPILER=" + str(compiler or args.compiler),
                        "-DCMAKE_PREFIX_PATH=" + str(moved), *extra], failure=failure)
        configure("cmake")
        run(["cmake", "--build", root / "cmake"])
        assert run([root / "cmake/hello"]) == "Hello, TrustC!\n"
        cmakelists = src / "CMakeLists.txt"
        original = cmakelists.read_text()
        cmakelists.write_text(original.replace("LibTC CONFIG", "LibTC 99.0.0 EXACT CONFIG"))
        configure("bad-version", failure="version")
        cmakelists.write_text(original.replace("LibTC CONFIG REQUIRED",
                                               "LibTC CONFIG REQUIRED COMPONENTS missing"))
        configure("bad-component", failure="LibTC_FOUND")
        cmakelists.write_text(original)
        if shutil.which("cc"):
            configure("bad-compiler", compiler=shutil.which("cc"), failure="compiler mismatch")
        toolchain = root / "wrong-platform.cmake"
        toolchain.write_text("set(CMAKE_SYSTEM_NAME Linux)\nset(CMAKE_SYSTEM_PROCESSOR aarch64)\n")
        configure("bad-platform", ["-DCMAKE_TOOLCHAIN_FILE=" + str(toolchain)],
                  failure="platform mismatch")
        # Test the convenience API as well as ordinary CMake targets.
        cmakelists.write_text(original[:original.index("add_executable")] +
                              "libtc_add_executable(hello main.tc)\n")
        configure("shortcut")
        run(["cmake", "--build", root / "shortcut"])
        assert run([root / "shortcut/hello"]) == "Hello, TrustC!\n"
        run(["cpack", "--config", build / "CPackConfig.cmake", "-B", root / "packages"], cwd=build)
        archive = next((root / "packages").glob("*.tar.gz"))
        checksum = archive.with_suffix(archive.suffix + ".sha256").read_text().split()[0]
        assert hashlib.sha256(archive.read_bytes()).hexdigest() == checksum
        extracted = root / "unpacked"
        extracted.mkdir()
        run(["cmake", "-E", "tar", "xzf", archive], cwd=extracted)
        packaged_pc = next(extracted.rglob("libtc.pc"))
        env["PKG_CONFIG_LIBDIR"] = str(packaged_pc.parent)
        flags = shlex.split(run(["pkg-config", "--cflags", "--libs", "--static", "libtc"], env=env))
        run([args.compiler, src / "main.tc", *flags, "-o", root / "packaged-hello"])
        assert run([root / "packaged-hello"]) == "Hello, TrustC!\n"
    print("SDK installation, relocation, both consumer paths, rejection checks and archive: PASS")
if __name__ == "__main__":
    main()
