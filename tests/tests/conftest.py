"""
Shared pytest fixtures for fw_nanopb_packed test suite.
"""
import sys
import os
import pytest

# ── Make the generator module importable ──────────────────────────────────────
PROJECT_ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
sys.path.insert(0, PROJECT_ROOT)

# Also expose nanopb to the generator's own import
NANOPB_GEN_PATH = os.path.join(PROJECT_ROOT, 'nanopb', 'generator')
sys.path.insert(0, NANOPB_GEN_PATH)

# ── Simple proto content used across multiple tests ───────────────────────────
VALID_PROTO_SIMPLE = """\
syntax = "proto3";
message Simple {
  int32 value = 1;
  bool flag = 2;
  reserved 3 to 9;
}
"""

VALID_PROTO_BOOL_ALIGNED = """\
syntax = "proto3";
message Aligned {
  bool a = 1;
  bool b = 2;
  bool c = 3;
  bool d = 4;
  bool e = 5;
  bool f = 6;
  bool g = 7;
  bool h = 8;
}
"""

VALID_PROTO_BOOL_WITH_RESERVED = """\
syntax = "proto3";
message WithReserved {
  bool flag1 = 3;
  bool flag2 = 4;
  reserved 5 to 10;
  int32 next_field = 11;
}
"""

INVALID_PROTO_BOOL_UNALIGNED = """\
syntax = "proto3";
message BadBools {
  bool first = 1;
  int32 breaks_block = 2;
  bool second = 3;
}
"""

INVALID_PROTO_BOOL_MISSING_RESERVED = """\
syntax = "proto3";
message MissingReserved {
  bool a = 1;
  bool b = 2;
  int32 too_soon = 3;
}
"""

REAL_LIKE_PROTO = """\
syntax = "proto3";
import "nanopb.proto";
message TestMessage {
  int32 id = 1;
  string name = 2;
  repeated int32 values = 3;
  bool active = 10;
  bool enabled = 11;
  reserved 12 to 17;
}
"""


@pytest.fixture
def tmp_proto(tmp_path):
    """Returns a factory that writes a .proto file to a temp directory."""
    def _write(content, filename="test.proto"):
        p = tmp_path / filename
        p.write_text(content)
        return str(p)
    return _write


@pytest.fixture
def tmp_options(tmp_path):
    """Returns a factory that writes a .options file to a temp directory."""
    def _write(content, filename="test.options"):
        p = tmp_path / filename
        p.write_text(content)
        return str(p)
    return _write
