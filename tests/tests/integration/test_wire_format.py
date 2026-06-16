"""
Integration tests – pb_encode / pb_decode wire format + full pipeline.
Compiles test_wire_format.c and runs it, checking Unity output.
"""
import subprocess
import os
import re
import pytest

TESTS_DIR    = os.path.dirname(__file__)
# TESTS_DIR is Code/IDL_nanopb_packed/tests/tests/integration/
# IDL_nanopb_packed lives at Code/IDL_nanopb_packed/
PROJECT_ROOT = os.path.abspath(os.path.join(TESTS_DIR, '..', '..', '..'))
NANOPB_DIR   = os.path.join(PROJECT_ROOT, 'nanopb')
UNITY_H_DIR  = os.path.abspath(os.path.join(TESTS_DIR, '..', 'unity'))

EXPECTED_TESTS = 27   # unit(17) + integration wire(5) + integration pipeline(4) + drift(1)


def _compile(tmp_path):
    binary = str(tmp_path / "wire_format_test")
    sources = [
        os.path.join(TESTS_DIR, "test_wire_format.c"),
        os.path.join(PROJECT_ROOT, "your_file.pb.c"),
        os.path.join(PROJECT_ROOT, "your_file_packed.pb.c"),
        os.path.join(NANOPB_DIR, "pb_common.c"),
        os.path.join(NANOPB_DIR, "pb_encode.c"),
        os.path.join(NANOPB_DIR, "pb_decode.c"),
    ]
    includes = [
        f"-I{PROJECT_ROOT}",
        f"-I{NANOPB_DIR}",
        f"-I{UNITY_H_DIR}",
    ]
    cmd = ["gcc", "-std=c11", "-Wall", "-Wno-unused-function"] + includes + sources + ["-o", binary]
    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        pytest.fail(f"Compilation failed:\n{result.stdout}\n{result.stderr}")
    return binary


@pytest.fixture(scope="module")
def wire_binary(tmp_path_factory):
    return _compile(tmp_path_factory.mktemp("wire_build"))


class TestWireFormatCompilation:
    def test_compiles_without_errors(self, tmp_path):
        _compile(tmp_path)


class TestWireFormatExecution:
    def _run(self, binary):
        return subprocess.run([binary], capture_output=True, text=True)

    def test_all_pass(self, wire_binary):
        r = self._run(wire_binary)
        assert r.returncode == 0, f"Wire tests failed:\n{r.stdout}"

    def test_zero_failures(self, wire_binary):
        r = self._run(wire_binary)
        m = re.search(r"(\d+) Failures", r.stdout)
        assert m and int(m.group(1)) == 0

    def test_expected_test_count(self, wire_binary):
        r = self._run(wire_binary)
        m = re.search(r"(\d+) Tests", r.stdout)
        assert m, "No test count found"
        count = int(m.group(1))
        assert count == EXPECTED_TESTS, f"Expected {EXPECTED_TESTS} tests, got {count}"

    def test_no_fail_lines(self, wire_binary):
        r = self._run(wire_binary)
        fails = [l for l in r.stdout.splitlines() if "FAIL" in l and "Failures" not in l]
        assert fails == [], "Unexpected FAIL lines:\n" + "\n".join(fails)
