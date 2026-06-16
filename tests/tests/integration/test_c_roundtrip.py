"""
Integration tests – C Pack/Unpack roundtrip.

Compiles test_pack_unpack_roundtrip.c together with:
  - your_file.pb.c / your_file_packed.pb.c  (generated)
  - nanopb runtime (pb_common.c, pb_encode.c, pb_decode.c)

Then runs the resulting binary and checks:
  - Exit code 0 (all Unity assertions passed)
  - No test failures reported in output
"""
import subprocess
import os
import re
import pytest

# ── Paths ─────────────────────────────────────────────────────────────────────
TESTS_DIR    = os.path.dirname(__file__)
# TESTS_DIR is Code/IDL_nanopb_packed/tests/tests/integration/
# IDL_nanopb_packed lives at Code/IDL_nanopb_packed/
PROJECT_ROOT = os.path.abspath(os.path.join(TESTS_DIR, '..', '..', '..'))
NANOPB_DIR   = os.path.join(PROJECT_ROOT, 'nanopb')
UNITY_H_DIR  = os.path.abspath(os.path.join(TESTS_DIR, '..', 'unity'))


def _compile_c_tests(tmp_path):
    """Compile the C roundtrip test and return the path to the binary."""
    binary = str(tmp_path / "roundtrip_test")

    sources = [
        os.path.join(TESTS_DIR, "test_pack_unpack_roundtrip.c"),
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

    cmd = ["gcc", "-std=c11", "-Wall", "-Wno-unused-function"] \
        + includes + sources + ["-o", binary]

    result = subprocess.run(cmd, capture_output=True, text=True)
    if result.returncode != 0:
        pytest.fail(
            f"C compilation failed:\n{result.stdout}\n{result.stderr}"
        )
    return binary


@pytest.fixture(scope="module")
def compiled_binary(tmp_path_factory):
    tmp = tmp_path_factory.mktemp("c_build")
    return _compile_c_tests(tmp)


# ──────────────────────────────────────────────────────────────────────────────

class TestCRoundtripCompilation:
    """Verify that the generated C code compiles cleanly."""

    def test_compilation_succeeds(self, tmp_path):
        """All generated C files must compile without errors."""
        _compile_c_tests(tmp_path)  # raises pytest.fail on error


class TestCRoundtripExecution:
    """Run the compiled binary and check Unity output."""

    def _run(self, binary):
        return subprocess.run([binary], capture_output=True, text=True)

    def test_all_tests_pass(self, compiled_binary):
        """Unity must report 0 failures."""
        result = self._run(compiled_binary)
        assert result.returncode == 0, (
            f"C tests failed.\nOutput:\n{result.stdout}\n{result.stderr}"
        )

    def test_output_contains_ok(self, compiled_binary):
        """Unity prints 'OK' on success."""
        result = self._run(compiled_binary)
        assert "OK" in result.stdout

    def test_zero_failures_in_output(self, compiled_binary):
        """Output must explicitly say '0 Failures'."""
        result = self._run(compiled_binary)
        m = re.search(r"(\d+) Failures", result.stdout)
        assert m is not None, "Could not find failure count in output"
        assert int(m.group(1)) == 0, f"Expected 0 failures, got {m.group(1)}"

    def test_test_count_matches_expected(self, compiled_binary):
        """Must run exactly 25 C test cases."""
        result = self._run(compiled_binary)
        m = re.search(r"(\d+) Tests", result.stdout)
        assert m is not None
        assert int(m.group(1)) == 25, f"Expected 25 tests, got {m.group(1)}"

    # ── Individual test groups ─────────────────────────────────────────────

    def test_no_fail_lines_in_output(self, compiled_binary):
        """No 'FAIL' lines should appear except the summary line."""
        result = self._run(compiled_binary)
        fail_lines = [
            line for line in result.stdout.splitlines()
            if "FAIL" in line and "Failures" not in line
        ]
        assert fail_lines == [], f"Unexpected FAIL lines:\n" + "\n".join(fail_lines)
