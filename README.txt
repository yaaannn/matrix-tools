Matrix Tools

Overview
This repository contains a small collection of tools for binary matrix
computation, GF(2^m) to binary-matrix conversion, XOR-network exploration,
and a browser-oriented WebAssembly frontend/API stack.

AI-Generated Code Notice
Important: significant portions of this repository were generated, edited,
or refactored with AI assistance.
The current repository state is not a fully manual, line-by-line human-only
implementation.
If you plan to use this project in research, production, or security-critical
settings, review and validate the code yourself first.

Repository Layout
gf2_matrix
  Core GF(2) matrix implementation in C.

gf2m_matrix
  Conversion helpers for GF(2^m) elements and GF(2^m) matrices.

low-xor
  XOR-count optimization code for binary linear layers.

wasm_core
  WASM-oriented C ABI and JSON-returning exported functions.

web
  React + Vite frontend that uses Ant Design components and Tailwind CSS.

Main Features
Edit and inspect binary matrices in a browser frontend.
Compute A * B, det(A), branch(A), inv(A), and A^k over GF(2).
Convert one GF(2^m) field element into its binary multiplication matrix.
Expand one GF(2^m) matrix into a block binary matrix.
Run one low-XOR reduction attempt from the browser frontend.

Build
Native smoke test:

Configure:
cmake -S . -B build/native -DMATRIX_TOOLS_BUILD_WASM=OFF

Build:
cmake --build build/native

Run:
./build/native/matrix_tools_smoke

WASM build:

Configure:
emcmake cmake -S . -B build/wasm

Build:
cmake --build build/wasm

Serve:
cd build/wasm
python3 -m http.server 8000

Open:
http://127.0.0.1:8000

GF(2^m) Conventions
The current GF(2^m) conversion code uses:
- hexadecimal irreducible polynomial input such as 0x13
- hexadecimal field elements such as 0x2
- the polynomial basis
- basis order [1, x, x^2, ..., x^(m-1)]
- the right-companion interpretation for the generator matrix L

Notes
This repository is currently best described as a research or prototype codebase.
Build the WASM target before starting the React app so the generated files land in `web/public/wasm/`.
The current exported API returns JSON strings for straightforward JS interop.
Some tools are specialized for binary linear layers and do not generalize to
arbitrary finite fields without redesign.

React Frontend
Install:
pnpm install --dir web

Development:
pnpm --dir web dev

Production build:
pnpm --dir web build

UI stack:
Ant Design is used as the primary component system and Tailwind CSS drives layout and page styling.
