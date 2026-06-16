# Nanopb Packed Generator

A tool that automatically creates memory-optimized versions of your Nanopb protobuf structures, enabling you to use compact storage formats without sacrificing encoding/decoding capabilities.

## The Problem

Standard Nanopb works great for communication but wastes memory:
- Boolean fields occupy full bytes (8 bits per flag)
- Repeated arrays carry runtime count metadata
- Optional fields have has_ flags
- Structures include Nanopb descriptors and macros

For embedded systems with tight memory, you want both: full-featured encoding AND memory-efficient storage.

## The Solution

This tool generates **two representations** of your messages:

1. **Standard Nanopb** → Ready for `pb_encode()` / `pb_decode()`, full features
2. **Packed format** → Optimized for storage, minimal overhead
3. **Automatic conversion** → Pack/Unpack functions to transform between them

One `.proto` file. Automatic everything.

## What You Get

- **Smaller structures** without manual rewrites
- **Automatic Pack/Unpack** - no manual field copying
- **Validation** - prevents mistakes in message design
- **Zero overhead** - no extra dependencies
- **Flexibility** - keep standard Nanopb when needed, use packed for storage

## When to Use

- Embedded systems with RAM pressure
- IoT sensor logging
- Flash/disk storage of protobuf data
- Projects that need both Nanopb serialization AND memory efficiency
- Message-heavy applications with strict memory budgets

## How It Works

```bash
python generated_header_source.py your_message.proto
```

**Output:**
- Standard files: `message.pb.h`, `message.pb.c` (full Nanopb)
- Packed files: `message_packed.pb.h`, `message_packed.pb.c` (optimized)
- Conversion functions: `MessagePack()`, `MessageUnpack()`

**The transformation:**
- Booleans become bitfields (8 per byte instead of 8 bytes)
- Array counts disappear (size is known at compile time)
- Optional flags vanish (structure is simpler)
- Nanopb metadata removed (no serialization overhead)

All automatic. No manual changes to source files needed.

## Requirements

- Python 3.x
- Nanopb (included)

## Installation

Because this repository uses a Git subtree for the Nanopb dependency, no special submodule initialization is required. Just clone it normally:

## Documentation

For complete technical details:
- [docs/usage.md](docs/usage.md) 

