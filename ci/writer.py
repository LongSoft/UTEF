#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Build the fixed writer and compare its command output with public examples."""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent.parent
FILES = ["image.bin", "tree.utef", "tree.utef.data", "findings.utef",
         "changes.utef", "outcome.utef", "run.utef"]


def environment():
    env = dict(os.environ)
    env.update({
        "GOMAXPROCS": "2",
        "GOFLAGS": "-p=2",
        "GOTOOLCHAIN": "local",
        "GOPROXY": "off",
        "GOSUMDB": "off",
        "GOTELEMETRY": "off",
    })
    return env


def run(args, cwd, expected=0):
    print("+ %s (cwd=%s)" % (" ".join(str(arg) for arg in args), cwd), flush=True)
    proc = subprocess.run(args, cwd=cwd, env=environment(), stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, timeout=600)
    print(proc.stdout, end="" if proc.stdout.endswith("\n") else "\n", flush=True)
    if proc.returncode != expected:
        raise RuntimeError("command exited %d, expected %d" % (proc.returncode, expected))
    return proc.stdout


def binary_path(os_name):
    temporary = Path(os.environ.get("RUNNER_TEMP", tempfile.gettempdir()))
    suffix = ".exe" if os_name.startswith("windows") else ""
    return temporary / ("utef-write" + suffix)


def build(os_name):
    binary = binary_path(os_name)
    directory = ROOT / "writer" / "go"
    run(["go", "build", "-o", str(binary), "./cmd/utef-write"], directory)
    run(["go", "test", "-count=1", "./..."], directory)
    run(["go", "vet", "./..."], directory)
    if not binary.is_file():
        raise RuntimeError("writer binary was not created: %s" % binary)
    print("WRITER_BUILD_OK %s" % binary)


def check(os_name):
    binary = binary_path(os_name)
    if not binary.is_file():
        raise RuntimeError("writer binary is missing: %s" % binary)
    output = Path(os.environ.get("RUNNER_TEMP", tempfile.gettempdir())) / "writer-output"
    if output.exists():
        shutil.rmtree(output)
    run([str(binary), str(output)], ROOT)
    names = sorted(path.name for path in output.iterdir())
    if names != sorted(FILES):
        raise RuntimeError("wrong writer output files: %r" % names)
    before = {}
    for name in FILES:
        produced = (output / name).read_bytes()
        expected = (ROOT / "examples" / "writer" / name).read_bytes()
        if produced != expected:
            raise RuntimeError("writer output differs from examples/writer: %s" % name)
        before[name] = produced
    run([str(binary), str(output)], ROOT, expected=1)
    for name in FILES:
        if (output / name).read_bytes() != before[name]:
            raise RuntimeError("existing output changed on refusal: %s" % name)
    print("WRITER_CI_PASS files=7 deterministic=true existing_refused=true")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=("build", "check"))
    parser.add_argument("os_name")
    args = parser.parse_args()
    if args.action == "build":
        build(args.os_name)
    else:
        check(args.os_name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
