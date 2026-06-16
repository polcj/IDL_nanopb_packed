import re
import sys
import os

#Configure import path to ensure we can import the local nanopb generator module. 
current_dir = os.path.dirname(os.path.abspath(__file__)) 
nanopb_generator_path = os.path.join(current_dir, 'nanopb', 'generator') 
sys.path.insert(0, nanopb_generator_path) 
import nanopb_generator

def extract_ewarning(args):
    """Extracts the custom -ewarning flag and removes it from argv so Nanopb does not process it."""
    strict_mode = True
    while '-ewarning' in args:
        strict_mode = False
        args.remove('-ewarning')
    return strict_mode

def manage_terminal(args, strict_mode):
    """Prevents users from manually injecting packed_struct through CLI arguments."""
    for arg in args:
        if 'packed_struct' in arg:
            message = "You have manually entered 'packed_struct' in the command line."

            if strict_mode:
                raise ValueError(f"\n[FATAL ERROR] {message}\n")
            else:
                print(f"\n[!!!WARNING!!!] {message}\n")
            break

    return args

def extract_messages(content):
    """Extracts top-level protobuf messages by tracking brace depth."""
    # Remove comments first to avoid false positives when parsing braces.
    content = re.sub(r'//.*?$|/\*.*?\*/', '', content, flags=re.DOTALL | re.MULTILINE)

    messages = []
    i = 0

    while i < len(content):
        m = re.search(r'message\s+(\w+)\s*\{', content[i:])
        if not m:
            break

        name = m.group(1)
        start = i + m.end()

        # Manual brace tracking is used instead of regex recursion,
        # because Python regex cannot reliably parse nested structures.
        depth = 1
        j = start
        while j < len(content) and depth > 0:
            if content[j] == '{':
                depth += 1
            elif content[j] == '}':
                depth -= 1
            j += 1

        if depth != 0:
            break

        messages.append((name, content[start:j - 1]))
        i = j

    return messages

def audit_options_file(args, strict_mode):
    """Checks associated .options files and forbids manual packed_struct usage."""
    files_to_check = []

    for arg in args:
        if arg.endswith('.proto'):
            files_to_check.append(os.path.splitext(arg)[0] + '.options')
        elif arg.endswith('.options'):
            files_to_check.append(arg)

    for file in files_to_check:
        if os.path.exists(file):
            with open(file, 'r') as f:
                content = f.read()
                if 'packed_struct' in content:
                    message = f"The file '{file}' contains the 'packed_struct' rule."

                    if strict_mode:
                        raise ValueError(f"\n[FATAL ERROR] {message}\n")
                    else:
                        print(f"\n[!!!WARNING!!!] {message}\n")

def audit_bool_groups(proto_files, strict_mode):
    """
    Validates boolean field packing rules inside protobuf messages.

    Nanopb packs bool fields efficiently into bitfields, but only when tags
    occupy continuous 8-bit aligned blocks. This validator enforces that:

    - Bool fields appear grouped.
    - Gaps inside a boolean block are explicitly reserved.
    - Non-bool fields do not break packing alignment.

    Violations produce warnings or fatal errors depending on strict mode.
    """

    for proto_file in proto_files:
        if not os.path.exists(proto_file):
            continue

        with open(proto_file, 'r') as f:
            content = f.read()

        for msg_name, msg_body in extract_messages(content):

            # --- RESERVED TAG EXTRACTION ---
            # Reserved ranges are parsed first so alignment validation can
            # distinguish intentional padding from schema mistakes.
            reserved_tags = set()
            for rng in re.finditer(r'reserved\s+([^;]+);', msg_body):
                payload = rng.group(1)
                payload = re.sub(r'//.*?$|/\*.*?\*/', '', payload,
                                 flags=re.DOTALL | re.MULTILINE)

                for match in re.finditer(r'(\d+)\s*to\s*(\d+)', payload):
                    reserved_tags.update(
                        range(int(match.group(1)), int(match.group(2)) + 1)
                    )

                for match in re.finditer(r'\b(\d+)\b', payload):
                    reserved_tags.add(int(match.group(1)))

            # --- FIELD EXTRACTION ---
            # Regex intentionally ignores protobuf modifiers except the type
            # and tag number, since only packing layout matters.
            all_fields = []
            field_re = re.compile(
                r'(?:\b(?:repeated|optional|required)\b\s+)?'
                r'\b([A-Za-z_]\w*)\b\s+'
                r'\b([A-Za-z_]\w*)\b\s*=\s*(\d+)[^;]*;',
                flags=re.MULTILINE
            )

            for match in field_re.finditer(msg_body):
                ftype = match.group(1)
                ftag = int(match.group(3))
                is_repeated = 'repeated' in match.group(0)
                if ftype == 'bool' and is_repeated:
                    continue 
                all_fields.append((ftag, ftype == 'bool'))

            all_fields.sort(key=lambda x: x[0])

            # --- BOOLEAN GROUP DETECTION ---
            groups = []
            current_group = []

            for tag, is_bool in all_fields:
                if is_bool:
                    if current_group:
                        last_bool_tag = current_group[-1]
                        start_tag = current_group[0]
                        span = last_bool_tag - start_tag + 1
                        num_blocks = (span + 7) // 8
                        reserve_until = start_tag + (num_blocks * 8) - 1

                        if tag > reserve_until:
                            current_group_set = set(current_group)
                            gap_covered = all(
                                t in current_group_set or t in reserved_tags
                                for t in range(last_bool_tag + 1, reserve_until + 1)
                            )
                            if gap_covered:
                                groups.append(current_group)
                                current_group = []

                    current_group.append(tag)
                else:
                    if current_group:
                        start_tag = current_group[0]
                        last_bool_tag = current_group[-1]
                        span = last_bool_tag - start_tag + 1
                        num_blocks = (span + 7) // 8
                        reserve_until = start_tag + (num_blocks * 8) - 1

                        if tag <= reserve_until:
                            # Non-bool inside the block → always an error
                            message = (
                                f"{msg_name}: Non-bool field at tag {tag} "
                                f"breaks the boolean block. "
                                f"Block must range from {start_tag} to {reserve_until}."
                            )
                            if strict_mode:
                                raise ValueError(f"\n[FATAL ERROR] {message}\n")
                            else:
                                print(f"\n[!!!WARNING!!!] {message}\n")
                        else:
                            # Non-bool outside the block → check if cleanly closed
                            groups.append(current_group)
                            current_group = []

            if current_group:
                groups.append(current_group)

            # --- ALIGNMENT VALIDATION ---
            # Nanopb bit-packs bools in blocks of 8. We extend each group
            # to the nearest 8-aligned boundary and verify padding exists.
            for group in groups:
                start_tag = group[0]
                last_bool_tag = group[-1]
                group_set = set(group)

                span = last_bool_tag - start_tag + 1
                num_blocks = (span + 7) // 8
                reserve_until = start_tag + (num_blocks * 8) - 1

                for tag in range(start_tag, reserve_until + 1):
                    if tag in group_set:
                        continue

                    if tag not in reserved_tags:
                        is_other_field = any(t == tag and not b for t, b in all_fields)

                        if is_other_field:
                            message = (
                                f"{msg_name}: Non-bool field at tag {tag} "
                                f"breaks the boolean block. "
                                f"Block must range from {start_tag} to {reserve_until}."
                            )
                        else:
                            message = (
                                f"{msg_name}: Tag {tag} is missing or not reserved. "
                                f"Add 'reserved {tag};' to pad the block "
                                f"from {start_tag} to {reserve_until}."
                            )

                        if strict_mode:
                            raise ValueError(f"\n[FATAL ERROR] {message}\n")
                        else:
                            print(f"\n[!!!WARNING!!!] {message}\n")

def write_field_copy(f, field, src, dest, operation='Pack'):
    """Emits C code that copies a single Nanopb field during Pack or Unpack generation."""

    f_name = str(field.name)
    f_name_upper = f_name.upper()
    is_repeated = getattr(field, 'rules', '') == 'REPEATED'
    is_submsg = getattr(field, 'pbtype', '') == 'MESSAGE'
    is_string = getattr(field, 'pbtype', '') == 'STRING'

    if is_repeated:
        if is_submsg:
            max_count = getattr(field, 'max_count', None)
            if operation == 'Pack':
                f.write(f'    for(pb_size_t i = 0; i < src->{f_name}_count; i++) {{\n')
            else:  # Unpack
                if max_count:
                    f.write(f'    {dest}->{f_name}_count = {f_name_upper}_MAX_COUNT;\n')
                    f.write(f'    for(pb_size_t i = 0; i < {f_name_upper}_MAX_COUNT; i++) {{\n')
                else:
                    raise ValueError(
                        f"[FATAL ERROR] Repeated submessage '{f_name}' "
                        f"has no max_count defined."
                    )
            f.write(
                f'        {field.ctype}{operation}(&{dest}->{f_name}[i], '
                f'&{src}->{f_name}[i]);\n'
            )
            f.write(f'    }}\n')
        else:
            if operation == 'Pack':
                f.write(
                    f'    memcpy({dest}->{f_name}, {src}->{f_name}, '
                    f'{src}->{f_name}_count * sizeof({src}->{f_name}[0]));\n'
                )
            else:  # Unpack
                max_count = getattr(field, 'max_count', None)
                if max_count:
                    f.write(f'    {dest}->{f_name}_count = {f_name_upper}_MAX_COUNT;\n')
                f.write(
                    f'    memcpy({dest}->{f_name}, {src}->{f_name}, '
                    f'sizeof({dest}->{f_name}));\n'
                )
    else:
        if is_submsg:
            if getattr(field, 'rules', '') == 'OPTIONAL' and operation == 'Pack':
                f.write(f'    if({src}->has_{f_name}) {{\n')
                f.write(f'        {field.ctype}{operation}(&{dest}->{f_name}, &{src}->{f_name});\n')
                f.write(f'    }}\n')
            else:
                f.write(
                    f'    {field.ctype}{operation}(&{dest}->{f_name}, '
                    f'&{src}->{f_name});\n'
                )
            if operation == 'Unpack':
                f.write(f'    {dest}->has_{f_name} = true;\n')
        elif is_string:
            f.write(
                f'    memcpy({dest}->{f_name}, {src}->{f_name}, '
                f'sizeof({dest}->{f_name}));\n'
            )
        else:
            f.write(f'    {dest}->{f_name} = {src}->{f_name};\n')
        
# Global state controlling the two-pass Nanopb execution.
is_second_run = False
original_generate_source = nanopb_generator.ProtoFile.generate_source
messages_types_by_file = {}

def injected_generate_source(self, headername, options):
    """
    Monkey-patched replacement for Nanopb's generate_source.

    During the first generation pass, this function forwards the normal
    Nanopb output and additionally emits companion *_packed files containing
    Pack/Unpack helpers for compact bitfield structures.

    The patch is disabled during the second run to avoid recursive generation.
    """
    global is_second_run

    if not is_second_run:

        for name in self.dependencies:
            if isinstance(self.dependencies[name], nanopb_generator.Message) and not any(value.name.parts[0] == name for value in self.messages):
                messages_types_by_file[name] = self.dependencies[name]

        # Forward original generator output.
        for line in original_generate_source(self, headername, options):
            yield line

        # Get directory of the output, defaults to the same as the .proto if not set
        base_dir = options.output_dir or os.path.abspath(os.getcwd())
        # Build output path
        file_name_wo_extension = os.path.splitext(self.fdesc.name)[0] + '_packed' + options.extension
        base_path = os.path.join(base_dir, file_name_wo_extension)
        packed_c_path = base_path + options.source_extension
        header_file_name = file_name_wo_extension + options.header_extension

        with open(packed_c_path, 'w') as f:
            f.write(f'#include "{header_file_name}"\n')
            f.write('#include <string.h> \n\n')

            # --- MAX COUNT DEFINES ---
            for msg in self.messages:
                for field in msg.all_fields():
                    max_count = getattr(field, 'max_count', None)
                    if max_count:
                        f_name = str(field.name).upper()
                        f.write(f'#define {f_name}_MAX_COUNT {max_count}\n')
            f.write('\n')

            for msg in self.messages:
                name = str(msg.name)
                packed_name = name + 'Packed'

                # --- PACK GENERATION ---
                f.write(
                    f'void {name}Pack({packed_name} * dest, '
                    f'{name} const * src)\n{{\n'
                )
                f.write(f'    memset(dest, 0, sizeof({packed_name}));\n')
                for field in msg.all_fields():
                    write_field_copy(f, field, 'src', 'dest', operation='Pack')
                f.write('}\n\n')

                # --- UNPACK GENERATION ---
                f.write(
                    f'void {name}Unpack({name} * dest, '
                    f'{packed_name} const * src)\n{{\n'
                )
                f.write(f'    memset(dest, 0, sizeof({name}));\n')
                for field in msg.all_fields():
                    write_field_copy(f, field, 'src', 'dest', operation='Unpack')
                f.write('}\n\n')

        print(f"[INFO] Packed source generated → {packed_c_path}")

def generate_packed_header(base_h_path, file_suffix, struct_suffix, file_extensions:str):
    """
    Generates a packed variant of a Nanopb header.

    The function rewrites the original .pb.h file into a compact representation
    where:
      - Structures receive a new suffix.
      - Bool fields become bitfields.
      - Nanopb runtime descriptors and macros are removed.
      - Pack/Unpack APIs and endianness helpers are injected.

    The resulting header is intended for memory-optimized embedded targets.
    """
    if base_h_path.endswith(file_extensions):
        base = base_h_path[:-len(file_extensions)]
        packed_h_path = base + file_suffix + file_extensions
    else:
        packed_h_path = base_h_path + file_suffix

    with open(base_h_path, 'r') as f:
        content = f.read()

    # Header guard extraction is mandatory to safely reinsert declarations.
    m = re.search(r'#ifndef\s+(\w+)', content)
    if not m:
        raise ValueError(f"[FATAL ERROR] Header guard not found in '{base_h_path}'")

    old_guard = m.group(1)

    # --- STRUCT RENAMING ---
    # Every struct and typedef alias is duplicated with a new suffix.
    names = set()
    aliases = []

    for tag, alias in re.findall(
        r'typedef\s+struct\s+(_\w+)\s*\{[^}]*\}\s*(?:\w+\s+)?(\w+)\s*;',
        content,
        re.DOTALL
    ):
        names.add(tag)
        names.add(alias)
        aliases.append(alias)

    if names:
        pattern = r'\b(' + '|'.join(
            re.escape(n) for n in sorted(names, key=len, reverse=True)
        ) + r')\b'
        content = re.sub(pattern, lambda m: m.group(0) + struct_suffix, content)

    # Convert bool fields into bitfields for dense packing.
    content = re.sub(r'\bbool\s+([a-zA-Z0-9_]+)\s*;', r'bool \1 : 1;', content)

    # Remove Nanopb metadata not required by packed structs.
    content = re.sub(r'typedef\s+enum\s*_[a-zA-Z0-9_]+\s*\{.*?\}\s*[a-zA-Z0-9_]+\s*;\n*', '', content, flags=re.DOTALL)
    content = re.sub(r'#define\s+\w+_(MIN|MAX|ARRAYSIZE)\b.*?\n', '', content)
    content = re.sub(r'\s+pb_size_t\s+\w+_count;\n', '\n', content) 
    content = re.sub(r'#define\s+\w+_MSGTYPE\s+\w+\n?', '', content)
    content = re.sub(r'#define\s+\w+_init_default[^\n]*\n', '', content)
    content = re.sub(r'#define\s+\w+_init_zero[^\n]*\n', '', content)
    content = re.sub(r'#define\s+\w+_tag\s+\d+.*?\n', '', content)
    content = re.sub(r'#define\s+\w+_size\s+\d+.*?\n', '', content)
    content = re.sub(r'#define\s+\w+_MAX_SIZE\s+\w+.*?\n', '', content)
    content = re.sub(
        r'#define\s+\w+_FIELDLIST\(.*?(?=\n#define\s+\w+_CALLBACK)',
        '',
        content,
        flags=re.DOTALL
    )
    content = re.sub(r'#define\s+\w+_CALLBACK[^\n]*\n', '', content)
    content = re.sub(r'#define\s+\w+_DEFAULT[^\n]*\n', '', content)
    content = re.sub(r'extern const pb_msgdesc_t[^\n]*\n', '', content)
    content = re.sub(r'#define\s+\w+_fields[^\n]*\n', '', content)

    # --- HEADER GUARD REWRITE ---
    new_guard = old_guard.replace(
        re.sub(r'[^A-Z0-9]', '_', os.path.basename(base_h_path).upper()),
        re.sub(r'[^A-Z0-9]', '_', os.path.basename(packed_h_path).upper())
    )

    content = content.replace(old_guard, new_guard)
    content = content.replace(
        re.sub(r'[^A-Z0-9]', '_', os.path.basename(base_h_path).upper()),
        re.sub(r'[^A-Z0-9]', '_', os.path.basename(packed_h_path).upper())
    )

    # Replace custom field for new entries
    for entry in messages_types_by_file:
        content = re.sub(
            pattern = rf'{entry}\s',
            repl = rf'{entry}Packed ',
            string = content
        )

    # Insert include of original header to preserve enums and types, right after the new guard
    base_h_filename = os.path.basename(base_h_path)
    content = re.sub(
        rf'(#define\s+{new_guard}\s*\n)',
        rf'\1\n/* Include of original header to preserve enums and types */\n#include "{base_h_filename}"\n\n',
        content,
        count=1
    )
    # Remove the #include <pb.h> line
    content = re.sub(
        pattern=r'#include\s+<pb\.h>\s*\n',
        repl='',
        string=content
    )
    # replace old includes by the packed ones
    content = re.sub(
        pattern = rf'#include\s+"(?!{base_h_filename})([^"]+)\.pb\.h"',
        repl = r'#include "\1_packed.pb.h"',
        string = content
    )

    #Visual cleanup: Remove sections of the original header that are now redundant or irrelevant for the packed variant.
    comments_to_remove = [
        r'/\*\s*Enum definitions\s*\*/\n*',
        r'/\*\s*Helper constants for enums\s*\*/\n*',
        r'/\*\s*Initializer values for message structs\s*\*/\n*',
        r'/\*\s*Field tags \(for use in manual encoding/decoding\)\s*\*/\n*',
        r'/\*\s*Struct field encoding specification for nanopb\s*\*/\n*',
        r'/\*\s*Defines for backwards compatibility with code written before nanopb-0.4.0\s*\*/\n*',
        r'/\*\s*Maximum encoded size of messages \(where known\)\s*\*/\n*'
    ]
    for c_pattern in comments_to_remove:
        content = re.sub(c_pattern, '', content)
    
    content = re.sub(r'\n{3,}', '\n\n', content)

    # --- API DECLARATIONS INJECTION ---
    lines = []
    lines.append(
        '\n/* Endianness checks */\n'
        '#ifndef IDN_NANO_PB_PACKED_TARGET_ENDIANES_CHECK\n'
        '#define IDN_NANO_PB_PACKED_TARGET_ENDIANES_CHECK\n'
        'static inline bool targetIsLittleEndianBytes(void)\n{\n'
        '    return ((union {uint16_t u16; uint8_t u8[2];}){1}.u8[0] == 1);\n}\n\n'
        'static inline bool targetIsLittleEndianBits(void)\n{\n'
        '    return ((union {uint8_t u8; struct {uint8_t b0:1; uint8_t b1:1;}bf;}){0b10}.bf.b1 == 1);\n}\n'
        '#endif // IDN_NANO_PB_PACKED_TARGET_ENDIANES_CHECK\n'
    )

    lines.append(
        '\n/* Pack/Unpack declarations (only available if base header is included) */\n'
        f'#ifdef {old_guard}\n'
    )

    for alias in aliases:
        lines.append(
            f'void {alias}Pack({alias}{struct_suffix} * dest, '
            f'{alias} const * src);\n'
        )
        lines.append(
            f'void {alias}Unpack({alias} * dest, '
            f'{alias}{struct_suffix} const * src);\n'
        )

    lines.append('#endif\n')
    declarations = ''.join(lines)

    cpp_close = '#ifdef __cplusplus\n} /* extern "C" */\n#endif'
    if cpp_close in content:
        content = content.replace(cpp_close, declarations + '\n' + cpp_close)

    with open(packed_h_path, 'w') as f:
        f.write(content)

    print(f"[INFO] Packed header generated → {packed_h_path}")


def save_clean_files(files:list[str]):
    """Caches original generated .pb.h and .pb.c files in memory."""
    clean_contents = {}

    for file_path in files:
        if os.path.exists(file_path):
            with open(file_path, 'r') as f:
                clean_contents[file_path] = f.read()
        else:
            print(f"[WARNING] '{file_path}' not found, skipping cache.")

    return clean_contents

def restore_clean_files(clean_contents):
    """Restores previously cached generated files."""
    for file_path, content in clean_contents.items():
        with open(file_path, 'w') as f:
            f.write(content)

def generate_all(proto_files):
    """
    Executes the complete two-pass Nanopb generation workflow.

    Workflow:

    1. Monkey-patch Nanopb's generator to inject packed code emission.
    2. Run Nanopb normally to generate standard sources.
    3. Save clean outputs to memory.
    4. Perform a second generation run with forced packed_struct options.
    5. Produce packed headers and conversion helpers.
    6. Restore original files and global interpreter state.

    This function temporarily mutates:
      - sys.argv
      - nanopb_generator internals
      - filesystem outputs

    All mutations are reverted in a finally block to keep the build
    environment deterministic.
    """
    global is_second_run

    # --- FIRST PASS ---
    nanopb_generator.ProtoFile.generate_source = injected_generate_source
    nanopb_generator.main_cli()

    # Stolen options from nanoPB
    options = nanopb_generator.main_cli.__globals__['optparser'].values

    h_ext = options.extension + options.header_extension
    c_ext = options.extension + options.source_extension

    # Make list of output files
    output_header_files = []
    output_source_files = []
    # Get directory of the output, defaults to the same as the .proto if not set
    base_dir = options.output_dir or os.path.abspath(os.getcwd())
    for proto_file in proto_files:
        file_name = os.path.basename(proto_file)
        # Build output path
        output_header_files.append(os.path.join(base_dir, os.path.splitext(file_name)[0] + h_ext))
        output_source_files.append(os.path.join(base_dir, os.path.splitext(file_name)[0] + c_ext))

    clean_contents = save_clean_files(output_header_files + output_source_files)

    # Preserve CLI arguments before modifying them.
    original_argv = sys.argv.copy()

    try:
        # --- SECOND PASS WITH PACKED OPTIONS ---
        # We inject Nanopb options through argv instead of modifying user files.
        is_second_run = True

        sys.argv.insert(1, '-s')
        sys.argv.insert(2, 'packed_struct:true')
        sys.argv.insert(3, '-s')
        sys.argv.insert(4, 'proto3_singular_msgs:true')

        nanopb_generator.main_cli()

        # --- PACKED HEADER GENERATION ---
        for file_path in output_header_files:
            if os.path.exists(file_path):
                generate_packed_header(
                    file_path,
                    file_suffix='_packed',
                    struct_suffix='Packed',
                    file_extensions=h_ext
                )
            else:
                print(f"[WARNING] '{file_path}' not found, skipping.")

    finally:
        # --- STATE RESTORATION ---
        # Critical cleanup restoring environment exactly as it was.
        sys.argv = original_argv
        restore_clean_files(clean_contents)
        is_second_run = False
        nanopb_generator.ProtoFile.generate_source = original_generate_source

if __name__ == '__main__':

    strict_mode = extract_ewarning(sys.argv)
    proto_files = [arg for arg in sys.argv if arg.endswith('.proto')] 

    audit_options_file(sys.argv, strict_mode)
    audit_bool_groups(proto_files, strict_mode)

    sys.argv = manage_terminal(sys.argv, strict_mode)
    generate_all(proto_files)