#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Build and test one UTEF reader with its documented commands."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
READERS = ("python", "c", "cpp", "go", "rust", "typescript")


def find_cargo():
    candidates = [shutil.which("cargo"), shutil.which("cargo.exe"),
                  Path.home() / ".cargo" / "bin" / "cargo",
                  Path.home() / ".cargo" / "bin" / "cargo.exe"]
    candidates += sorted(Path.home().glob(".rustup/toolchains/*/bin/cargo"))
    candidates += sorted(Path.home().glob(".rustup/toolchains/*/bin/cargo.exe"))
    for candidate in candidates:
        if candidate:
            path = Path(candidate)
            if path.is_file():
                return path
    return None


def environment():
    env = dict(os.environ)
    env.update({
        "GOMAXPROCS": "2",
        "GOFLAGS": "-p=2",
        "GOTOOLCHAIN": "local",
        "GOPROXY": "off",
        "GOSUMDB": "off",
        "GOTELEMETRY": "off",
        "CARGO_BUILD_JOBS": "2",
        "CARGO_NET_OFFLINE": "true",
        "CMAKE_BUILD_PARALLEL_LEVEL": "2",
    })
    env.pop("MAKEFLAGS", None)
    env.pop("MFLAGS", None)
    cargo = find_cargo()
    if cargo is not None:
        env["PATH"] = str(cargo.parent) + os.pathsep + env.get("PATH", "")
    return env


def display(value):
    text = str(value)
    home = str(Path.home())
    if text.startswith(home):
        text = "~" + text[len(home):]
    temporary = tempfile.gettempdir()
    if temporary != "/tmp" and text.startswith(temporary):
        text = "/tmp" + text[len(temporary):]
    return text


def run(args, cwd, expected=0, shell=False):
    command = args if shell else " ".join(display(arg) for arg in args)
    print("+ %s (cwd=%s)" % (command, display(cwd)), flush=True)
    proc = subprocess.run(args, cwd=cwd, env=environment(), shell=shell,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, timeout=600,
                          executable=shutil.which("bash") if shell else None)
    print(proc.stdout, end="" if proc.stdout.endswith("\n") else "\n", flush=True)
    if proc.returncode != expected:
        raise RuntimeError("command exited %d, expected %d: %s" %
                           (proc.returncode, expected, command))
    return proc.stdout


def find_binary(directory, name):
    candidates = []
    for subdir in ("", "Release", "Debug"):
        for suffix in ("", ".exe"):
            path = directory / subdir / (name + suffix)
            if path.is_file():
                candidates.append(path)
    if not candidates:
        raise RuntimeError("missing binary %s in %s" % (name, display(directory)))
    return max(candidates, key=lambda path: path.stat().st_mtime)


def smoke(path, cwd):
    run([str(path), "../examples/small_tree.utef"], cwd)


def vcvarsall():
    installer = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
    vswhere = installer / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if vswhere.is_file():
        output = run([str(vswhere), "-latest", "-products", "*", "-prerelease",
                      "-property", "installationPath"], ROOT)
        for line in output.splitlines():
            if not line.strip():
                continue
            candidate = (Path(line.strip()) / "VC" / "Auxiliary" / "Build" / "vcvarsall.bat")
            if candidate.is_file():
                return candidate
    roots = [os.environ.get("ProgramFiles", r"C:\Program Files"),
             os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")]
    for root in roots:
        for version in ("2022", "18"):
            for edition in ("Enterprise", "Professional", "Community", "BuildTools"):
                candidate = (Path(root) / "Microsoft Visual Studio" / version / edition /
                             "VC" / "Auxiliary" / "Build" / "vcvarsall.bat")
                if candidate.is_file():
                    return candidate
    raise RuntimeError("vcvarsall.bat was not found")


def build_c_windows():
    directory = ROOT / "c"
    build = directory / "build"
    build.mkdir(exist_ok=True)
    sources = sorted((directory / "src").glob("*.c")) + sorted((directory / "check").glob("*.c"))
    response = build / "sources.rsp"
    response.write_text("".join(subprocess.list2cmdline([str(path)]) + "\n"
                                for path in sources), encoding="utf-8")
    wrapper = build / "windows-c.bat"
    command = ('@call "%s" x64 || exit /b 1\r\n'
               '@cl /O2 /Fobuild\\ /Fe:build\\utef-check.exe '
               '@build\\sources.rsp || exit /b 1\r\n'
               '@exit /b 0\r\n' % vcvarsall())
    wrapper.write_bytes(command.encode("utf-8"))
    run(["cmd", "/c", str(wrapper)], directory)
    smoke(find_binary(build, "utef-check"), directory)


def build(reader, os_name):
    if reader == "python":
        run([sys.executable, "-I", "-B", "utef-check.py", "../examples/small_tree.utef"],
            ROOT / "python")
    elif reader == "c":
        if os_name.startswith("windows"):
            build_c_windows()
        else:
            run(["make"], ROOT / "c")
            smoke(find_binary(ROOT / "c" / "build", "utef-check"), ROOT / "c")
    elif reader == "cpp":
        run(["cmake", "-S", ".", "-B", "build"], ROOT / "cpp")
        run(["cmake", "--build", "build", "--config", "Release"], ROOT / "cpp")
        smoke(find_binary(ROOT / "cpp" / "build", "utef-check"), ROOT / "cpp")
    elif reader == "go":
        binary = "utef-check.exe" if os_name.startswith("windows") else "utef-check"
        run(["go", "build", "-o", binary, "./cmd/utef-check"], ROOT / "go")
        smoke(ROOT / "go" / binary, ROOT / "go")
    elif reader == "rust":
        run(["cargo", "build", "--release"], ROOT / "rust")
        smoke(find_binary(ROOT / "rust" / "target" / "release", "utef-check"), ROOT / "rust")
    elif reader == "typescript":
        run(["node", "utef-check.ts", "../examples/small_tree.utef"], ROOT / "typescript")
    else:
        raise RuntimeError("unknown reader: %s" % reader)


def test(reader, os_name):
    if reader == "python":
        run([sys.executable, "-I", "-B", "test_utef.py"], ROOT / "python")
    elif reader == "c":
        if os_name.startswith("windows"):
            print("SKIP c own tests on Windows: make is not used there", flush=True)
        else:
            run(["make", "test"], ROOT / "c")
    elif reader == "cpp":
        run(["ctest", "-C", "Release"], ROOT / "cpp" / "build")
    elif reader == "go":
        run(["go", "test", "./..."], ROOT / "go")
    elif reader == "rust":
        run(["cargo", "test"], ROOT / "rust")
    elif reader == "typescript":
        run(["node", "--test", "tests/*.test.ts"], ROOT / "typescript")
    else:
        raise RuntimeError("unknown reader: %s" % reader)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("build", "test"))
    parser.add_argument("reader", choices=READERS)
    parser.add_argument("os_name")
    args = parser.parse_args()
    if args.action == "build":
        build(args.reader, args.os_name)
    else:
        test(args.reader, args.os_name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
