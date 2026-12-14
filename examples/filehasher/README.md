# filehasher

`filehasher` is a cross-platform command-line file hashing utility written in **modern C++23** as a comprehensive usage example of `digestpp`.

> **Note:** Building `digestpp` itself and its core test suite only requires **C++11**. C++23 is required **only** when building `filehasher`.

## Features

- Supports **all 49 public algorithms** in `digestpp` (fixed-size hashes, variable-size hashes, and extendable output functions / XOFs) plus all optional algorithm parameters (`--key`, `--salt`, `--customization`, `--personalization`, `--nonce`, `--function-name`, with `hex:` prefix support for binary values).
- Compatible with `md5sum`/`sha256sum` flags (`-b`, `-t`, `-c`, `--tag`, `-z`, `--quiet`, `--status`, `-w`, `--strict`, `--ignore-missing`, `-` for stdin) and uses `digestpp::constant_time_equal` during verification.
- Supports `rhash`-style recursive directory traversal (`-r`/`--recursive`, `-L`/`--follow`, `--include`, `--exclude`, `-o`/`--output`).
- Cross-platform native wildcard / file-mask expansion (`*`, `?`, `[..]`, `**`, and Windows `*.*` matching extensionless files too) and full Unicode path handling on Windows (`wmain` + UTF-16 `std::filesystem::path`).

## Building

### In-tree (alongside `digestpp`)

```bash
cmake -S digestpp -B build -DCMAKE_BUILD_TYPE=Release -DDIGESTPP_BUILD_EXAMPLES=ON
cmake --build build --target filehasher
```

### Standalone

```bash
cmake -S digestpp/examples/filehasher -B build_filehasher -DCMAKE_BUILD_TYPE=Release
cmake --build build_filehasher
```

### Windows (MSVC)

```powershell
cmake -S digestpp\examples\filehasher -B build_filehasher
cmake --build build_filehasher --config Release
```

## Usage Examples

```bash
# List all supported algorithms, default sizes, and optional parameters
filehasher --list

# Hash files with SHA-256 (standard GNU format)
filehasher -a sha256 file1.bin file2.bin

# Variable-size hash or XOF with custom output length in bits
filehasher -a sha3-256 file.bin
filehasher -a sha512/256 file.bin
filehasher -a blake2b -l 256 file.bin
filehasher -a shake256/512 file.bin

# Hash with optional parameters (e.g. keyed KMAC256 or salted BLAKE)
filehasher -a kmac256/256 --key secret --customization "app-v1" file.bin
filehasher -a echo/256 --salt hex:000102030405060708090a0b0c0d0e0f file.bin

# Hash stdin
echo -n "Hello World" | filehasher -a sha256

# Recursive hashing with include/exclude masks
filehasher -a sha256 -r src/ --include "*.hpp" --exclude "*_test.hpp"

# Native file masks (works directly in Windows cmd.exe too)
filehasher -a sha256 *.*
filehasher -a sha256 -r *.cpp

# BSD --tag format and verification (auto-detects algorithm from --tag lines!)
filehasher -a sha3-256 --tag -r src/ -o checksums.txt
filehasher -c checksums.txt

# GNU format verification (requires -a)
filehasher -a sha256 file1.bin > sums.sha256
filehasher -c -a sha256 sums.sha256
```
