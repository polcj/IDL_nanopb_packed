# Nanopb Packed Generator Usage

## Overview

The Nanopb Packed Generator is a Python script that wraps the standard Nanopb protobuf code generator. It performs additional validation and generates memory-optimized "packed" variants of the C structures, where boolean fields are stored as bitfields to reduce memory usage.

## How It Works

The tool executes a two-pass Nanopb generation process with validation:

1. **Validation**: Checks protobuf files for proper boolean field grouping and prevents manual packed_struct usage
2. **First Pass**: Runs standard Nanopb generation to create normal `.pb.h` and `.pb.c` files, and simultaneously generates `_packed.pb.c` files containing Pack/Unpack conversion functions
3. **Second Pass**: Forces `packed_struct:true` option, runs Nanopb again to generate intermediate packed headers, then post-processes them into final `_packed.pb.h` files with bitfield optimizations
4. **Cleanup**: Restores original standard files, leaving both standard and packed variants

The packed structures use bitfields for boolean fields to reduce memory usage, while Pack/Unpack functions handle conversion between standard Nanopb structures and packed variants.

## Command Line Arguments

### Mode Control

- **`-ewarning`**: Enables warning mode instead of strict mode
  - **Strict Mode (default)**: Validation failures produce fatal errors (`[FATAL ERROR]`) and stop generation immediately
  - **Warning Mode**: Validation failures produce warnings (`[!!!WARNING!!!]`) and generation continues

### Standard Nanopb Arguments

All other arguments are passed through to the underlying Nanopb generator, including:
- `--extension`, `--header-extension`, `--source-extension`: File extensions
- `-s` options for Nanopb settings
- `.proto` and `.options` files

### Example Usage

```bash
# Strict mode (default) - stops on any validation error
python generated_header_source.py message.proto

# Warning mode - continues despite validation issues
python generated_header_source.py -ewarning message.proto
```

## Validation Rules

The tool performs three main validation checks:

### 1. Manual packed_struct Prevention (CLI)

**What it checks**: Prevents users from manually passing `packed_struct` through command-line arguments.

**Why**: The tool manages `packed_struct` automatically during the two-pass generation. Manual injection would conflict with the generation process.

**Behavior**:
- **Strict Mode**: If `packed_struct` is found in any CLI argument → Fatal error `[FATAL ERROR]`, generation stops
- **Warning Mode** (`-ewarning`): If `packed_struct` is found in CLI → Warning `[!!!WARNING!!!]` message, generation continues

### 2. Manual packed_struct Prevention (.options files)

**What it checks**: Scans `.options` files associated with `.proto` files for `packed_struct` directives.

**Why**: Same as CLI - the tool needs exclusive control over `packed_struct` management.

**Behavior**:
- **Strict Mode**: If `packed_struct` found in `.options` file → Fatal error `[FATAL ERROR]`, generation stops
- **Warning Mode**: If `packed_struct` found in `.options` file → Warning `[!!!WARNING!!!]` message, generation continues

### 3. Boolean Field Grouping

The tool enforces efficient boolean packing by validating that:

- Boolean fields are grouped together in continuous blocks
- Gaps in boolean blocks are explicitly reserved using `reserved` declarations
- Non-boolean fields do not interrupt boolean blocks
- Boolean blocks are 8-bit aligned for optimal packing

**Behavior**:
- **Strict Mode**: If grouping rules violated → Fatal error `[FATAL ERROR]`, generation stops
- **Warning Mode**: If grouping rules violated → Warning `[!!!WARNING!!!]` message, generation continues

**Example of valid boolean grouping:**
```protobuf
message Example {
  bool flag1 = 1;
  bool flag2 = 2;
  bool flag3 = 3;
  reserved 4 to 7;  // Reserves tags for 8-bit alignment
  uint32 value = 8;
}
```

**Invalid grouping (will cause error):**
```protobuf
message BadExample {
  bool flag1 = 1;
  uint32 value = 2;  // Breaks boolean block
  bool flag2 = 3;
}
```

## Generated Outputs

For each input `.proto` file, the tool generates:

## Generated Outputs

For each input `.proto` file, the tool generates:

### Standard Files (via Nanopb)
- `filename.pb.h`: Standard Nanopb header with normal structures
- `filename.pb.c`: Standard Nanopb source with encoding/decoding functions

### Packed Files (additional)
- `filename_packed.pb.h`: Packed header with bitfield structures and conversion function declarations
- `filename_packed.pb.c`: Packed source with Pack/Unpack conversion functions

## Structure Transformation: Standard vs Packed

The most significant change is how structures are transformed from standard Nanopb format to packed format. Here's a detailed comparison:

### Standard Nanopb Structure

```c
typedef struct _TestMessage {
    int8_t id;
    char name_max_size[23];
    /* Repeated primitives have count field */
    pb_size_t lista_numeros_count;
    int32_t lista_numeros[5];
    /* Boolean fields are full bytes */
    bool prueba1;
    bool value2;
    bool prueba2;
    /* Optional submessages have has_ flag */
    bool has_sub_mensaje;
    TestSub sub_mensaje;
    pb_size_t array_subs_count;
    TestSub array_subs[3];
    int32_t idprueba;
} TestMessage;
```

**Key characteristics:**
- **Boolean fields**: Each takes a full byte (1 byte per bool)
- **Repeated primitives**: Have `pb_size_t field_count` to track actual count
- **Optional submessages**: Have `bool has_field` flag
- **Repeated submessages**: Have `pb_size_t field_count` to track actual count
- **Overall**: Includes Nanopb runtime metadata for encoding/decoding

### Packed Structure

```c
PB_PACKED_STRUCT_START
typedef struct _TestMessagePacked {
    int8_t id;
    char name_max_size[23];
    /* Repeated arrays are fixed-size, no count field */
    int32_t lista_numeros[5];
    /* Boolean fields become bitfields (1 bit each) */
    bool prueba1 : 1;
    bool value2 : 1;
    bool prueba2 : 1;
    /* No has_ flags for optional submessages */
    TestSubPacked sub_mensaje;
    TestSubPacked array_subs[3];
    int32_t idprueba;
} pb_packed TestMessagePacked;
PB_PACKED_STRUCT_END
```

**Key differences:**
- **Lower case struct suffix**: `TestMessage` → `TestMessagePacked`
- **Boolean bitfields**: `bool flag : 1;` (1 bit each, packed into bytes)
- **No count fields**: `pb_size_t field_count` completely removed
- **No optional flags**: `bool has_field` completely removed
- **Fixed array sizes**: Repeated primitives lose their runtime count
- **Pack macros**: `PB_PACKED_STRUCT_START`/`END` and `pb_packed` attribute
- **Simpler structure**: Only actual data fields, no metadata

### Detailed Field-by-Field Comparison

| Feature | Standard Nanopb | Packed Structure |
|---------|-----------------|------------------|
| Boolean field | `bool flag;` (1 byte) | `bool flag : 1;` (1 bit) |
| Repeated array count | `pb_size_t items_count;` | Removed |
| Optional submessage flag | `bool has_submsg;` | Removed |
| Repeated submessage count | `pb_size_t items_count;` | Removed |
| Array size specification | Runtime (`_count` field) | Compile-time (fixed) |
| Struct naming | `Message` | `MessagePacked` |
| Struct wrapper | No wrapper | `PB_PACKED_STRUCT_START/END` |
| Struct attribute | None | `pb_packed` |
| Nanopb descriptors | Included | Removed |
| Nanopb macros | Included | Removed |
| Total memory per bool | 1 byte | ~0.125 bytes (8 bools per byte) |

### Packed Structure Format

The `_packed.pb.h` file contains memory-optimized versions of the standard Nanopb structures. See the **"Structure Transformation: Standard vs Packed"** section above for detailed examples and comparisons of how structures are transformed.

**Summary of key changes:**
- Structure names are suffixed with `Packed` (e.g., `MessagePacked`)
- Boolean fields become bitfields: `bool field_name : 1;`
- `pb_size_t field_count;` counters for repeated fields are **removed**
- `bool has_field;` flags for optional fields are **removed**
- All Nanopb macro definitions are **removed** (`_init_default`, `_init_zero`, etc.)
- `extern const pb_msgdesc_t` descriptors are **removed**
- Pack/Unpack function declarations are **added**
- Endianness check helper functions are **added**

### Conversion Functions

For each message type `Message`, the `_packed.pb.c` file provides:

```c
void MessagePack(MessagePacked *dest, const Message *src);
void MessageUnpack(Message *dest, const MessagePacked *src);
```

These functions convert between standard Nanopb structures and packed variants:

- **Pack** (normal → packed): Copies from standard structure to packed structure
- **Unpack** (packed → normal): Copies from packed structure to standard structure

**Field Handling:**
- **Booleans**: Direct assignment (bitfield conversion handled by compiler)
- **Primitives**: Direct assignment (`dest->field = src->field`)
- **Strings**: Memory copy with `memcpy()`
- **Repeated fields**: Memory copy or recursive Pack/Unpack for submessages
- **Optional fields**: Checks `has_` flags in standard structs, sets them in unpacked structs
- **Nested messages**: Recursive calls to Pack/Unpack functions
- **Arrays**: Handles `max_count` limits and count fields appropriately

**Memory Management:**
- Initializes destination structures with `memset(dest, 0, sizeof(*dest))`
- Manages count fields for repeated arrays during unpacking
- Preserves Nanopb semantics while optimizing storage

## Workflow Example

1. **Validate protobuf file:**
   ```protobuf
   // example.proto
   message SensorData {
     bool active = 1;
     bool enabled = 2;
     reserved 3 to 7;  // Reserves tags for 8-bit alignment
     uint32 temperature = 8;
     repeated float readings = 9 [(nanopb).max_count = 10];
   }
   ```

2. **Run generator:**
   ```bash
   python generated_header_source.py example.proto
   ```

3. **Result**: Generates `example.pb.h`, `example.pb.c`, `example_packed.pb.h`, and `example_packed.pb.c`

4. **Use in code:**
   ```c
   #include "example.pb.h"
   #include "example_packed.pb.h"

   SensorData normal_msg = SensorData_init_zero;
   SensorDataPacked packed_msg;

   // Pack for storage/transmission (normal → packed)
   SensorDataPack(&packed_msg, &normal_msg);

   // Unpack for processing (packed → normal)
   SensorDataUnpack(&normal_msg, &packed_msg);

   // NOTE: Use normal_msg for Nanopb encoding/decoding
   // pb_encode(&stream, SensorData_fields, &normal_msg);
   // pb_decode(&stream, SensorData_fields, &normal_msg);
   ```

## Limitations

- Only works with Nanopb-compatible protobuf definitions
- Requires proper boolean field grouping for efficient packing
- **Packed structures cannot be used directly with Nanopb encoding/decoding functions** due to removed metadata
- Packed structures are intended for memory-optimized storage, not for direct serialization
- Use Pack/Unpack functions to convert between packed and standard formats before encoding/decoding
- Conversion functions assume little-endian byte/bit ordering (includes runtime checks)
- Repeated submessages must have `max_count` specified
- Optional field handling requires conversion through standard structures

## Error Handling

- **Strict Mode (default)**: Validation failures stop generation with fatal errors
- **Warning Mode (-ewarning)**: Validation issues produce warnings but generation continues
- Errors are clearly marked with `[FATAL ERROR]` or `[!!!WARNING!!!]` prefixes