# Native verification tests

Run the test against the two built libraries with absolute paths.

```text
verify <uov-library> <sqisign-library> <tests-directory>
```

Each file contains a 32-byte digest followed by the public key and signature, with no lengths or padding. These public inputs match the [Neo CryptoLib test vectors](https://github.com/Jim8y/neo/blob/23590b2e38c92a6384dbcee3b4de4b013117711d/tests/Neo.UnitTests/SmartContract/Native/TestFile/post-quantum.json).

| File | Source | Key bytes | Signature bytes |
| --- | --- | ---: | ---: |
| `uov.bin` | UOV-Is-pkc `3e88bb7`, zero seed and salt | 66,576 | 96 |
| `sqisign.bin` | SQIsign p324_3 reference `6d01770` | 83 | 200 |

Both libraries must accept the original digest and reject a one-bit change. The test also checks the return codes for truncated input, an incorrect square-class bit, a basis of the wrong order, and zero and singular public curve coefficients. Missing exports, unreadable vectors and unexpected results cause a nonzero exit status.
