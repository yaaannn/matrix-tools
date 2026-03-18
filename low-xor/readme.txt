low-xor

Overview
This module contains code for reducing the XOR count of binary linear layers.
It is currently used as the low-XOR search backend for the WASM/API layer.

Origin of the Idea
The general idea of this module is inspired by the following paper:

Zejun Xiang, Xiangyoung Zeng, Da Lin, Zhenzhen Bao, and Shasha Zhang.
"Optimizing Implementations of Linear Layers."
IACR Transactions on Symmetric Cryptology, pages 120-145, 2020.


Files
xor_8.cpp
  Main implementation. Despite the historical filename, the current code has
  been generalized beyond fixed 8x8 matrices.

xor_8.h
  Public types and the single-shot solver entry point used by the extracted core.

Current Scope
Search for low-XOR implementations of binary linear transformations.
Produce a textual description of reduced matrices, direct outputs, and XOR steps.
Provide reusable functionality for the browser-facing core API.

Notes
This module is specialized for binary linear layers.
It should be treated as optimization and search code, not as a fully general
finite-field implementation layer.
