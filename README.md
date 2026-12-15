# Native signature verification for Neo

This repository builds two shared libraries for applications that verify detached UOV-Is-pkc and SQIsign-I signatures. It does not define a Neo contract, a witness format or a fee schedule.

| Library | Source | Public key | Signature |
| --- | --- | ---: | ---: |
| `uov_is_pkc` | [UOV-Is-pkc](https://github.com/r3e-network/uov-is-pkc/tree/3e88bb71457f446fac66a65e1e5c78a89c51b4d0) | 66,576 bytes | 96 bytes |
| `neo_sqisign_i` | [SQIsign p324_3](https://github.com/SQISign/the-sqisign/tree/6d017708db403bf83977fa70770fc4f7f9e9ff21) | 83 bytes | 200 bytes |

## Releases

Each version has one ZIP with `runtimes/<rid>/native` directories for `win-x64`, `linux-x64` and `osx-arm64`. Use the libraries for the process architecture. Verify the archive against the SHA-256 pinned in the consuming project before extraction. The release also provides `SHA256SUMS` for independent checks. Each runtime includes both upstream licenses and the SQIsign notices.

## Build and test

Use CMake 3.24 or later, a GCC-compatible C compiler with 128-bit integers and Rust 1.89 or later. On Windows install MinGW-w64 GCC, Ninja and the stable MSVC Rust compiler through rustup. Add `-G Ninja -DCMAKE_C_COMPILER=gcc` to the first command on Windows.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix stage
```

CMake checks both source archives against fixed SHA-256 digests. Cargo uses the upstream lockfile. The tests load the resulting libraries and verify public test vectors before packaging.

## Verification interface

Pass a 32-byte digest as the message. Check all buffer lengths before calling the native functions. The public C entry points take pointers to contiguous byte buffers in the order below.

- `uov_is_pkc_verify(message, message_len, public_key, public_key_len, signature, signature_len)` uses `size_t` lengths and the compressed public key.
- `neo_sqisign_validate(public_key)` accepts an 83-byte key and returns 1 for a valid curve and basis, or 0 for rejection. It checks the curve coefficient, the square-class hint and the exact order of all three basis points.
- `sqisign_p324_3_ref_sqisign_verify(signature, signature_len, message, message_len, public_key)` uses unsigned 64-bit lengths.

For SQIsign, check the two canonical field elements in both the key and signature, require direct basis hints, then check the key with `neo_sqisign_validate` before verifying. Both signature verifiers return 0 on success and -1 for rejection. Treat other values and missing exports as provider errors.

## Licensing

The build definitions and the SQIsign validation wrapper use Apache-2.0. The UOV library uses MIT. SQIsign includes Apache-2.0 and MIT code. See the license and notice files shipped with the libraries.
