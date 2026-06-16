"""
Unit tests for generated_header_source.py

Covers:
  - extract_ewarning       : CLI flag extraction
  - manage_terminal        : packed_struct injection prevention
  - extract_messages       : proto message parser
  - audit_options_file     : .options file validator
  - audit_bool_groups      : bool alignment validator
  - generate_packed_header : packed header transformer
"""

import sys
import os
import io
import re
import pytest

# ── Import functions under test ───────────────────────────────────────────────
sys.path.insert(0, os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..')))
nanopb_gen_path = os.path.join(
    os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..')),
    'nanopb', 'generator'
)
sys.path.insert(0, nanopb_gen_path)

# test_python_functions.py lives at: Code/IDL_nanopb_packed/tests/tests/unit/
# _PROJECT_ROOT = three levels up → Code/IDL_nanopb_packed/
_PROJECT_ROOT = os.path.abspath(
    os.path.join(os.path.dirname(__file__), '..', '..', '..')
)
sys.path.insert(0, _PROJECT_ROOT)
nanopb_gen_path = os.path.join(_PROJECT_ROOT, 'nanopb', 'generator')
sys.path.insert(0, nanopb_gen_path)

from generated_header_source import (
    extract_ewarning,
    manage_terminal,
    extract_messages,
    audit_options_file,
    audit_bool_groups,
    generate_packed_header,
)

# ──────────────────────────────────────────────────────────────────────────────
# 1. extract_ewarning
# ──────────────────────────────────────────────────────────────────────────────

class TestExtractEwarning:

    def test_no_flag_returns_strict_true(self):
        """Without -ewarning the generator must be strict."""
        args = ['script.py', 'my.proto']
        result = extract_ewarning(args)
        assert result is True

    def test_flag_present_returns_strict_false(self):
        """-ewarning must disable strict mode."""
        args = ['script.py', '-ewarning', 'my.proto']
        result = extract_ewarning(args)
        assert result is False

    def test_flag_is_removed_from_args(self):
        """-ewarning must be removed from args so nanopb doesn't see it."""
        args = ['script.py', '-ewarning', 'my.proto']
        extract_ewarning(args)
        assert '-ewarning' not in args

    def test_multiple_flags_all_removed(self):
        """Multiple -ewarning flags must all be removed."""
        args = ['script.py', '-ewarning', 'a.proto', '-ewarning']
        result = extract_ewarning(args)
        assert result is False
        assert '-ewarning' not in args

    def test_other_args_untouched(self):
        """Only -ewarning is removed; other args must be preserved."""
        args = ['script.py', '--output', 'out/', 'my.proto']
        extract_ewarning(args)
        assert '--output' in args
        assert 'out/' in args
        assert 'my.proto' in args

    def test_empty_args(self):
        """Empty arg list must not crash and must return strict=True."""
        args = []
        result = extract_ewarning(args)
        assert result is True


# ──────────────────────────────────────────────────────────────────────────────
# 2. manage_terminal
# ──────────────────────────────────────────────────────────────────────────────

class TestManageTerminal:

    def test_clean_args_no_error(self):
        """Args without packed_struct must pass through unchanged."""
        args = ['script.py', 'my.proto']
        result = manage_terminal(args, strict_mode=True)
        assert result == args

    def test_packed_struct_strict_raises(self):
        """packed_struct in args must raise ValueError in strict mode."""
        args = ['script.py', '--packed_struct', 'my.proto']
        with pytest.raises(ValueError, match="packed_struct"):
            manage_terminal(args, strict_mode=True)

    def test_packed_struct_warning_mode_no_raise(self, capsys):
        """packed_struct in warning mode must print a warning, not raise."""
        args = ['script.py', '--packed_struct', 'my.proto']
        result = manage_terminal(args, strict_mode=False)
        captured = capsys.readouterr()
        assert "packed_struct" in captured.out
        assert result is not None  # returns args

    def test_packed_struct_as_value_detected(self):
        """packed_struct embedded inside an argument value must be detected."""
        args = ['script.py', '-s', 'packed_struct:true', 'my.proto']
        with pytest.raises(ValueError):
            manage_terminal(args, strict_mode=True)

    def test_return_value_is_args(self):
        """manage_terminal must always return the args list."""
        args = ['script.py', 'my.proto']
        result = manage_terminal(args, strict_mode=True)
        assert result is args


# ──────────────────────────────────────────────────────────────────────────────
# 3. extract_messages
# ──────────────────────────────────────────────────────────────────────────────

class TestExtractMessages:

    def test_single_message_name(self):
        """A single message must be found with the correct name."""
        content = "message Foo { int32 x = 1; }"
        result = extract_messages(content)
        assert len(result) == 1
        assert result[0][0] == 'Foo'

    def test_single_message_body(self):
        """The body must contain field definitions, not the outer braces."""
        content = "message Foo { int32 x = 1; bool y = 2; }"
        result = extract_messages(content)
        body = result[0][1]
        assert 'int32 x = 1' in body
        assert 'bool y = 2' in body

    def test_multiple_messages(self):
        """Multiple messages must all be extracted in order."""
        content = "message A { int32 a = 1; } message B { bool b = 1; }"
        result = extract_messages(content)
        assert len(result) == 2
        assert result[0][0] == 'A'
        assert result[1][0] == 'B'

    def test_nested_braces_handled(self):
        """Nested option blocks must not confuse the brace counter."""
        content = """
        message Outer {
          repeated Inner items = 1 [(nanopb).max_count = 5];
          message Inner { int32 val = 1; }
        }
        """
        result = extract_messages(content)
        # Outer must be captured (Inner is nested, not top-level in this proto)
        names = [r[0] for r in result]
        assert 'Outer' in names

    def test_comments_stripped_before_parse(self):
        """C++ comments must not produce false message matches."""
        content = """
        // message FakeMessage { int32 x = 1; }
        message RealMessage { int32 y = 2; }
        """
        result = extract_messages(content)
        names = [r[0] for r in result]
        assert 'RealMessage' in names
        assert 'FakeMessage' not in names

    def test_block_comments_stripped(self):
        """Block comments must not produce false matches."""
        content = """
        /* message Phantom {} */
        message Actual { bool flag = 1; }
        """
        result = extract_messages(content)
        names = [r[0] for r in result]
        assert 'Actual' in names
        assert 'Phantom' not in names

    def test_empty_content_returns_empty_list(self):
        result = extract_messages("")
        assert result == []

    def test_no_messages_in_content(self):
        content = "syntax = 'proto3'; enum Color { RED = 0; }"
        result = extract_messages(content)
        assert result == []

    def test_real_proto_messages(self):
        """Must detect all three messages from the project's own proto."""
        content = open(
            os.path.join(os.path.dirname(__file__), '..', '..','..', 'your_file.proto'),
            encoding='utf-8'
        ).read()
        result = extract_messages(content)
        names = [r[0] for r in result]
        assert 'TestMessage' in names
        assert 'Test2' in names
        assert 'Test3' in names


# ──────────────────────────────────────────────────────────────────────────────
# 4. audit_options_file
# ──────────────────────────────────────────────────────────────────────────────

class TestAuditOptionsFile:

    def test_no_options_file_no_error(self, tmp_path):
        """If no .options file exists, no error must be raised."""
        proto = str(tmp_path / "clean.proto")
        open(proto, 'w').close()
        # No .options file alongside it → should pass silently
        audit_options_file([proto], strict_mode=True)  # must not raise

    def test_clean_options_file_no_error(self, tmp_path):
        """A valid .options file must not trigger any error."""
        proto = str(tmp_path / "clean.proto")
        opts  = str(tmp_path / "clean.options")
        open(proto, 'w').close()
        with open(opts, 'w') as f:
            f.write("TestMessage.id   int_size:IS_8\n")
        audit_options_file([proto], strict_mode=True)

    def test_packed_struct_in_options_strict_raises(self, tmp_path):
        """packed_struct in a .options file must raise ValueError in strict mode."""
        proto = str(tmp_path / "bad.proto")
        opts  = str(tmp_path / "bad.options")
        open(proto, 'w').close()
        with open(opts, 'w') as f:
            f.write("* packed_struct:true\n")
        with pytest.raises(ValueError, match="packed_struct"):
            audit_options_file([proto], strict_mode=True)

    def test_packed_struct_in_options_warning_mode(self, tmp_path, capsys):
        """packed_struct in a .options file must print a warning, not raise."""
        proto = str(tmp_path / "warn.proto")
        opts  = str(tmp_path / "warn.options")
        open(proto, 'w').close()
        with open(opts, 'w') as f:
            f.write("* packed_struct:true\n")
        audit_options_file([proto], strict_mode=False)
        captured = capsys.readouterr()
        assert "packed_struct" in captured.out

    def test_direct_options_file_arg(self, tmp_path):
        """Passing a .options file directly in args must also be checked."""
        opts = str(tmp_path / "direct.options")
        with open(opts, 'w') as f:
            f.write("* packed_struct:true\n")
        with pytest.raises(ValueError):
            audit_options_file([opts], strict_mode=True)

    def test_multiple_proto_files_all_checked(self, tmp_path):
        """All .proto files in the arg list must have their .options checked."""
        for name in ('a', 'b'):
            proto = str(tmp_path / f"{name}.proto")
            opts  = str(tmp_path / f"{name}.options")
            open(proto, 'w').close()
            with open(opts, 'w') as f:
                f.write("* packed_struct:true\n" if name == 'b' else "")
        protos = [str(tmp_path / "a.proto"), str(tmp_path / "b.proto")]
        with pytest.raises(ValueError):
            audit_options_file(protos, strict_mode=True)


# ──────────────────────────────────────────────────────────────────────────────
# 5. audit_bool_groups
# ──────────────────────────────────────────────────────────────────────────────

class TestAuditBoolGroups:

    def _write_proto(self, tmp_path, content, filename="test.proto"):
        p = tmp_path / filename
        p.write_text(content)
        return [str(p)]

    def test_no_bools_no_error(self, tmp_path):
        content = "syntax='proto3'; message M { int32 x = 1; int32 y = 2; }"
        files = self._write_proto(tmp_path, content)
        audit_bool_groups(files, strict_mode=True)

    def test_full_byte_aligned_group_ok(self, tmp_path):
        """Eight consecutive bool fields must not raise."""
        fields = "\n".join(f"  bool b{i} = {i};" for i in range(1, 9))
        content = f"syntax='proto3'; message M {{\n{fields}\n}}"
        files = self._write_proto(tmp_path, content)
        audit_bool_groups(files, strict_mode=True)

    def test_bool_group_with_proper_reserved_ok(self, tmp_path):
        """A properly padded group followed by a non-bool field must pass."""
        content = """\
        syntax='proto3';
        message M {
          bool a = 3;
          bool b = 4;
          reserved 5 to 10;
          int32 next = 11;
        }
        """
        files = self._write_proto(tmp_path, content)
        audit_bool_groups(files, strict_mode=True)

    def test_non_bool_breaks_block_strict_raises(self, tmp_path):
        """A non-bool field inside an 8-slot bool block must raise in strict mode."""
        content = """\
        syntax='proto3';
        message M {
          bool a = 1;
          int32 breaks = 2;
          bool b = 3;
        }
        """
        files = self._write_proto(tmp_path, content)
        with pytest.raises(ValueError):
            audit_bool_groups(files, strict_mode=True)

    def test_non_bool_breaks_block_warning_mode(self, tmp_path, capsys):
        """A non-bool inside a block must print a warning, not raise."""
        content = """\
        syntax='proto3';
        message M {
          bool a = 1;
          int32 breaks = 2;
          bool b = 3;
        }
        """
        files = self._write_proto(tmp_path, content)
        audit_bool_groups(files, strict_mode=False)
        captured = capsys.readouterr()
        assert "bool" in captured.out.lower() or "block" in captured.out.lower()

    def test_missing_reserved_padding_raises(self, tmp_path):
        """Missing 'reserved' padding in a bool block must raise."""
        content = """\
        syntax='proto3';
        message M {
          bool a = 1;
          bool b = 2;
          int32 missing_pad = 3;
        }
        """
        files = self._write_proto(tmp_path, content)
        with pytest.raises(ValueError):
            audit_bool_groups(files, strict_mode=True)

    def test_project_proto_is_valid(self, tmp_path):
        """The project's own your_file.proto must pass audit without errors."""
        proto = os.path.join(
            os.path.dirname(__file__), '..', '..','..', 'your_file.proto'
        )
        audit_bool_groups([proto], strict_mode=True)

    def test_nonexistent_proto_file_skipped(self, tmp_path):
        """A non-existent file path must be silently skipped."""
        audit_bool_groups(["/nonexistent/path.proto"], strict_mode=True)


# ──────────────────────────────────────────────────────────────────────────────
# 6. generate_packed_header
# ──────────────────────────────────────────────────────────────────────────────

class TestGeneratePackedHeader:
    """
    Tests the header transformation: reads a standard nanopb .pb.h file
    and produces an optimised *_packed.pb.h with bitfields and no nanopb metadata.
    Uses the project's real generated your_file.pb.h as input.
    """

    @pytest.fixture(autouse=True)
    def setup(self, tmp_path):
        """Copy the real .pb.h to a temp location so we can safely inspect output."""
        import shutil
        src = os.path.join(
            os.path.dirname(__file__), '..', '..','..', 'your_file.pb.h'
        )
        self.base_h = str(tmp_path / "your_file.pb.h")
        shutil.copy(src, self.base_h)
        self.tmp_path = tmp_path
        # Run the function under test
        generate_packed_header(
            self.base_h,
            file_suffix='_packed',
            struct_suffix='Packed',
            file_extensions='.pb.h'
        )
        self.packed_h = str(tmp_path / "your_file_packed.pb.h")
        with open(self.packed_h, 'r') as f:
            self.content = f.read()

    def test_packed_file_is_created(self):
        assert os.path.exists(self.packed_h), "Packed header file was not created"

    def test_struct_names_get_packed_suffix(self):
        """All struct types must have the 'Packed' suffix."""
        assert 'TestMessagePacked' in self.content
        assert 'Test2Packed' in self.content
        assert 'Test3Packed' in self.content

    def test_bool_fields_become_bitfields(self):
        """Standalone bool fields must be converted to 1-bit bitfields."""
        # Any surviving bool field must have ': 1'
        bool_fields = re.findall(r'\bbool\s+\w+\s*;', self.content)
        assert len(bool_fields) == 0, (
            f"Non-bitfield bool fields found: {bool_fields}"
        )
        bitfields = re.findall(r'\bbool\s+\w+\s*:\s*1\s*;', self.content)
        assert len(bitfields) > 0, "No bitfield bool fields found"

    def test_pb_size_t_count_fields_removed(self):
        """pb_size_t *_count fields must be stripped from packed structs."""
        assert 'pb_size_t' not in self.content

    def test_nanopb_fieldlist_macros_removed(self):
        """FIELDLIST macros must not appear in packed header."""
        assert '_FIELDLIST' not in self.content

    def test_nanopb_init_macros_removed(self):
        """_init_default and _init_zero macros must be removed."""
        assert '_init_default' not in self.content
        assert '_init_zero' not in self.content

    def test_nanopb_msgdesc_extern_removed(self):
        """extern pb_msgdesc_t declarations must be stripped."""
        assert 'pb_msgdesc_t' not in self.content

    def test_pack_unpack_declarations_present(self):
        """Pack/Unpack function declarations must be injected."""
        assert 'TestMessagePack(' in self.content
        assert 'TestMessageUnpack(' in self.content
        assert 'Test2Pack(' in self.content
        assert 'Test2Unpack(' in self.content
        assert 'Test3Pack(' in self.content
        assert 'Test3Unpack(' in self.content

    def test_endianness_helpers_present(self):
        """Endianness check functions must be present."""
        assert 'targetIsLittleEndianBytes' in self.content
        assert 'targetIsLittleEndianBits' in self.content

    def test_header_guard_updated(self):
        """Header guard must reference the packed filename, not the original."""
        assert 'PB_YOUR_FILE_PACKED_PB_H_INCLUDED' in self.content

    def test_original_header_included(self):
        """Packed header must include the original .pb.h to inherit enums."""
        assert '#include "your_file.pb.h"' in self.content

    def test_enum_definitions_removed(self):
        """Enum definitions must be removed (they come from included header)."""
        assert 'typedef enum' not in self.content

    def test_no_original_pb_h_include_duplicated(self):
        """The <pb.h> nanopb include must be removed (replaced by the original header)."""
        assert '#include <pb.h>' not in self.content
